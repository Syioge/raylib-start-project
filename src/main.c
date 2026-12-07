#include "raylib.h"
#include "raygui.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define DECK_SIZE 52
#define MAX_HAND_SIZE 16
#define CARD_WIDTH 81.0f
#define CARD_HEIGHT 114.0f
#define CARD_ANIMATION_TIME 0.42f
#define CARD_FLIP_TIME 0.34f
#define BET_STEP 25
#define STARTING_CHIPS 1000.0f
#define MAX_PARTICLES 96
#define PLAYER_NAME_SIZE 25
#define ROUND_HISTORY_SIZE 8
#define PROFILE_FILE "blackjack_profile.txt"
#define SCREENSHOT_FILE "blackjack_screenshot.png"

typedef enum {
    PHASE_BETTING,
    PHASE_INITIAL_DEAL,
    PHASE_PLAYER,
    PHASE_DEALER,
    PHASE_ROUND_OVER
} GamePhase;

typedef enum {
    ROUND_RESULT_NONE,
    RESULT_PLAYER_WIN,
    RESULT_DEALER_WIN,
    RESULT_PUSH,
    RESULT_BLACKJACK
} RoundResult;

typedef struct {
    RoundResult result;
    int playerScore;
    int dealerScore;
    int wager;
} RoundSummary;

typedef enum {
    ANIMATION_NONE,
    ANIMATION_INITIAL,
    ANIMATION_PLAYER_HIT,
    ANIMATION_DOUBLE_DOWN,
    ANIMATION_DEALER_HIT
} AnimationPurpose;

typedef struct {
    Vector2 position;
    Vector2 velocity;
    float age;
    float lifetime;
    Color color;
} Particle;

typedef struct {
    int playerCards[MAX_HAND_SIZE];
    int dealerCards[MAX_HAND_SIZE];
    int playerCount;
    int dealerCount;
    int deck[DECK_SIZE];
    int deckCount;
    int initialDealStep;
    int bet;
    float chips;
    float animationTimer;
    float flipTimer;
    int animatedCard;
    int animatedPlayerCount;
    int animatedDealerCount;
    bool animatedForPlayer;
    bool animatedFaceUp;
    bool dealerRevealed;
    bool doubleDown;
    bool animationActive;
    bool resultRecorded;
    GamePhase phase;
    AnimationPurpose animationPurpose;
    RoundResult result;
    Particle particles[MAX_PARTICLES];
    int particleCount;
} Game;

typedef struct {
    Font font;
    bool chinese;
} UiFont;

typedef struct {
    unsigned int rounds;
    unsigned int wins;
    unsigned int losses;
    unsigned int pushes;
    unsigned int currentStreak;
    unsigned int bestStreak;
    float bestBankroll;
    char playerName[PLAYER_NAME_SIZE];
    RoundSummary recentRounds[ROUND_HISTORY_SIZE];
    int historyStart;
    int historyCount;
} PlayerStats;

typedef struct {
    Sound card;
    Sound win;
    Sound loss;
    bool available;
    bool enabled;
    float volume;
} GameAudio;

typedef struct {
    bool animationsEnabled;
    bool showDebug;
    bool dropdownEdit;
    bool betSpinnerEdit;
    bool nameEdit;
    bool exitDialog;
    int tableTheme;
    int betUnits;
    int historyScroll;
    int historyActive;
    int historyFocus;
    float betRepeatTimer;
    float screenshotTimer;
    Camera2D cardCamera;
    int cameraScreenWidth;
    int cameraScreenHeight;
    Color customFelt;
} GameOptions;

static const char *suitNames[] = { "Clubs", "Diamonds", "Hearts", "Spades" };
static const Color feltDark = { 13, 48, 37, 255 };
static const Color gold = { 231, 190, 105, 255 };
static const Color cream = { 249, 242, 223, 255 };
static const Color muted = { 185, 201, 188, 255 };

static const char *localized(bool chinese, const char *zh, const char *en)
{
    return chinese ? zh : en;
}

static void drawText(const UiFont *ui, const char *text, float x, float y,
                     float size, Color color)
{
    DrawTextEx(ui->font, text, (Vector2){ x, y }, size, 1.0f, color);
}

static void drawCenteredText(const UiFont *ui, const char *text, float centerX,
                             float y, float size, Color color)
{
    Vector2 textSize = MeasureTextEx(ui->font, text, size, 1.0f);
    drawText(ui, text, centerX - textSize.x*0.5f, y, size, color);
}

static UiFont loadUiFont(void)
{
    UiFont ui = { GetFontDefault(), false };
    const char *fontPath = "C:/Windows/Fonts/simhei.ttf";
    const char *glyphText =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
        " .,;:!?+-*/%&()[]{}<>_='\"\\|@$#^~`–·、"
        "二十一点经典牌桌好运常在当前下注可用筹码庄家玩家牌靴剩余"
        "轮到你了要牌停牌或加倍庄家正在行动正在发牌调整下注金额然后开始本轮"
        "你赢了庄家获胜平局退还下注黑杰克赔率方向键回车开始空格加倍";

    if (FileExists(fontPath))
    {
        int glyphCount = 0;
        int *codepoints = LoadCodepoints(glyphText, &glyphCount);
        Font font = LoadFontEx(fontPath, 48, codepoints, glyphCount);
        UnloadCodepoints(codepoints);
        if (font.texture.id != 0)
        {
            ui.font = font;
            ui.chinese = true;
        }
        else
        {
            TraceLog(LOG_WARNING, "Could not load Chinese font: %s", fontPath);
        }
    }

    return ui;
}

static int handValue(const int *cards, int count, bool *soft);

static Sound createTone(float frequency, float duration)
{
    const unsigned int sampleRate = 22050;
    unsigned int frameCount = (unsigned int)(sampleRate*duration);
    short *samples = MemAlloc(frameCount*sizeof(short));
    if (samples == NULL)
    {
        TraceLog(LOG_ERROR, "Could not allocate generated audio samples");
        return (Sound){ 0 };
    }

    for (unsigned int i = 0; i < frameCount; i++)
    {
        float progress = (float)i/(float)frameCount;
        float envelope = (1.0f - progress)*(1.0f - progress);
        float wave = sinf(2.0f*PI*frequency*(float)i/(float)sampleRate);
        samples[i] = (short)(wave*envelope*6500.0f);
    }

    Wave wave = { frameCount, sampleRate, 16, 1, samples };
    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}

static GameAudio initGameAudio(void)
{
    GameAudio audio = { 0 };
    audio.enabled = true;
    audio.volume = 0.35f;

    InitAudioDevice();
    if (!IsAudioDeviceReady())
    {
        TraceLog(LOG_WARNING, "Audio device is unavailable; continuing without sound");
        return audio;
    }

    audio.available = true;
    audio.card = createTone(520.0f, 0.09f);
    audio.win = createTone(880.0f, 0.24f);
    audio.loss = createTone(180.0f, 0.24f);
    if (audio.card.frameCount == 0 || audio.win.frameCount == 0 ||
        audio.loss.frameCount == 0)
    {
        TraceLog(LOG_WARNING, "One or more generated game sounds could not be loaded");
    }
    return audio;
}

static void playGameSound(GameAudio *audio, Sound sound)
{
    if (audio->available && audio->enabled && sound.frameCount > 0)
    {
        SetSoundVolume(sound, audio->volume);
        PlaySound(sound);
    }
}

static void unloadGameAudio(GameAudio *audio)
{
    if (!audio->available) return;
    if (audio->card.frameCount > 0) UnloadSound(audio->card);
    if (audio->win.frameCount > 0) UnloadSound(audio->win);
    if (audio->loss.frameCount > 0) UnloadSound(audio->loss);
    CloseAudioDevice();
    audio->available = false;
}

static void loadPlayerStats(PlayerStats *stats)
{
    memset(stats, 0, sizeof(*stats));
    stats->bestBankroll = STARTING_CHIPS;
    snprintf(stats->playerName, sizeof(stats->playerName), "PLAYER");
    if (!FileExists(PROFILE_FILE)) return;

    char *contents = LoadFileText(PROFILE_FILE);
    if (contents == NULL)
    {
        TraceLog(LOG_WARNING, "Could not read profile file: %s", PROFILE_FILE);
        return;
    }

    PlayerStats loaded = { 0 };
    int parsed = 0;
    if (strncmp(contents, "BLACKJACK1\n", 11) == 0)
    {
        parsed = sscanf(contents + 11, "%u %u %u %u %f %u %u\n%24[^\r\n]",
                        &loaded.rounds, &loaded.wins, &loaded.losses,
                        &loaded.pushes, &loaded.bestBankroll,
                        &loaded.currentStreak, &loaded.bestStreak,
                        loaded.playerName);
    }
    UnloadFileText(contents);

    if (parsed == 8 && isfinite(loaded.bestBankroll) &&
        loaded.bestBankroll >= 0.0f &&
        loaded.playerName[0] != '\0')
    {
        *stats = loaded;
        stats->playerName[PLAYER_NAME_SIZE - 1] = '\0';
    }
    else
    {
        TraceLog(LOG_WARNING, "Profile file has an invalid format: %s", PROFILE_FILE);
    }
}

static void savePlayerStats(const PlayerStats *stats)
{
    char contents[192];
    int written = snprintf(contents, sizeof(contents),
        "BLACKJACK1\n%u %u %u %u %.1f %u %u\n%s\n",
        stats->rounds, stats->wins, stats->losses, stats->pushes,
        stats->bestBankroll, stats->currentStreak, stats->bestStreak,
        stats->playerName);
    if (written < 0 || (size_t)written >= sizeof(contents))
    {
        TraceLog(LOG_ERROR, "Could not serialize player profile");
        return;
    }
    if (!SaveFileText(PROFILE_FILE, contents))
        TraceLog(LOG_ERROR, "Could not save profile file: %s", PROFILE_FILE);
}

static void spawnCelebration(Game *game)
{
    static const Color colors[] = {
        { 248, 210, 105, 255 }, { 113, 224, 172, 255 },
        { 245, 128, 120, 255 }, { 135, 186, 255, 255 }
    };
    game->particleCount = MAX_PARTICLES;
    for (int i = 0; i < game->particleCount; i++)
    {
        Particle *particle = &game->particles[i];
        particle->position = (Vector2){
            (float)GetScreenWidth()*0.5f + (float)GetRandomValue(-160, 160),
            (float)GetScreenHeight()*0.48f + (float)GetRandomValue(-50, 50)
        };
        particle->velocity = (Vector2){
            (float)GetRandomValue(-190, 190),
            (float)GetRandomValue(-370, -120)
        };
        particle->age = 0.0f;
        particle->lifetime = (float)GetRandomValue(100, 190)/100.0f;
        particle->color = colors[GetRandomValue(0, 3)];
    }
}

static void updateCelebration(Game *game, float delta)
{
    for (int i = game->particleCount - 1; i >= 0; i--)
    {
        Particle *particle = &game->particles[i];
        particle->age += delta;
        particle->velocity.y += 330.0f*delta;
        particle->position.x += particle->velocity.x*delta;
        particle->position.y += particle->velocity.y*delta;
        if (particle->age >= particle->lifetime)
        {
            game->particles[i] = game->particles[--game->particleCount];
        }
    }
}

static void drawCelebration(const Game *game)
{
    if (game->particleCount == 0) return;
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < game->particleCount; i++)
    {
        const Particle *particle = &game->particles[i];
        float progress = particle->age/particle->lifetime;
        float radius = 3.0f + (1.0f - progress)*4.0f;
        Color color = Fade(particle->color, 1.0f - progress);
        DrawCircleGradient(particle->position, radius, color, Fade(color, 0.0f));
        DrawRing(particle->position, radius + 1.0f, radius + 2.5f,
                 0.0f, 360.0f, 12, Fade(color, 0.8f));
    }
    EndBlendMode();
}

static void recordCompletedRound(Game *game, PlayerStats *stats,
                                 GameAudio *audio)
{
    if (game->phase != PHASE_ROUND_OVER || game->resultRecorded) return;

    stats->rounds++;
    if (game->result == RESULT_PLAYER_WIN || game->result == RESULT_BLACKJACK)
    {
        stats->wins++;
        stats->currentStreak++;
        if (stats->currentStreak > stats->bestStreak)
            stats->bestStreak = stats->currentStreak;
        spawnCelebration(game);
        playGameSound(audio, audio->win);
    }
    else if (game->result == RESULT_PUSH)
    {
        stats->pushes++;
        stats->currentStreak = 0;
    }
    else
    {
        stats->losses++;
        stats->currentStreak = 0;
        playGameSound(audio, audio->loss);
    }
    int historyIndex;
    if (stats->historyCount < ROUND_HISTORY_SIZE)
    {
        historyIndex = (stats->historyStart + stats->historyCount) %
                       ROUND_HISTORY_SIZE;
        stats->historyCount++;
    }
    else
    {
        historyIndex = stats->historyStart;
        stats->historyStart = (stats->historyStart + 1) % ROUND_HISTORY_SIZE;
    }
    stats->recentRounds[historyIndex] = (RoundSummary){
        game->result,
        handValue(game->playerCards, game->playerCount, NULL),
        handValue(game->dealerCards, game->dealerCount, NULL),
        game->bet
    };
    if (game->chips > stats->bestBankroll) stats->bestBankroll = game->chips;
    game->resultRecorded = true;
    savePlayerStats(stats);
}

static void formatChips(float amount, char *output, size_t outputSize)
{
    char digits[24];
    int length;
    int written = 0;
    int whole = (int)amount;

    snprintf(digits, sizeof(digits), "%d", whole);
    length = (int)strlen(digits);

    for (int i = 0; i < length && (size_t)written < outputSize - 1; i++)
    {
        output[written++] = digits[i];
        if (i + 1 < length && (length - i - 1) % 3 == 0 &&
            (size_t)written < outputSize - 1)
        {
            output[written++] = ',';
        }
    }

    if (amount - (float)whole >= 0.25f && (size_t)written + 2 < outputSize)
    {
        output[written++] = '.';
        output[written++] = '5';
    }
    output[written] = '\0';
}

static void shuffleDeck(Game *game)
{
    game->deckCount = DECK_SIZE;
    for (int i = 0; i < DECK_SIZE; i++) game->deck[i] = i;

    for (int i = DECK_SIZE - 1; i > 0; i--)
    {
        int swapIndex = GetRandomValue(0, i);
        int card = game->deck[i];
        game->deck[i] = game->deck[swapIndex];
        game->deck[swapIndex] = card;
    }
}

static int drawFromDeck(Game *game)
{
    if (game->deckCount <= 0) shuffleDeck(game);
    return game->deck[--game->deckCount];
}

static int cardValue(int card)
{
    int rank = card % 13 + 1;
    if (rank == 1) return 11;
    return rank > 10 ? 10 : rank;
}

static int handValue(const int *cards, int count, bool *soft)
{
    int total = 0;
    int aces = 0;

    for (int i = 0; i < count; i++)
    {
        int rank = cards[i] % 13 + 1;
        total += cardValue(cards[i]);
        if (rank == 1) aces++;
    }

    while (total > 21 && aces > 0)
    {
        total -= 10;
        aces--;
    }
    if (soft != NULL) *soft = aces > 0;
    return total;
}

static bool hasBlackjack(const int *cards, int count)
{
    return count == 2 && handValue(cards, count, NULL) == 21;
}

static Vector2 cardCenter(const Game *game, bool forPlayer, int cardIndex)
{
    int count = forPlayer ? game->playerCount : game->dealerCount;
    if (game->animationActive && game->animatedForPlayer == forPlayer) count++;
    float screenWidth = (float)GetScreenWidth();
    float screenHeight = (float)GetScreenHeight();
    float availableWidth = screenWidth - 300.0f;
    float scale = fminf(1.32f,
        (2.0f*screenHeight*(0.448f - 0.34f) - 28.0f)/CARD_HEIGHT);
    float maxSpan = CARD_WIDTH*scale *
        (1.0f + 0.68f*(float)(count > 0 ? count - 1 : 0));
    if (count > 1 && maxSpan > availableWidth)
    {
        scale *= availableWidth/maxSpan;
    }

    float width = CARD_WIDTH*scale;
    float gap = width*0.68f;
    float span = width + (float)(count > 0 ? count - 1 : 0)*gap;
    float startX = (screenWidth - span)*0.5f + width*0.5f;
    float y = screenHeight*(forPlayer ? 0.62f : 0.34f);

    return (Vector2){ startX + (float)cardIndex*gap, y };
}

static float cardScaleForHand(const Game *game, bool forPlayer)
{
    int count = forPlayer ? game->playerCount : game->dealerCount;
    if (game->animationActive && game->animatedForPlayer == forPlayer) count++;
    float baseScale = fminf(1.32f,
        (2.0f*(float)GetScreenHeight()*(0.448f - 0.34f) - 28.0f)/CARD_HEIGHT);
    float maxSpan = CARD_WIDTH*baseScale *
        (1.0f + 0.68f*(float)(count > 0 ? count - 1 : 0));
    float availableWidth = (float)GetScreenWidth() - 300.0f;
    return count > 1 && maxSpan > availableWidth
        ? baseScale*availableWidth/maxSpan : baseScale;
}

static void drawCard(const Texture2D *texture, Vector2 center, float scale,
                     float rotation, float horizontalScale)
{
    float width = CARD_WIDTH*scale*horizontalScale;
    float height = CARD_HEIGHT*scale;
    Rectangle source = { 0.0f, 0.0f, (float)texture->width, (float)texture->height };
    Rectangle destination = { center.x, center.y, width, height };
    Vector2 origin = { width*0.5f, height*0.5f };
    DrawRectangleRounded(
        (Rectangle){ center.x - width*0.5f + 3.0f, center.y - height*0.5f + 6.0f,
                     width, height },
        0.1f, 8, (Color){ 0, 0, 0, 70 });
    DrawTexturePro(*texture, source, destination, origin, rotation, WHITE);
}

static void drawCardHand(const Game *game, Texture2D faces[4][13],
                         const Texture2D *cardBack, bool forPlayer)
{
    int count = forPlayer ? game->playerCount : game->dealerCount;
    const int *cards = forPlayer ? game->playerCards : game->dealerCards;
    float scale = cardScaleForHand(game, forPlayer);

    for (int i = 0; i < count; i++)
    {
        Vector2 center = cardCenter(game, forPlayer, i);
        bool hidden = !forPlayer && i == 1 && !game->dealerRevealed;
        bool flipping = !forPlayer && i == 1 &&
                        game->phase == PHASE_DEALER &&
                        game->flipTimer < CARD_FLIP_TIME;
        float flipProgress = game->flipTimer/CARD_FLIP_TIME;
        bool showBack = hidden || (flipping && flipProgress < 0.5f);
        float horizontalScale = flipping
            ? 0.12f + 0.88f*fabsf(cosf(flipProgress*PI))
            : 1.0f;
        const Texture2D *texture = showBack
            ? cardBack : &faces[cards[i]/13][cards[i]%13];
        drawCard(texture, center, scale, 0.0f, horizontalScale);
    }
}

static void drawAnimatedCard(const Game *game, Texture2D faces[4][13],
                             const Texture2D *cardBack)
{
    float progress = game->animationTimer/CARD_ANIMATION_TIME;
    if (progress > 1.0f) progress = 1.0f;
    float eased = 1.0f - powf(1.0f - progress, 3.0f);
    float startX = (float)GetScreenWidth() - 108.0f;
    float startY = (float)GetScreenHeight()*0.43f;
    Vector2 target;
    if (game->animatedForPlayer)
    {
        target = cardCenter(game, true, game->animatedPlayerCount);
    }
    else
    {
        target = cardCenter(game, false, game->animatedDealerCount);
    }

    Vector2 center = {
        startX + (target.x - startX)*eased,
        startY + (target.y - startY)*eased - sinf(progress*PI)*28.0f
    };
    float scale = game->animatedForPlayer
        ? cardScaleForHand(game, true)
        : cardScaleForHand(game, false);
    float flip = 0.14f + 0.86f*fabsf(cosf(progress*PI));
    const Texture2D *texture = cardBack;
    if (game->animatedFaceUp && progress > 0.48f)
    {
        texture = &faces[game->animatedCard/13][game->animatedCard%13];
    }
    drawCard(texture, center, scale, (1.0f - progress)*-7.0f, flip);
}

static void drawPanel(Rectangle bounds, float radius, Color fill, Color border)
{
    DrawRectangleRounded((Rectangle){ bounds.x, bounds.y + 3.0f,
                                      bounds.width, bounds.height },
                         radius, 12, (Color){ 0, 0, 0, 65 });
    DrawRectangleRounded(bounds, radius, 12, border);
    DrawRectangleRounded((Rectangle){ bounds.x + 1.5f, bounds.y + 1.5f,
                                      bounds.width - 3.0f, bounds.height - 3.0f },
                         radius, 12, fill);
}

static void startCardAnimation(Game *game, bool forPlayer, bool faceUp,
                               AnimationPurpose purpose)
{
    game->animatedCard = drawFromDeck(game);
    game->animatedForPlayer = forPlayer;
    game->animatedFaceUp = faceUp;
    game->animatedPlayerCount = game->playerCount;
    game->animatedDealerCount = game->dealerCount;
    game->animationPurpose = purpose;
    game->animationTimer = 0.0f;
    game->animationActive = true;
}

static void startInitialDeal(Game *game)
{
    bool forPlayer = game->initialDealStep == 0 || game->initialDealStep == 2;
    bool faceUp = game->initialDealStep != 3;
    startCardAnimation(game, forPlayer, faceUp, ANIMATION_INITIAL);
}

static void settleRound(Game *game)
{
    int playerScore = handValue(game->playerCards, game->playerCount, NULL);
    int dealerScore = handValue(game->dealerCards, game->dealerCount, NULL);
    bool playerBlackjack = hasBlackjack(game->playerCards, game->playerCount);
    bool dealerBlackjack = hasBlackjack(game->dealerCards, game->dealerCount);

    game->dealerRevealed = true;
    game->phase = PHASE_ROUND_OVER;

    if (playerScore > 21 || (dealerBlackjack && !playerBlackjack))
    {
        game->result = RESULT_DEALER_WIN;
    }
    else if (playerBlackjack && dealerBlackjack)
    {
        game->result = RESULT_PUSH;
        game->chips += (float)game->bet;
    }
    else if (playerBlackjack)
    {
        game->result = RESULT_BLACKJACK;
        game->chips += (float)game->bet*2.5f;
    }
    else if (dealerScore > 21 || playerScore > dealerScore)
    {
        game->result = RESULT_PLAYER_WIN;
        game->chips += (float)game->bet*2.0f;
    }
    else if (playerScore == dealerScore)
    {
        game->result = RESULT_PUSH;
        game->chips += (float)game->bet;
    }
    else
    {
        game->result = RESULT_DEALER_WIN;
    }
}

static void startDealerTurn(Game *game)
{
    game->phase = PHASE_DEALER;
    game->dealerRevealed = true;
    game->flipTimer = 0.0f;
}

static void finishAnimation(Game *game, GameAudio *audio)
{
    AnimationPurpose purpose = game->animationPurpose;
    game->animationActive = false;
    game->animationPurpose = ANIMATION_NONE;

    if (game->animatedForPlayer)
    {
        if (game->playerCount < MAX_HAND_SIZE)
            game->playerCards[game->playerCount++] = game->animatedCard;
    }
    else if (game->dealerCount < MAX_HAND_SIZE)
    {
        game->dealerCards[game->dealerCount++] = game->animatedCard;
    }
    playGameSound(audio, audio->card);

    if (purpose == ANIMATION_INITIAL)
    {
        game->initialDealStep++;
        if (game->initialDealStep < 4)
        {
            game->animationTimer = -0.10f;
        }
        else
        {
            bool playerBlackjack = hasBlackjack(game->playerCards, game->playerCount);
            bool dealerBlackjack = hasBlackjack(game->dealerCards, game->dealerCount);
            if (playerBlackjack || dealerBlackjack) startDealerTurn(game);
            else game->phase = PHASE_PLAYER;
        }
    }
    else if (purpose == ANIMATION_PLAYER_HIT)
    {
        int score = handValue(game->playerCards, game->playerCount, NULL);
        if (score > 21)
            settleRound(game);
        else if (score == 21)
            startDealerTurn(game);
    }
    else if (purpose == ANIMATION_DOUBLE_DOWN)
    {
        startDealerTurn(game);
    }
}

static void updateGame(Game *game, float delta, GameAudio *audio)
{
    if (game->animationActive)
    {
        game->animationTimer += delta;
        if (game->animationTimer >= CARD_ANIMATION_TIME) finishAnimation(game, audio);
    }
    else if (game->phase == PHASE_INITIAL_DEAL && game->animationTimer < 0.0f)
    {
        game->animationTimer += delta;
        if (game->animationTimer >= 0.0f) startInitialDeal(game);
    }
    else if (game->phase == PHASE_DEALER)
    {
        if (game->flipTimer < CARD_FLIP_TIME)
        {
            game->flipTimer += delta;
        }
        else if (hasBlackjack(game->playerCards, game->playerCount) ||
                 hasBlackjack(game->dealerCards, game->dealerCount))
        {
            settleRound(game);
        }
        else
        {
            bool soft = false;
            int score = handValue(game->dealerCards, game->dealerCount, &soft);
            if (score < 17 || (score == 17 && soft))
                startCardAnimation(game, false, true, ANIMATION_DEALER_HIT);
            else
                settleRound(game);
        }
    }
    else if (game->phase == PHASE_ROUND_OVER && game->result != ROUND_RESULT_NONE)
    {
        game->flipTimer += delta;
    }
}

static void beginRound(Game *game)
{
    if (game->bet <= 0 || game->chips < (float)game->bet) return;

    game->chips -= (float)game->bet;
    game->playerCount = 0;
    game->dealerCount = 0;
    game->initialDealStep = 0;
    game->dealerRevealed = false;
    game->doubleDown = false;
    game->result = ROUND_RESULT_NONE;
    game->resultRecorded = false;
    game->phase = PHASE_INITIAL_DEAL;
    game->animationTimer = 0.0f;
    shuffleDeck(game);
    startInitialDeal(game);
}

static void resetGame(Game *game)
{
    memset(game, 0, sizeof(*game));
    game->chips = STARTING_CHIPS;
    game->bet = 100;
    game->phase = PHASE_BETTING;
    shuffleDeck(game);
}

static const char *resultMessage(const Game *game, bool chinese)
{
    switch (game->result)
    {
        case RESULT_PLAYER_WIN:
            return localized(chinese, "你赢了", "YOU WIN");
        case RESULT_DEALER_WIN:
            return localized(chinese, "庄家获胜", "DEALER WINS");
        case RESULT_PUSH:
            return localized(chinese, "平局 · 退还下注", "PUSH · BET RETURNED");
        case RESULT_BLACKJACK:
            return localized(chinese, "黑杰克 · 3 比 2 赔率", "BLACKJACK · PAID 3:2");
        default:
            return "";
    }
}

static void drawFelt(const Texture2D *felt, const GameOptions *options)
{
    static const Color textureTints[] = {
        { 235, 255, 235, 255 }, { 195, 220, 255, 255 }, { 245, 210, 255, 255 }
    };
    static const Color tableColors[] = {
        { 14, 47, 36, 175 }, { 14, 39, 54, 185 }, { 36, 27, 49, 185 }
    };
    static const Color innerColors[] = {
        { 18, 60, 44, 80 }, { 18, 52, 70, 90 }, { 53, 38, 72, 90 }
    };

    int theme = options->tableTheme;
    if (theme < 0 || theme > 3) theme = 0;
    Color textureTint = theme == 3
        ? ColorBrightness(options->customFelt, 0.55f) : textureTints[theme];
    Color tableColor = theme == 3
        ? ColorBrightness(options->customFelt, -0.45f) : tableColors[theme];
    Color innerColor = theme == 3 ? options->customFelt : innerColors[theme];
    tableColor.a = 175;
    innerColor.a = 80;
    for (int y = 0; y < GetScreenHeight(); y += felt->height)
    {
        for (int x = 0; x < GetScreenWidth(); x += felt->width)
        {
            DrawTexture(*felt, x, y, textureTint);
        }
    }

    DrawRectangleGradientV(0, 0, GetScreenWidth(), GetScreenHeight(),
                           (Color){ 3, 22, 17, 74 }, (Color){ 2, 17, 14, 120 });
    Rectangle table = { 32.0f, 24.0f, (float)GetScreenWidth() - 64.0f,
                        (float)GetScreenHeight() - 48.0f };
    drawPanel(table, 0.045f, tableColor,
              (Color){ 197, 155, 78, 210 });
    DrawRectangleRounded((Rectangle){ table.x + 8.0f, table.y + 8.0f,
                                      table.width - 16.0f, table.height - 16.0f },
                         0.045f, 12, innerColor);
}

static void drawHud(const UiFont *ui, const Game *game,
                    const Texture2D *cardBack, GameOptions *options,
                    PlayerStats *stats)
{
    float screenWidth = (float)GetScreenWidth();
    float screenHeight = (float)GetScreenHeight();
    char chipText[32];
    char betText[32];
    char remainingText[32];
    formatChips(game->chips, chipText, sizeof(chipText));
    formatChips((float)game->bet, betText, sizeof(betText));
    snprintf(remainingText, sizeof(remainingText), "%02d", game->deckCount);

    drawCenteredText(ui, localized(ui->chinese, "二十一点", "BLACKJACK"),
                     screenWidth*0.5f, 37.0f, 38.0f, gold);
    drawCenteredText(ui, localized(ui->chinese, "经典牌桌 · 好运常在",
                                   "THE CLASSIC CARD TABLE"),
                     screenWidth*0.5f, 79.0f, 13.0f, muted);
    GuiLabel((Rectangle){ screenWidth*0.5f - 143.0f, 104.0f, 48.0f, 24.0f },
             "PLAYER");
    if (GuiTextBox((Rectangle){ screenWidth*0.5f - 88.0f, 100.0f, 176.0f, 30.0f },
                   stats->playerName, PLAYER_NAME_SIZE, options->nameEdit) ==
        RESULT_PRESSED)
    {
        options->nameEdit = !options->nameEdit;
        if (!options->nameEdit) savePlayerStats(stats);
    }
    char recordText[96];
    snprintf(recordText, sizeof(recordText),
             "%u W / %u L / %u P  |  STREAK %u / %u  |  BEST %.0f",
             stats->wins, stats->losses, stats->pushes,
             stats->currentStreak, stats->bestStreak, stats->bestBankroll);
    drawCenteredText(ui, recordText, screenWidth*0.5f, 137.0f, 12.0f, muted);
    GuiToggle((Rectangle){ 267.0f, 54.0f, 132.0f, 42.0f },
              "Animations", &options->animationsEnabled);
    if (GuiDropdownBox((Rectangle){ screenWidth - 420.0f, 54.0f, 132.0f, 34.0f },
                       "Emerald;Ocean;Violet;Custom", &options->tableTheme,
                       options->dropdownEdit))
        options->dropdownEdit = !options->dropdownEdit;

    Rectangle betPanel = { 68.0f, 40.0f, 182.0f, 76.0f };
    drawPanel(betPanel, 0.18f, (Color){ 12, 39, 31, 220 },
              (Color){ 136, 117, 75, 180 });
    drawText(ui, localized(ui->chinese, "当前下注", "CURRENT BET"),
             betPanel.x + 14.0f, betPanel.y + 11.0f, 12.0f, muted);
    drawText(ui, betText, betPanel.x + 14.0f, betPanel.y + 31.0f, 25.0f, cream);

    Rectangle chipsPanel = { screenWidth - 250.0f, 40.0f, 182.0f, 76.0f };
    drawPanel(chipsPanel, 0.18f, (Color){ 12, 39, 31, 220 },
              (Color){ 136, 117, 75, 180 });
    drawText(ui, localized(ui->chinese, "可用筹码", "YOUR CHIPS"),
             chipsPanel.x + 14.0f, chipsPanel.y + 11.0f, 12.0f, muted);
    drawText(ui, chipText, chipsPanel.x + 14.0f, chipsPanel.y + 31.0f, 25.0f,
             (game->chips < (float)game->bet) ? (Color){ 233, 142, 113, 255 } : cream);

    float dealerLabelY = screenHeight*0.205f;
    float playerLabelY = screenHeight*0.50f;
    drawCenteredText(ui, localized(ui->chinese, "庄家", "DEALER"),
                     screenWidth*0.5f, dealerLabelY, 18.0f, cream);
    drawCenteredText(ui, localized(ui->chinese, "玩家", "YOU"),
                     screenWidth*0.5f, playerLabelY, 18.0f, cream);

    if (game->dealerCount > 0)
    {
        char score[16];
        int dealerScore = game->dealerRevealed
            ? handValue(game->dealerCards, game->dealerCount, NULL)
            : cardValue(game->dealerCards[0]);
        if (!game->dealerRevealed && game->dealerCount > 1)
            snprintf(score, sizeof(score), "%d + ?", dealerScore);
        else
            snprintf(score, sizeof(score), "%d", dealerScore);
        drawCenteredText(ui, score, screenWidth*0.5f + 195.0f,
                         dealerLabelY + 1.0f, 15.0f, gold);
    }
    if (game->playerCount > 0)
    {
        char score[16];
        snprintf(score, sizeof(score), "%d",
                 handValue(game->playerCards, game->playerCount, NULL));
        drawCenteredText(ui, score, screenWidth*0.5f + 195.0f,
                         playerLabelY + 1.0f, 15.0f,
                         handValue(game->playerCards, game->playerCount, NULL) > 21
                             ? (Color){ 235, 119, 105, 255 } : gold);
    }

    drawCard(cardBack, (Vector2){ screenWidth - 113.0f, screenHeight*0.432f },
             0.62f, 7.0f, 1.0f);
    drawCard(cardBack, (Vector2){ screenWidth - 122.0f, screenHeight*0.425f },
             0.62f, 0.0f, 1.0f);
    drawCenteredText(ui, localized(ui->chinese, "牌靴", "SHOE"),
                     screenWidth - 117.0f, screenHeight*0.432f + 47.0f,
                     11.0f, muted);
    drawCenteredText(ui, localized(ui->chinese, "剩余", "LEFT"),
                     screenWidth - 117.0f, screenHeight*0.432f + 62.0f,
                     10.0f, gold);
    drawCenteredText(ui, remainingText, screenWidth - 117.0f,
                     screenHeight*0.432f + 76.0f, 13.0f, cream);
    float deckProgress = (float)game->deckCount/(float)DECK_SIZE;
    GuiProgressBar((Rectangle){ screenWidth - 166.0f, screenHeight*0.432f + 96.0f,
                                98.0f, 14.0f },
                   NULL, NULL, &deckProgress, 0.0f, 1.0f);
}

static void drawStatus(const UiFont *ui, const Game *game)
{
    const char *message;
    Color color = muted;
    float screenWidth = (float)GetScreenWidth();
    float screenHeight = (float)GetScreenHeight();

    if (game->phase == PHASE_ROUND_OVER)
    {
        message = resultMessage(game, ui->chinese);
        color = game->result == RESULT_DEALER_WIN
            ? (Color){ 231, 140, 111, 255 } : gold;
    }
    else if (game->phase == PHASE_PLAYER)
    {
        message = localized(ui->chinese, "轮到你了 · 要牌、停牌或加倍",
                            "YOUR TURN  ·  HIT, STAND OR DOUBLE");
        color = cream;
    }
    else if (game->phase == PHASE_DEALER)
    {
        message = localized(ui->chinese, "庄家正在行动…", "DEALER IS PLAYING...");
    }
    else if (game->phase == PHASE_INITIAL_DEAL)
    {
        message = localized(ui->chinese, "正在发牌…", "DEALING...");
    }
    else
    {
        message = localized(ui->chinese, "调整下注金额，然后开始本轮",
                            "SET YOUR BET, THEN DEAL");
    }

    Rectangle pill = { screenWidth*0.5f - 214.0f, screenHeight*0.448f,
                       428.0f, 36.0f };
    drawPanel(pill, 0.5f, (Color){ 8, 34, 26, 220 },
              (Color){ 116, 117, 83, 155 });
    drawCenteredText(ui, message, screenWidth*0.5f, pill.y + 8.0f,
                     ui->chinese ? 15.0f : 13.0f, color);
}

static bool drawGuiButton(Rectangle bounds, const char *label, bool enabled)
{
    GuiSetState(enabled ? STATE_NORMAL : STATE_DISABLED);
    bool clicked = GuiButton(bounds, label) != 0;
    GuiSetState(STATE_NORMAL);
    return enabled && clicked;
}

static void drawControls(const UiFont *ui, Game *game, GameOptions *options,
                         GameAudio *audio)
{
    float screenWidth = (float)GetScreenWidth();
    float screenHeight = (float)GetScreenHeight();
    Rectangle panel = { screenWidth*0.5f - 360.0f, screenHeight - 166.0f,
                        720.0f, 112.0f };

    if (game->phase == PHASE_BETTING || game->phase == PHASE_ROUND_OVER)
    {
        int maxBet = (int)(game->chips/(float)BET_STEP)*BET_STEP;
        const char *groupTitle = game->phase == PHASE_BETTING
            ? "BETTING  |  Set your wager" : "ROUND COMPLETE  |  Adjust wager";
        const char *buttonLabel = game->phase == PHASE_BETTING ? "DEAL"
            : (game->chips < (float)BET_STEP ? "RESET" : "NEXT ROUND");
        bool canContinue = game->phase == PHASE_BETTING
            ? game->bet > 0 && game->chips >= (float)game->bet
            : true;

        GuiGroupBox(panel, groupTitle);
        int maxUnits = maxBet/BET_STEP;
        if (maxUnits >= 1)
        {
            if (!options->betSpinnerEdit)
                options->betUnits = game->bet/BET_STEP;
            if (GuiSpinner((Rectangle){ panel.x + 18.0f, panel.y + 32.0f,
                                        276.0f, 32.0f },
                           "x25 CHIPS", &options->betUnits, 1, maxUnits,
                           options->betSpinnerEdit) == RESULT_PRESSED)
                options->betSpinnerEdit = !options->betSpinnerEdit;
            if (!options->betSpinnerEdit)
            {
                if (options->betUnits < 1) options->betUnits = 1;
                if (options->betUnits > maxUnits) options->betUnits = maxUnits;
                game->bet = options->betUnits*BET_STEP;
            }
        }
        else
        {
            GuiLabel((Rectangle){ panel.x + 18.0f, panel.y + 35.0f,
                                  410.0f, 26.0f },
                     maxBet == BET_STEP ? "BET 25 CHIPS (MAX)" : "INSUFFICIENT CHIPS");
        }

        Rectangle button = { panel.x + panel.width - 178.0f,
                             panel.y + 30.0f, 154.0f, 40.0f };
        if (drawGuiButton(button, buttonLabel, canContinue))
        {
            if (game->phase == PHASE_BETTING)
                beginRound(game);
            else if (game->chips < (float)BET_STEP)
                resetGame(game);
            else
                game->phase = PHASE_BETTING;
        }
    }
    else if (game->phase == PHASE_PLAYER && !game->animationActive)
    {
        GuiGroupBox(panel, "PLAYER ACTIONS");
        const float buttonWidth = 184.0f;
        const float gap = 14.0f;
        float startX = screenWidth*0.5f -
                       (buttonWidth*3.0f + gap*2.0f)*0.5f;
        float y = panel.y + 24.0f;
        Rectangle hit = { startX, y, buttonWidth, 46.0f };
        Rectangle stand = { startX + buttonWidth + gap, y, buttonWidth, 46.0f };
        Rectangle doubled = { startX + (buttonWidth + gap)*2.0f, y,
                              buttonWidth, 46.0f };

        if (drawGuiButton(hit, "HIT  [SPACE]",
                          game->playerCount < MAX_HAND_SIZE))
            startCardAnimation(game, true, true, ANIMATION_PLAYER_HIT);
        if (drawGuiButton(stand, "STAND  [S]", true))
            startDealerTurn(game);
        if (drawGuiButton(doubled, "DOUBLE  [D]",
                          game->playerCount == 2 && !game->doubleDown &&
                          game->chips >= (float)game->bet))
        {
            game->chips -= (float)game->bet;
            game->bet *= 2;
            game->doubleDown = true;
            startCardAnimation(game, true, true, ANIMATION_DOUBLE_DOWN);
        }
    }
    else if (game->animationActive)
    {
        float progress = game->animationTimer/CARD_ANIMATION_TIME;
        if (progress < 0.0f) progress = 0.0f;
        if (progress > 1.0f) progress = 1.0f;
        GuiProgressBar((Rectangle){ screenWidth*0.5f - 200.0f,
                                   screenHeight - 92.0f, 400.0f, 22.0f },
                       "DEALING", NULL, &progress, 0.0f, 1.0f);
    }

    if (game->phase == PHASE_BETTING || game->phase == PHASE_PLAYER ||
        game->phase == PHASE_ROUND_OVER)
    {
        if (audio->available)
        {
            GuiToggle((Rectangle){ panel.x + 18.0f, panel.y + 76.0f,
                                   105.0f, 24.0f }, "SOUND", &audio->enabled);
            GuiLabel((Rectangle){ panel.x + 132.0f, panel.y + 78.0f,
                                  40.0f, 20.0f }, "VOL");
            GuiSliderBar((Rectangle){ panel.x + 172.0f, panel.y + 79.0f,
                                      210.0f, 18.0f },
                         NULL, NULL, &audio->volume, 0.0f, 1.0f);
        }
        else GuiLabel((Rectangle){ panel.x + 18.0f, panel.y + 77.0f,
                                   300.0f, 22.0f }, "Audio device unavailable");
        GuiCheckBox((Rectangle){ panel.x + 414.0f, panel.y + 77.0f,
                                 170.0f, 22.0f },
                    "DEBUG HUD  [F3]", &options->showDebug);
    }

    const char *hint = localized(ui->chinese,
        "方向键下注  回车开始  空格要牌  S停牌  D加倍  滚轮缩放  F12截图",
        "ARROWS BET  ENTER DEAL  SPACE HIT  S STAND  D DOUBLE  WHEEL ZOOM  F12 SHOT");
    drawCenteredText(ui, hint, screenWidth*0.5f, screenHeight - 35.0f,
                     ui->chinese ? 12.0f : 10.0f, (Color){ 158, 177, 164, 220 });
}

static void setGameGuiStyle(void)
{
    GuiLoadStyleDefault();
    GuiSetStyle(DEFAULT, TEXT_SIZE, 18);
    GuiSetStyle(DEFAULT, BACKGROUND_COLOR, 0x11271fff);
    GuiSetStyle(DEFAULT, BORDER_COLOR_NORMAL, 0x587763ff);
    GuiSetStyle(DEFAULT, BORDER_COLOR_FOCUSED, 0xe7c577ff);
    GuiSetStyle(DEFAULT, BASE_COLOR_NORMAL, 0x244431ff);
    GuiSetStyle(DEFAULT, BASE_COLOR_FOCUSED, 0x386047ff);
    GuiSetStyle(DEFAULT, BASE_COLOR_PRESSED, 0xb99045ff);
    GuiSetStyle(DEFAULT, TEXT_COLOR_NORMAL, 0xf0ead8ff);
    GuiSetStyle(BUTTON, BASE_COLOR_NORMAL, 0x284a35ff);
    GuiSetStyle(BUTTON, BASE_COLOR_FOCUSED, 0x3e7352ff);
    GuiSetStyle(BUTTON, BASE_COLOR_PRESSED, 0xd7b05cff);
}

static void drawDebugHud(const Game *game, const GameOptions *options)
{
    Rectangle panel = { 48.0f, 132.0f, 300.0f, 88.0f };
    char stats[96];
    snprintf(stats, sizeof(stats), "FPS %d | deck %d | phase %d",
             GetFPS(), game->deckCount, game->phase);
    GuiGroupBox(panel, "DEBUG HUD");
    GuiLabel((Rectangle){ panel.x + 8.0f, panel.y + 25.0f,
                          panel.width - 16.0f, 22.0f }, stats);
    snprintf(stats, sizeof(stats), "Zoom %.2f | gamepad %s",
             options->cardCamera.zoom,
             IsGamepadAvailable(0) ? GetGamepadName(0) : "not connected");
    GuiLabel((Rectangle){ panel.x + 8.0f, panel.y + 51.0f,
                          panel.width - 16.0f, 22.0f }, stats);
}

static void updateCardCamera(GameOptions *options)
{
    int width = GetScreenWidth();
    int height = GetScreenHeight();
    if (IsWindowResized() || width != options->cameraScreenWidth ||
        height != options->cameraScreenHeight)
    {
        options->cameraScreenWidth = width;
        options->cameraScreenHeight = height;
        options->cardCamera.offset = (Vector2){ width*0.5f, height*0.5f };
        options->cardCamera.target = options->cardCamera.offset;
    }

    float wheel = GetMouseWheelMove();
    options->cardCamera.zoom += wheel*0.08f;
    if (options->cardCamera.zoom < 0.65f) options->cardCamera.zoom = 0.65f;
    if (options->cardCamera.zoom > 1.65f) options->cardCamera.zoom = 1.65f;

    if (IsMouseButtonDown(MOUSE_BUTTON_MIDDLE))
    {
        Vector2 delta = GetMouseDelta();
        options->cardCamera.target.x -= delta.x/options->cardCamera.zoom;
        options->cardCamera.target.y -= delta.y/options->cardCamera.zoom;
        SetMouseCursor(MOUSE_CURSOR_RESIZE_ALL);
    }
    else SetMouseCursor(MOUSE_CURSOR_DEFAULT);
}

static void drawCustomColorPicker(GameOptions *options)
{
    if (options->tableTheme != 3) return;
    GuiGroupBox((Rectangle){ 42.0f, 165.0f, 224.0f, 174.0f }, "CUSTOM FELT");
    GuiColorPicker((Rectangle){ 52.0f, 192.0f, 150.0f, 132.0f },
                   NULL, &options->customFelt);
}

static void drawRoundHistory(PlayerStats *stats, GameOptions *options)
{
    if (stats->historyCount == 0 || options->tableTheme == 3) return;

    char rowText[ROUND_HISTORY_SIZE][40];
    char *items[ROUND_HISTORY_SIZE];
    for (int row = 0; row < stats->historyCount; row++)
    {
        int index = (stats->historyStart + stats->historyCount - 1 - row) %
                    ROUND_HISTORY_SIZE;
        const RoundSummary *summary = &stats->recentRounds[index];
        const char *result = summary->result == RESULT_BLACKJACK ? "BLACKJACK"
            : summary->result == RESULT_PLAYER_WIN ? "WIN"
            : summary->result == RESULT_PUSH ? "PUSH" : "LOSS";
        snprintf(rowText[row], sizeof(rowText[row]), "%s  %d - %d  $%d",
                 result, summary->playerScore, summary->dealerScore,
                 summary->wager);
        items[row] = rowText[row];
    }

    if (options->historyActive < 0 ||
        options->historyActive >= stats->historyCount)
        options->historyActive = 0;
    GuiGroupBox((Rectangle){ 42.0f, 228.0f, 250.0f, 202.0f }, "RECENT ROUNDS");
    GuiListViewEx((Rectangle){ 50.0f, 250.0f, 234.0f, 142.0f },
                  items, stats->historyCount, &options->historyScroll,
                  &options->historyActive, &options->historyFocus);

    if (options->historyActive < 0 ||
        options->historyActive >= stats->historyCount)
        options->historyActive = 0;
    int selected = (stats->historyStart + stats->historyCount - 1 -
                    options->historyActive) % ROUND_HISTORY_SIZE;
    const RoundSummary *summary = &stats->recentRounds[selected];
    char detail[48];
    snprintf(detail, sizeof(detail), "Player %d  |  Dealer %d  |  Bet %d",
             summary->playerScore, summary->dealerScore, summary->wager);
    GuiLabel((Rectangle){ 50.0f, 397.0f, 234.0f, 24.0f }, detail);
}

static bool gamepadButtonPressed(int button)
{
    return IsGamepadAvailable(0) && IsGamepadButtonPressed(0, button);
}

static void unloadCards(Texture2D faces[4][13], Texture2D *cardBack,
                        Texture2D *felt, bool backLoaded, bool feltLoaded,
                        int facesLoaded)
{
    for (int i = 0; i < facesLoaded; i++)
        UnloadTexture(faces[i/13][i%13]);
    if (backLoaded) UnloadTexture(*cardBack);
    if (feltLoaded) UnloadTexture(*felt);
}

int main(void)
{
    const int screenWidth = 1440;
    const int screenHeight = 960;
    Texture2D faces[4][13] = { 0 };
    Texture2D cardBack = { 0 };
    Texture2D felt = { 0 };
    int facesLoaded = 0;
    bool backLoaded = false;
    bool feltLoaded = false;
    Game game = { 0 };
    GameOptions options = { 0 };
    PlayerStats stats = { 0 };
    GameAudio audio = { 0 };

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(screenWidth, screenHeight, "21 Points | Blackjack");
    SetWindowMinSize(1050, 760);
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);
    SetRandomSeed((unsigned int)time(NULL));
    setGameGuiStyle();
    if (!ChangeDirectory(GetApplicationDirectory()))
        TraceLog(LOG_WARNING, "Could not switch to the executable directory before loading assets");
    loadPlayerStats(&stats);

    for (int suit = 0; suit < 4; suit++)
    {
        for (int rank = 1; rank <= 13; rank++)
        {
            char path[128];
            snprintf(path, sizeof(path), "assets/cards/%s_%d.png",
                     suitNames[suit], rank);
            faces[suit][rank - 1] = LoadTexture(path);
            if (faces[suit][rank - 1].id == 0)
            {
                TraceLog(LOG_ERROR, "Failed to load card texture: %s", path);
                unloadCards(faces, &cardBack, &felt, backLoaded, feltLoaded, facesLoaded);
                CloseWindow();
                return 1;
            }
            facesLoaded++;
        }
    }

    cardBack = LoadTexture("assets/cards/Card_Back.png");
    if (cardBack.id == 0)
    {
        TraceLog(LOG_ERROR, "Failed to load texture: assets/cards/Card_Back.png");
        unloadCards(faces, &cardBack, &felt, backLoaded, feltLoaded, facesLoaded);
        CloseWindow();
        return 1;
    }
    backLoaded = true;

    felt = LoadTexture("assets/cards/Background_Green_Felt.png");
    if (felt.id == 0)
    {
        TraceLog(LOG_ERROR, "Failed to load texture: assets/cards/Background_Green_Felt.png");
        unloadCards(faces, &cardBack, &felt, backLoaded, feltLoaded, facesLoaded);
        CloseWindow();
        return 1;
    }
    feltLoaded = true;

    UiFont ui = loadUiFont();
    audio = initGameAudio();
    options.animationsEnabled = true;
    options.tableTheme = 0;
    options.customFelt = (Color){ 36, 104, 68, 255 };
    options.cardCamera.zoom = 1.0f;
    resetGame(&game);
    options.betUnits = game.bet/BET_STEP;
    bool appShouldExit = false;

    while (!WindowShouldClose())
    {
        if (IsKeyPressed(KEY_ESCAPE) && !options.nameEdit &&
            !options.betSpinnerEdit)
            options.exitDialog = !options.exitDialog;
        if (IsKeyPressed(KEY_F3)) options.showDebug = !options.showDebug;

        float frameDelta = GetFrameTime();
        if (frameDelta > 0.05f) frameDelta = 0.05f;
        float delta = options.animationsEnabled ? frameDelta : CARD_ANIMATION_TIME;
        updateCardCamera(&options);
        updateGame(&game, delta, &audio);
        updateCelebration(&game, frameDelta);
        recordCompletedRound(&game, &stats, &audio);
        if (options.screenshotTimer > 0.0f)
        {
            options.screenshotTimer -= frameDelta;
            if (options.screenshotTimer < 0.0f) options.screenshotTimer = 0.0f;
        }

        bool textEditing = options.nameEdit || options.betSpinnerEdit;
        if (!options.exitDialog && !textEditing &&
            game.phase == PHASE_BETTING)
        {
            float axisX = 0.0f;
            if (IsGamepadAvailable(0) &&
                GetGamepadAxisCount(0) > GAMEPAD_AXIS_LEFT_X)
                axisX = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X);
            if (options.betRepeatTimer > 0.0f)
                options.betRepeatTimer -= delta;
            bool stickAdjust = fabsf(axisX) > 0.65f &&
                               options.betRepeatTimer <= 0.0f;
            bool decreaseBet = IsKeyPressed(KEY_LEFT) ||
                gamepadButtonPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT) ||
                (stickAdjust && axisX < 0.0f);
            bool increaseBet = IsKeyPressed(KEY_RIGHT) ||
                gamepadButtonPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT) ||
                (stickAdjust && axisX > 0.0f);
            if (stickAdjust) options.betRepeatTimer = 0.18f;
            if (decreaseBet && game.bet > BET_STEP) game.bet -= BET_STEP;
            if (increaseBet && game.chips >= (float)(game.bet + BET_STEP))
                game.bet += BET_STEP;
            if (IsKeyPressed(KEY_ENTER) ||
                gamepadButtonPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT))
            {
                if (game.chips >= (float)game.bet) beginRound(&game);
            }
        }
        else if (!options.exitDialog && !textEditing &&
                 game.phase == PHASE_PLAYER && !game.animationActive)
        {
            if ((IsKeyPressed(KEY_SPACE) ||
                 gamepadButtonPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) &&
                game.playerCount < MAX_HAND_SIZE)
                startCardAnimation(&game, true, true, ANIMATION_PLAYER_HIT);
            else if (IsKeyPressed(KEY_S) ||
                     gamepadButtonPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT))
                startDealerTurn(&game);
            else if ((IsKeyPressed(KEY_D) ||
                      gamepadButtonPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) &&
                     game.playerCount == 2 &&
                     !game.doubleDown && game.chips >= (float)game.bet)
            {
                game.chips -= (float)game.bet;
                game.bet *= 2;
                game.doubleDown = true;
                startCardAnimation(&game, true, true, ANIMATION_DOUBLE_DOWN);
            }
        }
        else if (!options.exitDialog && !textEditing &&
                 game.phase == PHASE_ROUND_OVER &&
                 (IsKeyPressed(KEY_ENTER) ||
                  gamepadButtonPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT)))
        {
            if (game.chips < (float)BET_STEP) resetGame(&game);
            else game.phase = PHASE_BETTING;
        }

        bool takeScreenshot = !options.exitDialog && IsKeyPressed(KEY_F12);
        BeginDrawing();
        ClearBackground(feltDark);
        drawFelt(&felt, &options);
        if (!options.exitDialog)
            drawHud(&ui, &game, &cardBack, &options, &stats);
        BeginMode2D(options.cardCamera);
        drawCardHand(&game, faces, &cardBack, false);
        drawCardHand(&game, faces, &cardBack, true);
        if (game.animationActive) drawAnimatedCard(&game, faces, &cardBack);
        EndMode2D();
        drawCelebration(&game);
        drawStatus(&ui, &game);
        if (options.showDebug) drawDebugHud(&game, &options);
        if (!options.exitDialog)
        {
            drawControls(&ui, &game, &options, &audio);
            drawRoundHistory(&stats, &options);
            drawCustomColorPicker(&options);
        }
        else
        {
            int exitChoice = 0;
            if (GuiMessageBox(
                    (Rectangle){ GetScreenWidth()*0.5f - 190.0f,
                                 GetScreenHeight()*0.5f - 90.0f, 380.0f, 180.0f },
                    "EXIT BLACKJACK", "Leave this table?",
                    "STAY;EXIT", &exitChoice) == RESULT_PRESSED)
            {
                options.exitDialog = false;
                appShouldExit = exitChoice == 2;
            }
        }
        if (options.screenshotTimer > 0.0f)
            drawCenteredText(&ui, "SCREENSHOT SAVED", GetScreenWidth()*0.5f,
                             112.0f, 14.0f, gold);
        if (takeScreenshot) TakeScreenshot(SCREENSHOT_FILE);
        EndDrawing();
        if (takeScreenshot) options.screenshotTimer = 2.0f;
        if (appShouldExit) break;
    }

    savePlayerStats(&stats);
    unloadGameAudio(&audio);
    if (ui.chinese) UnloadFont(ui.font);
    unloadCards(faces, &cardBack, &felt, backLoaded, feltLoaded, facesLoaded);
    CloseWindow();
    return 0;
}
