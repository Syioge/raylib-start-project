#include "game.h"

#include "raygui.h"

#include <math.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define PROFILE_FILE "cardstorm_profile.txt"
#define SCREENSHOT_FILE "cardstorm_screenshot.png"
#define PLAYER_NAME_SIZE 24
#define RECENT_RUNS 8
#define MAP_WIDTH 220
#define MAP_HEIGHT 160

typedef struct {
    Texture2D cards[4][13];
    Texture2D back;
    Texture2D felt;
    Texture2D droppedAvatar;
    RenderTexture2D minimap;
    Shader arenaShader;
    Sound shotSound;
    Sound hurtSound;
    Sound levelSound;
    Sound gameOverSound;
    int cardsLoaded;
    int timeUniform;
    bool backLoaded;
    bool feltLoaded;
    bool avatarLoaded;
    bool minimapLoaded;
    bool shaderLoaded;
    bool audioReady;
} Resources;

typedef struct {
    char name[PLAYER_NAME_SIZE];
    int bestScore;
    int bestWave;
    int runs;
    int recentScores[RECENT_RUNS];
    int recentCount;
} Profile;

typedef struct {
    int difficulty;
    int menuTab;
    int tabScroll;
    int historyScroll;
    int historyActive;
    int historyFocus;
    int weapon;
    int theme;
    int themeEdit;
    int messageChoice;
    int dialog;
    bool nameEdit;
    bool difficultyEdit;
    bool showMinimap;
    bool showParticles;
    bool showDebug;
    bool soundEnabled;
    bool settingsOpen;
    float volume;
    float zoom;
    float noticeTimer;
    Vector2 spawnCell;
    Vector2 spawnPoint;
    Color customFelt;
    Color playerTint;
} AppOptions;

enum {
    DIALOG_NONE,
    DIALOG_EXIT,
    DIALOG_RESET_RECORD
};

static const char *suitNames[] = { "Clubs", "Diamonds", "Hearts", "Spades" };
static const Color palette[] = {
    { 20, 70, 50, 255 }, { 19, 53, 78, 255 }, { 59, 38, 78, 255 }
};

static float clampf(float value, float minimum, float maximum)
{
    if (value < minimum) return minimum;
    if (value > maximum) return maximum;
    return value;
}

static Vector2 add(Vector2 a, Vector2 b)
{
    return (Vector2){ a.x + b.x, a.y + b.y };
}

static Vector2 subtract(Vector2 a, Vector2 b)
{
    return (Vector2){ a.x - b.x, a.y - b.y };
}

static Vector2 scale(Vector2 value, float amount)
{
    return (Vector2){ value.x*amount, value.y*amount };
}

static Vector2 normalize(Vector2 value)
{
    float length = sqrtf(value.x*value.x + value.y*value.y);
    if (length < 0.001f) return (Vector2){ 0.0f, 0.0f };
    return scale(value, 1.0f/length);
}

static Sound makeTone(float frequency, float seconds)
{
    const unsigned int sampleRate = 22050;
    unsigned int frameCount = (unsigned int)(sampleRate*seconds);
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
        samples[i] = (short)(sinf(2.0f*PI*frequency*(float)i/sampleRate)*
                             envelope*6000.0f);
    }

    Wave wave = { frameCount, sampleRate, 16, 1, samples };
    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}

static void loadProfile(Profile *profile)
{
    memset(profile, 0, sizeof(*profile));
    snprintf(profile->name, sizeof(profile->name), "PLAYER");
    if (!FileExists(PROFILE_FILE)) return;

    char *text = LoadFileText(PROFILE_FILE);
    if (text == NULL)
    {
        TraceLog(LOG_WARNING, "Could not read profile: %s", PROFILE_FILE);
        return;
    }

    Profile loaded = { 0 };
    char *line = strtok(text, "\r\n");
    bool valid = line != NULL && strcmp(line, "CARDSTORM1") == 0;
    if (valid)
    {
        line = strtok(NULL, "\r\n");
        valid = line != NULL &&
            sscanf(line, "%d %d %d %d", &loaded.bestScore, &loaded.bestWave,
                   &loaded.runs, &loaded.recentCount) == 4;
    }
    if (valid)
    {
        line = strtok(NULL, "\r\n");
        valid = line != NULL && line[0] != '\0' &&
                strlen(line) < sizeof(loaded.name);
        if (valid) snprintf(loaded.name, sizeof(loaded.name), "%s", line);
    }
    if (valid)
    {
        valid = loaded.recentCount >= 0 && loaded.recentCount <= RECENT_RUNS &&
                loaded.bestScore >= 0 && loaded.bestWave >= 0 && loaded.runs >= 0;
        line = strtok(NULL, "\r\n");
        int scoreCount = 0;
        if (line != NULL)
        {
            char *token = strtok(line, " ");
            while (token != NULL && scoreCount < RECENT_RUNS)
            {
                char *end = NULL;
                long score = strtol(token, &end, 10);
                if (end == token || *end != '\0' || score < 0 || score > INT_MAX)
                {
                    valid = false;
                    break;
                }
                loaded.recentScores[scoreCount++] = (int)score;
                token = strtok(NULL, " ");
            }
        }
        if (scoreCount != loaded.recentCount) valid = false;
    }
    UnloadFileText(text);
    if (valid)
    {
        *profile = loaded;
    }
    else
    {
        TraceLog(LOG_WARNING, "Profile has an invalid format: %s", PROFILE_FILE);
        snprintf(profile->name, sizeof(profile->name), "PLAYER");
    }
}

static void saveProfile(const Profile *profile)
{
    char text[256];
    int written = snprintf(text, sizeof(text), "CARDSTORM1\n%d %d %d %d\n%s\n",
                           profile->bestScore, profile->bestWave, profile->runs,
                           profile->recentCount, profile->name);
    if (written < 0 || (size_t)written >= sizeof(text))
    {
        TraceLog(LOG_ERROR, "Could not serialize player profile");
        return;
    }
    size_t used = (size_t)written;
    for (int i = 0; i < profile->recentCount; i++)
    {
        written = snprintf(text + used, sizeof(text) - used, "%s%d",
                           i == 0 ? "" : " ", profile->recentScores[i]);
        if (written < 0 || (size_t)written >= sizeof(text) - used)
        {
            TraceLog(LOG_ERROR, "Could not serialize recent run scores");
            return;
        }
        used += (size_t)written;
    }
    written = snprintf(text + used, sizeof(text) - used, "\n");
    if (written < 0 || (size_t)written >= sizeof(text) - used)
    {
        TraceLog(LOG_ERROR, "Could not finish serializing player profile");
        return;
    }
    if (!SaveFileText(PROFILE_FILE, text))
        TraceLog(LOG_ERROR, "Could not save player profile: %s", PROFILE_FILE);
}

static void recordRun(Profile *profile, const Game *game)
{
    int score = GameCurrentScore(game);
    profile->runs++;
    if (score > profile->bestScore) profile->bestScore = score;
    if (game->wave > profile->bestWave) profile->bestWave = game->wave;
    if (profile->recentCount < RECENT_RUNS)
        profile->recentCount++;
    for (int i = profile->recentCount - 1; i > 0; i--)
        profile->recentScores[i] = profile->recentScores[i - 1];
    profile->recentScores[0] = score;
    saveProfile(profile);
}

static void unloadResources(Resources *resources)
{
    for (int i = 0; i < resources->cardsLoaded; i++)
        UnloadTexture(resources->cards[i/13][i%13]);
    if (resources->backLoaded) UnloadTexture(resources->back);
    if (resources->feltLoaded) UnloadTexture(resources->felt);
    if (resources->avatarLoaded) UnloadTexture(resources->droppedAvatar);
    if (resources->minimapLoaded) UnloadRenderTexture(resources->minimap);
    if (resources->shaderLoaded) UnloadShader(resources->arenaShader);
    if (resources->audioReady)
    {
        UnloadSound(resources->shotSound);
        UnloadSound(resources->hurtSound);
        UnloadSound(resources->levelSound);
        UnloadSound(resources->gameOverSound);
        CloseAudioDevice();
    }
}

static bool loadResources(Resources *resources)
{
    memset(resources, 0, sizeof(*resources));
    for (int suit = 0; suit < 4; suit++)
    {
        for (int rank = 1; rank <= 13; rank++)
        {
            char path[128];
            snprintf(path, sizeof(path), "assets/cards/%s_%d.png",
                     suitNames[suit], rank);
            Texture2D card = LoadTexture(path);
            if (card.id == 0)
            {
                TraceLog(LOG_ERROR, "Could not load card art: %s", path);
                unloadResources(resources);
                return false;
            }
            SetTextureFilter(card, TEXTURE_FILTER_BILINEAR);
            resources->cards[suit][rank - 1] = card;
            resources->cardsLoaded++;
        }
    }

    resources->back = LoadTexture("assets/cards/Card_Back.png");
    if (resources->back.id == 0)
    {
        TraceLog(LOG_ERROR, "Could not load assets/cards/Card_Back.png");
        unloadResources(resources);
        return false;
    }
    resources->backLoaded = true;
    resources->felt = LoadTexture("assets/cards/Background_Green_Felt.png");
    if (resources->felt.id == 0)
    {
        TraceLog(LOG_ERROR, "Could not load the felt arena texture");
        unloadResources(resources);
        return false;
    }
    resources->feltLoaded = true;
    SetTextureWrap(resources->felt, TEXTURE_WRAP_REPEAT);

    resources->minimap = LoadRenderTexture(MAP_WIDTH, MAP_HEIGHT);
    resources->minimapLoaded = resources->minimap.id != 0;
    if (!resources->minimapLoaded)
        TraceLog(LOG_WARNING, "Minimap render texture is unavailable");

    resources->arenaShader = LoadShader(NULL, "assets/shaders/arena.fs");
    resources->shaderLoaded = resources->arenaShader.id != 0;
    if (resources->shaderLoaded)
        resources->timeUniform = GetShaderLocation(resources->arenaShader, "time");
    else
        TraceLog(LOG_WARNING, "Arena shader unavailable; using the plain felt texture");

    InitAudioDevice();
    resources->audioReady = IsAudioDeviceReady();
    if (resources->audioReady)
    {
        resources->shotSound = makeTone(620.0f, 0.07f);
        resources->hurtSound = makeTone(145.0f, 0.20f);
        resources->levelSound = makeTone(880.0f, 0.25f);
        resources->gameOverSound = makeTone(190.0f, 0.38f);
    }
    else
    {
        TraceLog(LOG_WARNING, "Audio device unavailable; game will run silently");
    }
    return true;
}

static void playSound(Resources *resources, Sound sound, const AppOptions *options)
{
    if (!resources->audioReady || !options->soundEnabled || sound.frameCount == 0)
        return;
    SetSoundVolume(sound, options->volume);
    PlaySound(sound);
}

static void setGuiStyle(void)
{
    GuiLoadStyleDefault();
    GuiSetStyle(DEFAULT, TEXT_SIZE, 18);
    GuiSetStyle(DEFAULT, BACKGROUND_COLOR, 0x101d2aff);
    GuiSetStyle(DEFAULT, BORDER_COLOR_NORMAL, 0x52667aff);
    GuiSetStyle(DEFAULT, BORDER_COLOR_FOCUSED, 0x80e0d0ff);
    GuiSetStyle(DEFAULT, BASE_COLOR_NORMAL, 0x1b3040ff);
    GuiSetStyle(DEFAULT, BASE_COLOR_FOCUSED, 0x315a68ff);
    GuiSetStyle(DEFAULT, BASE_COLOR_PRESSED, 0x47a69aff);
    GuiSetStyle(DEFAULT, TEXT_COLOR_NORMAL, 0xf3f1e7ff);
    GuiSetStyle(BUTTON, BASE_COLOR_NORMAL, 0x225342ff);
    GuiSetStyle(BUTTON, BASE_COLOR_FOCUSED, 0x347c62ff);
    GuiSetStyle(BUTTON, BASE_COLOR_PRESSED, 0x58c9a0ff);
}

static bool loadDroppedAvatar(Resources *resources, const char *path)
{
    if (!IsFileExtension(path, ".png") && !IsFileExtension(path, ".jpg") &&
        !IsFileExtension(path, ".jpeg"))
    {
        TraceLog(LOG_WARNING, "Dropped avatar must be a PNG or JPEG: %s", path);
        return false;
    }

    Image image = LoadImage(path);
    if (image.data == NULL)
    {
        TraceLog(LOG_WARNING, "Could not read dropped avatar: %s", path);
        return false;
    }
    ImageResize(&image, 128, 128);
    Texture2D avatar = LoadTextureFromImage(image);
    UnloadImage(image);
    if (avatar.id == 0)
    {
        TraceLog(LOG_WARNING, "Could not upload dropped avatar texture");
        return false;
    }

    SetTextureFilter(avatar, TEXTURE_FILTER_BILINEAR);
    if (resources->avatarLoaded) UnloadTexture(resources->droppedAvatar);
    resources->droppedAvatar = avatar;
    resources->avatarLoaded = true;
    return true;
}

static void processDroppedFiles(Resources *resources)
{
    if (!IsFileDropped()) return;
    FilePathList dropped = LoadDroppedFiles();
    for (unsigned int i = 0; i < dropped.count; i++)
        loadDroppedAvatar(resources, dropped.paths[i]);
    UnloadDroppedFiles(dropped);
}

static Color tableTint(const AppOptions *options)
{
    if (options->theme >= 0 && options->theme < 3) return palette[options->theme];
    return options->customFelt;
}

static void drawMenuBackdrop(Resources *resources, const AppOptions *options)
{
    float width = (float)GetScreenWidth();
    float height = (float)GetScreenHeight();
    ClearBackground((Color){ 8, 17, 26, 255 });
    DrawTexturePro(resources->felt,
        (Rectangle){ 0.0f, 0.0f, width, height },
        (Rectangle){ 0.0f, 0.0f, width, height }, (Vector2){ 0.0f, 0.0f },
        0.0f, ColorBrightness(tableTint(options), 0.25f));
    DrawRectangleGradientV(0, 0, GetScreenWidth(), GetScreenHeight(),
                           (Color){ 3, 10, 20, 115 }, (Color){ 5, 14, 23, 235 });
}

static void drawParticleField(const Game *game, bool enabled)
{
    if (!enabled) return;
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < MAX_PARTICLES; i++)
    {
        const GameParticle *particle = &game->particles[i];
        if (!particle->active) continue;
        float alpha = clampf(particle->life/particle->maxLife, 0.0f, 1.0f);
        DrawCircleGradient(particle->position, particle->radius,
                           Fade(particle->color, alpha),
                           Fade(particle->color, 0.0f));
    }
    EndBlendMode();
}

static void drawArena(const Game *game, Resources *resources,
                      const AppOptions *options)
{
    BeginMode2D(game->camera);

    Rectangle source = { 0.0f, 0.0f, WORLD_WIDTH, WORLD_HEIGHT };
    Rectangle world = { 0.0f, 0.0f, WORLD_WIDTH, WORLD_HEIGHT };
    if (resources->shaderLoaded)
    {
        float time = (float)GetTime();
        if (resources->timeUniform >= 0)
            SetShaderValue(resources->arenaShader, resources->timeUniform,
                           &time, SHADER_UNIFORM_FLOAT);
        BeginShaderMode(resources->arenaShader);
    }
    DrawTexturePro(resources->felt, source, world, (Vector2){ 0.0f, 0.0f },
                   0.0f, ColorBrightness(tableTint(options), 0.35f));
    if (resources->shaderLoaded) EndShaderMode();

    DrawRectangleLinesEx(world, 8.0f, (Color){ 225, 202, 143, 230 });
    if (options->showDebug)
    {
        for (int x = 200; x < (int)WORLD_WIDTH; x += 200)
            DrawLineEx((Vector2){ (float)x, 0.0f },
                       (Vector2){ (float)x, WORLD_HEIGHT }, 1.0f,
                       (Color){ 235, 239, 242, 25 });
        for (int y = 200; y < (int)WORLD_HEIGHT; y += 200)
            DrawLineEx((Vector2){ 0.0f, (float)y },
                       (Vector2){ WORLD_WIDTH, (float)y }, 1.0f,
                       (Color){ 235, 239, 242, 25 });
    }

    for (int i = 0; i < MAX_PICKUPS; i++)
    {
        const ExperienceOrb *orb = &game->orbs[i];
        if (!orb->active) continue;
        DrawPoly(orb->position, 4, orb->radius, 45.0f,
                 (Color){ 104, 210, 255, 230 });
        DrawCircleGradient(orb->position, orb->radius*0.55f,
                           (Color){ 236, 250, 255, 255 },
                           (Color){ 93, 196, 255, 0 });
    }

    for (int i = 0; i < MAX_ENEMIES; i++)
    {
        const Enemy *enemy = &game->enemies[i];
        if (!enemy->active) continue;
        const Texture2D *texture = &resources->cards[enemy->cardId/13][enemy->cardId%13];
        float size = enemy->radius*2.0f;
        float angle = atan2f(enemy->velocity.y, enemy->velocity.x)*RAD2DEG + 90.0f;
        DrawTexturePro(*texture,
            (Rectangle){ 0.0f, 0.0f, (float)texture->width, (float)texture->height },
            (Rectangle){ enemy->position.x, enemy->position.y, size, size*1.38f },
            (Vector2){ size*0.5f, size*0.69f }, angle,
            enemy->boss ? (Color){ 255, 170, 125, 255 } : WHITE);
        if (enemy->health > 1)
        {
            float ratio = clampf((float)enemy->health/(float)enemy->maxHealth,
                                 0.0f, 1.0f);
            DrawRectangle((int)(enemy->position.x - size*0.5f),
                          (int)(enemy->position.y - size*0.72f),
                          (int)(size*ratio), 4, (Color){ 255, 100, 106, 230 });
        }
    }

    for (int i = 0; i < MAX_SHOTS; i++)
    {
        const Shot *shot = &game->shots[i];
        if (!shot->active) continue;
        DrawPoly(shot->position, 5, shot->radius, (float)(GetTime()*360.0),
                 (Color){ 255, 233, 167, 255 });
        DrawCircleGradient(shot->position, shot->radius*0.7f, WHITE,
                           (Color){ 255, 163, 72, 0 });
    }

    drawParticleField(game, options->showParticles);

    const Texture2D *playerTexture = resources->avatarLoaded
        ? &resources->droppedAvatar : &resources->back;
    float playerSize = game->player.radius*2.5f;
    float playerAngle = 0.0f;
    if (game->player.velocity.x != 0.0f || game->player.velocity.y != 0.0f)
        playerAngle = atan2f(game->player.velocity.y,
                             game->player.velocity.x)*RAD2DEG + 90.0f;
    DrawTexturePro(*playerTexture,
        (Rectangle){ 0.0f, 0.0f, (float)playerTexture->width,
                     (float)playerTexture->height },
        (Rectangle){ game->player.position.x, game->player.position.y,
                     playerSize, playerSize*1.35f },
        (Vector2){ playerSize*0.5f, playerSize*0.675f }, playerAngle,
        options->playerTint);
    if (game->player.hurtTimer > 0.0f)
    {
        float pulse = 28.0f + sinf((float)GetTime()*22.0f)*3.0f;
        DrawRingLines(game->player.position, pulse, pulse + 3.0f,
                      0.0f, 360.0f, 32, (Color){ 255, 245, 194, 220 });
    }
    EndMode2D();
}

static void drawMinimap(const Game *game, Resources *resources,
                        const AppOptions *options, Rectangle bounds)
{
    if (!resources->minimapLoaded) return;
    BeginTextureMode(resources->minimap);
    ClearBackground((Color){ 8, 21, 28, 255 });
    DrawRectangleLinesEx((Rectangle){ 1.0f, 1.0f, MAP_WIDTH - 2.0f,
                                      MAP_HEIGHT - 2.0f },
                         2.0f, (Color){ 224, 201, 140, 180 });
    for (int i = 0; i < MAX_ENEMIES; i++)
    {
        const Enemy *enemy = &game->enemies[i];
        if (!enemy->active) continue;
        Vector2 point = {
            enemy->position.x/WORLD_WIDTH*MAP_WIDTH,
            enemy->position.y/WORLD_HEIGHT*MAP_HEIGHT
        };
        DrawCircleV(point, enemy->boss ? 5.0f : 2.5f,
                    enemy->boss ? RED : (Color){ 239, 113, 111, 255 });
    }
    Vector2 player = {
        game->player.position.x/WORLD_WIDTH*MAP_WIDTH,
        game->player.position.y/WORLD_HEIGHT*MAP_HEIGHT
    };
    DrawCircleGradient(player, 6.0f, WHITE, options->playerTint);
    EndTextureMode();

    DrawTexturePro(resources->minimap.texture,
        (Rectangle){ 0.0f, 0.0f, (float)MAP_WIDTH, -(float)MAP_HEIGHT },
        bounds, (Vector2){ 0.0f, 0.0f }, 0.0f, WHITE);
    DrawRectangleLinesEx(bounds, 2.0f, (Color){ 223, 199, 143, 220 });
}

static void updateCamera(Game *game, AppOptions *options, float delta)
{
    game->camera.offset = (Vector2){ GetScreenWidth()*0.5f,
                                     GetScreenHeight()*0.5f };
    float follow = clampf(delta*6.0f, 0.0f, 1.0f);
    game->camera.target.x += (game->player.position.x - game->camera.target.x)*follow;
    game->camera.target.y += (game->player.position.y - game->camera.target.y)*follow;
    game->camera.zoom = options->zoom;
    options->zoom = clampf(options->zoom + GetMouseWheelMove()*0.08f, 0.65f, 1.45f);
}

static void drawTitle(Profile *profile, AppOptions *options, bool *startRun)
{
    float width = (float)GetScreenWidth();
    float centerX = width*0.5f;
    Rectangle panel = { centerX - 370.0f, 170.0f, 740.0f,
                        (float)GetScreenHeight() - 210.0f };
    DrawText("CARDSTORM", (int)(centerX - 230.0f), 48, 54,
             (Color){ 239, 218, 164, 255 });
    DrawText("TABLETOP SURVIVORS", (int)(centerX - 160.0f), 108, 20,
             (Color){ 186, 212, 215, 255 });

    if (options->dialog != DIALOG_NONE)
    {
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(),
                      (Color){ 4, 9, 17, 185 });
        int choice = 0;
        const char *title = options->dialog == DIALOG_EXIT ? "QUIT CARDSTORM"
                                                            : "RESET RECORD";
        const char *message = options->dialog == DIALOG_EXIT
            ? "Close the game?" : "Erase your saved stats and recent runs?";
        if (GuiMessageBox((Rectangle){ centerX - 190.0f,
                                       GetScreenHeight()*0.5f - 85.0f,
                                       380.0f, 170.0f },
                          title, message, "CANCEL;CONFIRM", &choice) == RESULT_PRESSED)
        {
            if (choice == 2 && options->dialog == DIALOG_RESET_RECORD)
            {
                profile->bestScore = 0;
                profile->bestWave = 0;
                profile->runs = 0;
                profile->recentCount = 0;
                saveProfile(profile);
            }
            if (choice == 2 && options->dialog == DIALOG_EXIT)
                options->messageChoice = 2;
            options->dialog = DIALOG_NONE;
        }
        return;
    }

    GuiTabBar((Rectangle){ centerX - 280.0f, 145.0f, 560.0f, 32.0f },
              "PLAY;RECORDS;SETTINGS", &options->tabScroll, &options->menuTab);
    GuiGroupBox(panel, options->menuTab == 0 ? "NEW RUN"
                           : options->menuTab == 1 ? "HALL OF FAME" : "GAME SETTINGS");

    if (options->menuTab == 0)
    {
        GuiLabel((Rectangle){ panel.x + 30.0f, panel.y + 42.0f, 210.0f, 24.0f },
                 "CALLSIGN");
        if (GuiTextBox((Rectangle){ panel.x + 30.0f, panel.y + 68.0f, 250.0f, 34.0f },
                       profile->name, PLAYER_NAME_SIZE, options->nameEdit) ==
            RESULT_PRESSED)
        {
            options->nameEdit = !options->nameEdit;
            if (!options->nameEdit)
            {
                if (profile->name[0] == '\0')
                    snprintf(profile->name, sizeof(profile->name), "PLAYER");
                saveProfile(profile);
            }
        }

        GuiLabel((Rectangle){ panel.x + 30.0f, panel.y + 119.0f, 250.0f, 24.0f },
                 "DIFFICULTY  (0 EASY - 2 HARD)");
        if (GuiSpinner((Rectangle){ panel.x + 30.0f, panel.y + 146.0f,
                                    250.0f, 34.0f },
                       NULL, &options->difficulty, 0, 2,
                       options->difficultyEdit) == RESULT_PRESSED)
            options->difficultyEdit = !options->difficultyEdit;

        GuiLabel((Rectangle){ panel.x + 30.0f, panel.y + 199.0f, 270.0f, 24.0f },
                 "WEAPON");
        GuiToggleGroup((Rectangle){ panel.x + 30.0f, panel.y + 226.0f,
                                    390.0f, 38.0f },
                       "SINGLE;SPREAD;RAPID", &options->weapon);

        GuiLabel((Rectangle){ panel.x + 462.0f, panel.y + 42.0f, 220.0f, 24.0f },
                 "CHOOSE DROP ZONE");
        Rectangle grid = { panel.x + 462.0f, panel.y + 72.0f, 192.0f, 144.0f };
        Vector2 cell = { -1.0f, -1.0f };
        int gridResult = GuiGrid(grid, NULL, 48.0f, 4, &cell);
        if (gridResult == RESULT_PRESSED && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
            cell.x >= 0.0f && cell.x < 4.0f && cell.y >= 0.0f && cell.y < 3.0f)
            options->spawnCell = cell;
        Vector2 marker = {
            grid.x + (options->spawnCell.x + 0.5f)*48.0f,
            grid.y + (options->spawnCell.y + 0.5f)*48.0f
        };
        DrawCircleV(marker, 7.0f, (Color){ 255, 206, 112, 255 });
        GuiLabel((Rectangle){ panel.x + 462.0f, panel.y + 229.0f,
                              230.0f, 46.0f }, "Move with WASD or a gamepad.\nAim with mouse; dash with Space.");

        GuiLabel((Rectangle){ panel.x + 30.0f, panel.y + 298.0f, 370.0f, 26.0f },
                 "DROP A PNG/JPEG AVATAR INTO THE WINDOW");
        Rectangle startButton = { centerX - 110.0f, panel.y + panel.height - 70.0f,
                                  220.0f, 48.0f };
        if (GuiButton(startButton, "START SURVIVING"))
        {
            options->spawnPoint = (Vector2){
                (options->spawnCell.x + 0.5f)*WORLD_WIDTH/4.0f,
                (options->spawnCell.y + 0.5f)*WORLD_HEIGHT/3.0f
            };
            *startRun = true;
        }
    }
    else if (options->menuTab == 1)
    {
        char best[96];
        snprintf(best, sizeof(best), "BEST SCORE  %d     BEST WAVE  %d     RUNS  %d",
                 profile->bestScore, profile->bestWave, profile->runs);
        GuiLabel((Rectangle){ panel.x + 28.0f, panel.y + 44.0f,
                              panel.width - 56.0f, 28.0f }, best);
        char rows[RECENT_RUNS][48];
        char *items[RECENT_RUNS];
        for (int i = 0; i < profile->recentCount; i++)
        {
            snprintf(rows[i], sizeof(rows[i]), "RUN %02d   SCORE %d",
                     i + 1, profile->recentScores[i]);
            items[i] = rows[i];
        }
        if (profile->recentCount > 0)
        {
            GuiListViewEx((Rectangle){ panel.x + 28.0f, panel.y + 88.0f,
                                       panel.width - 56.0f, 250.0f },
                          items, profile->recentCount, &options->historyScroll,
                          &options->historyActive, &options->historyFocus);
        }
        else GuiLabel((Rectangle){ panel.x + 28.0f, panel.y + 100.0f,
                                   panel.width - 56.0f, 28.0f },
                      "Complete a run to start your record.");
        if (GuiButton((Rectangle){ panel.x + 28.0f, panel.y + 365.0f,
                                   190.0f, 38.0f }, "RESET RECORD"))
            options->dialog = DIALOG_RESET_RECORD;
    }
    else
    {
        GuiCheckBox((Rectangle){ panel.x + 30.0f, panel.y + 48.0f,
                                 220.0f, 30.0f }, "SHOW MINIMAP",
                    &options->showMinimap);
        GuiCheckBox((Rectangle){ panel.x + 30.0f, panel.y + 84.0f,
                                 220.0f, 30.0f }, "PARTICLE EFFECTS",
                    &options->showParticles);
        GuiCheckBox((Rectangle){ panel.x + 30.0f, panel.y + 120.0f,
                                 220.0f, 30.0f }, "DEBUG GRID / HUD",
                    &options->showDebug);
        GuiToggle((Rectangle){ panel.x + 30.0f, panel.y + 164.0f,
                               170.0f, 30.0f }, "SOUND",
                   &options->soundEnabled);
        GuiLabel((Rectangle){ panel.x + 30.0f, panel.y + 205.0f,
                              80.0f, 24.0f }, "VOLUME");
        GuiSliderBar((Rectangle){ panel.x + 120.0f, panel.y + 205.0f,
                                  250.0f, 24.0f }, NULL, NULL,
                     &options->volume, 0.0f, 1.0f);
        GuiLabel((Rectangle){ panel.x + 30.0f, panel.y + 250.0f,
                              220.0f, 24.0f }, "ARENA PALETTE");
        if (GuiDropdownBox((Rectangle){ panel.x + 30.0f, panel.y + 278.0f,
                                        200.0f, 34.0f },
                           "EMERALD;OCEAN;VIOLET;CUSTOM",
                           &options->theme, options->themeEdit))
            options->themeEdit = !options->themeEdit;
        if (options->theme == 3)
            GuiColorPicker((Rectangle){ panel.x + 270.0f, panel.y + 260.0f,
                                        150.0f, 125.0f },
                           NULL, &options->customFelt);
        GuiLabel((Rectangle){ panel.x + 30.0f, panel.y + 340.0f,
                              190.0f, 24.0f }, "PLAYER CARD COLOR");
        GuiColorPicker((Rectangle){ panel.x + 30.0f, panel.y + 368.0f,
                                    150.0f, 125.0f },
                       NULL, &options->playerTint);
    }

}

static GameInput readGameInput(const Game *game)
{
    GameInput input = { 0 };
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) input.move.y -= 1.0f;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) input.move.y += 1.0f;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) input.move.x -= 1.0f;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) input.move.x += 1.0f;

    if (IsGamepadAvailable(0))
    {
        if (GetGamepadAxisCount(0) > GAMEPAD_AXIS_LEFT_Y)
        {
            input.move.x += GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X);
            input.move.y += GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y);
        }
        if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_UP)) input.move.y -= 1.0f;
        if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_DOWN)) input.move.y += 1.0f;
        if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_LEFT)) input.move.x -= 1.0f;
        if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) input.move.x += 1.0f;
        input.dashPressed = IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    }

    if (GetTouchPointCount() > 0)
    {
        Vector2 touch = GetTouchPosition(0);
        if (touch.x < GetScreenWidth()*0.48f)
        {
            Vector2 worldTouch = GetScreenToWorld2D(touch, game->camera);
            input.move = add(input.move, normalize(subtract(worldTouch,
                                                             game->player.position)));
        }
    }
    input.dashPressed = input.dashPressed || IsKeyPressed(KEY_SPACE) ||
        IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) ||
        GetGestureDetected() == GESTURE_DOUBLETAP;
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT))
    {
        input.hasAim = true;
        input.aimWorld = GetScreenToWorld2D(GetMousePosition(), game->camera);
    }
    return input;
}

static void drawGameHud(Game *game, Resources *resources,
                        AppOptions *options, const Profile *profile)
{
    char status[96];
    snprintf(status, sizeof(status), "%s   SCORE %d   WAVE %d   KILLS %d",
             profile->name, GameCurrentScore(game), game->wave, game->kills);
    GuiGroupBox((Rectangle){ 20.0f, 16.0f, 460.0f, 126.0f }, "RUN STATUS");
    GuiLabel((Rectangle){ 34.0f, 38.0f, 430.0f, 24.0f }, status);
    float health = (float)game->player.health;
    float experience = (float)game->player.xp;
    GuiProgressBar((Rectangle){ 34.0f, 68.0f, 420.0f, 22.0f },
                   "HP", NULL, &health, 0.0f, (float)game->player.maxHealth);
    GuiProgressBar((Rectangle){ 34.0f, 99.0f, 420.0f, 18.0f },
                   "XP", NULL, &experience, 0.0f,
                   (float)game->player.nextLevelXp);

    if (options->showMinimap)
        drawMinimap(game, resources, options,
                    (Rectangle){ GetScreenWidth() - 244.0f, 18.0f, 220.0f, 160.0f });
    Rectangle pause = { GetScreenWidth() - 154.0f, 190.0f, 130.0f, 36.0f };
    if (GuiButton(pause, "PAUSE  [P]")) game->phase = GAME_PAUSED;

    if (options->showDebug)
    {
        DrawFPS(18, GetScreenHeight() - 72);
        snprintf(status, sizeof(status), "Zoom %.2f | entities %d/%d",
                 game->camera.zoom, game->kills, MAX_ENEMIES);
        GuiLabel((Rectangle){ 18.0f, GetScreenHeight() - 48.0f,
                              350.0f, 22.0f }, status);
    }

    GuiStatusBar((Rectangle){ 16.0f, GetScreenHeight() - 28.0f,
                              GetScreenWidth() - 32.0f, 24.0f },
                 "WASD move  |  Mouse aim  |  Space/right-click dash  |  Wheel zoom  |  F11 fullscreen  |  F12 screenshot");
    if (game->damageFlash > 0.0f)
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(),
                      Fade(RED, game->damageFlash*0.18f));
}

static void drawSettingsPanel(AppOptions *options)
{
    Rectangle panel = { GetScreenWidth() - 332.0f, 244.0f, 310.0f,
                        GetScreenHeight() - 270.0f };
    GuiGroupBox(panel, "LIVE SETTINGS");
    GuiCheckBox((Rectangle){ panel.x + 18.0f, panel.y + 34.0f,
                             245.0f, 28.0f }, "MINIMAP",
                &options->showMinimap);
    GuiCheckBox((Rectangle){ panel.x + 18.0f, panel.y + 68.0f,
                             245.0f, 28.0f }, "PARTICLES",
                &options->showParticles);
    GuiCheckBox((Rectangle){ panel.x + 18.0f, panel.y + 102.0f,
                             245.0f, 28.0f }, "DEBUG GRID",
                &options->showDebug);
    GuiToggle((Rectangle){ panel.x + 18.0f, panel.y + 142.0f,
                           126.0f, 30.0f }, "SOUND",
               &options->soundEnabled);
    GuiSliderBar((Rectangle){ panel.x + 154.0f, panel.y + 146.0f,
                              136.0f, 22.0f }, NULL, NULL,
                 &options->volume, 0.0f, 1.0f);
    GuiToggleGroup((Rectangle){ panel.x + 18.0f, panel.y + 186.0f,
                                270.0f, 36.0f },
                   "SINGLE;SPREAD;RAPID", &options->weapon);
    GuiLabel((Rectangle){ panel.x + 18.0f, panel.y + 228.0f,
                          260.0f, 22.0f }, "PLAYER CARD COLOR");
    GuiColorPicker((Rectangle){ panel.x + 18.0f, panel.y + 252.0f,
                                150.0f, 120.0f },
                   NULL, &options->playerTint);
}

static void drawRunOverlay(Game *game, AppOptions *options)
{
    float centerX = GetScreenWidth()*0.5f;
    float centerY = GetScreenHeight()*0.5f;
    Rectangle panel = { centerX - 250.0f, centerY - 180.0f, 500.0f, 360.0f };
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(),
                  (Color){ 5, 10, 18, 175 });

    if (game->phase == GAME_PAUSED)
    {
        GuiGroupBox(panel, "PAUSED");
        if (GuiButton((Rectangle){ centerX - 115.0f, centerY - 110.0f,
                                   230.0f, 42.0f }, "RESUME"))
            game->phase = GAME_RUNNING;
        if (GuiButton((Rectangle){ centerX - 115.0f, centerY - 54.0f,
                                   230.0f, 42.0f }, "LIVE SETTINGS"))
            options->settingsOpen = !options->settingsOpen;
        if (GuiButton((Rectangle){ centerX - 115.0f, centerY + 2.0f,
                                   230.0f, 42.0f }, "RETURN TO TITLE"))
        {
            game->phase = GAME_TITLE;
            options->settingsOpen = false;
        }
        GuiLabel((Rectangle){ centerX - 190.0f, centerY + 72.0f,
                              380.0f, 32.0f }, "Press P or Escape to resume.");
        if (options->settingsOpen) drawSettingsPanel(options);
    }
    else if (game->phase == GAME_UPGRADE)
    {
        GuiGroupBox(panel, "LEVEL UP  -  CHOOSE ONE");
        const char *labels[] = {
            "POWER  |  +1 projectile damage",
            "TEMPO  |  fire faster",
            "ARMOR  |  restore +1 max heart"
        };
        for (int i = 0; i < 3; i++)
        {
            Rectangle button = { centerX - 205.0f, centerY - 112.0f + i*70.0f,
                                 410.0f, 50.0f };
            if (GuiButton(button, labels[i])) GameChooseUpgrade(game, i);
        }
        GuiLabel((Rectangle){ centerX - 205.0f, centerY + 116.0f,
                              410.0f, 26.0f },
                 "Upgrades are permanent for this run.");
    }
    else if (game->phase == GAME_OVER)
    {
        char result[96];
        snprintf(result, sizeof(result), "SCORE %d  |  WAVE %d  |  KILLS %d",
                 GameCurrentScore(game), game->wave, game->kills);
        GuiGroupBox(panel, "RUN OVER");
        GuiLabel((Rectangle){ centerX - 210.0f, centerY - 113.0f,
                              420.0f, 30.0f }, result);
        if (GuiButton((Rectangle){ centerX - 210.0f, centerY - 50.0f,
                                   195.0f, 48.0f }, "NEW RUN SETUP"))
        {
            game->phase = GAME_TITLE;
            options->menuTab = 0;
        }
        if (GuiButton((Rectangle){ centerX + 15.0f, centerY - 50.0f,
                                   195.0f, 48.0f }, "HALL OF FAME"))
        {
            game->phase = GAME_TITLE;
            options->menuTab = 1;
        }
        GuiLabel((Rectangle){ centerX - 210.0f, centerY + 34.0f,
                              420.0f, 28.0f }, "Your score has been saved.");
    }
}

int main(void)
{
    const int initialWidth = 1360;
    const int initialHeight = 840;
    Resources resources = { 0 };
    Profile profile = { 0 };
    AppOptions options = { 0 };
    Game game = { 0 };
    bool runSaved = false;
    bool shouldExit = false;

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(initialWidth, initialHeight, "CARDSTORM | Tabletop Survivors");
    SetWindowMinSize(1024, 720);
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);
    SetRandomSeed((unsigned int)time(NULL));
    SetGesturesEnabled(GESTURE_TAP | GESTURE_DOUBLETAP | GESTURE_DRAG |
                       GESTURE_SWIPE_RIGHT);
    setGuiStyle();
    if (!ChangeDirectory(GetApplicationDirectory()))
        TraceLog(LOG_WARNING, "Could not switch to the executable directory");
    loadProfile(&profile);
    if (!loadResources(&resources))
    {
        CloseWindow();
        return 1;
    }

    options.difficulty = 1;
    options.showMinimap = true;
    options.showParticles = true;
    options.soundEnabled = resources.audioReady;
    options.volume = 0.35f;
    options.weapon = WEAPON_SINGLE;
    options.zoom = 1.0f;
    options.spawnCell = (Vector2){ 1.0f, 1.0f };
    options.spawnPoint = (Vector2){ WORLD_WIDTH*0.375f, WORLD_HEIGHT*0.5f };
    options.customFelt = (Color){ 33, 99, 69, 255 };
    options.playerTint = WHITE;
    options.historyActive = 0;

    while (!WindowShouldClose() && !shouldExit)
    {
        float delta = clampf(GetFrameTime(), 0.0f, 0.05f);
        if (IsKeyPressed(KEY_F11)) ToggleFullscreen();
        if (IsKeyPressed(KEY_F3)) options.showDebug = !options.showDebug;
        bool takeScreenshot = IsKeyPressed(KEY_F12);
        if (options.noticeTimer > 0.0f)
            options.noticeTimer = fmaxf(0.0f, options.noticeTimer - delta);

        processDroppedFiles(&resources);

        bool startRun = false;
        if (game.phase == GAME_TITLE)
        {
            if (IsKeyPressed(KEY_ESCAPE)) options.dialog = DIALOG_EXIT;
        }
        else if (game.phase == GAME_RUNNING)
        {
            if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P))
                game.phase = GAME_PAUSED;
            GameInput input = readGameInput(&game);
            int previousHealth = game.player.health;
            int previousLevel = game.player.level;
            float previousFireTimer = game.fireTimer;
            game.weapon = (WeaponMode)options.weapon;
            GameUpdate(&game, &input, delta);
            updateCamera(&game, &options, delta);
            if (game.fireTimer > previousFireTimer)
                playSound(&resources, resources.shotSound, &options);
            if (game.player.health < previousHealth)
                playSound(&resources, resources.hurtSound, &options);
            if (game.player.level > previousLevel)
                playSound(&resources, resources.levelSound, &options);
            if (game.phase == GAME_OVER && !runSaved)
            {
                recordRun(&profile, &game);
                playSound(&resources, resources.gameOverSound, &options);
                runSaved = true;
            }
        }
        else if (game.phase == GAME_PAUSED)
        {
            if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P))
                game.phase = GAME_RUNNING;
        }
        else if (game.phase == GAME_OVER && IsKeyPressed(KEY_ESCAPE))
        {
            game.phase = GAME_TITLE;
            options.menuTab = 0;
        }

        BeginDrawing();
        if (game.phase == GAME_TITLE)
        {
            drawMenuBackdrop(&resources, &options);
            DrawTexturePro(resources.back,
                (Rectangle){ 0.0f, 0.0f, (float)resources.back.width,
                             (float)resources.back.height },
                (Rectangle){ GetScreenWidth()*0.5f + 300.0f, 35.0f, 112.0f, 160.0f },
                (Vector2){ 56.0f, 80.0f }, sinf((float)GetTime())*5.0f,
                (Color){ 220, 232, 234, 180 });
            drawTitle(&profile, &options, &startRun);
            if (options.messageChoice == 2)
            {
                shouldExit = true;
                options.messageChoice = 0;
            }
            GuiStatusBar((Rectangle){ 16.0f, GetScreenHeight() - 30.0f,
                                      GetScreenWidth() - 32.0f, 24.0f },
                         "WASD / GAMEPAD MOVE  |  SPACE DASH  |  F11 FULLSCREEN  |  DROP PNG/JPEG TO CUSTOMIZE");
        }
        else
        {
            drawArena(&game, &resources, &options);
            drawGameHud(&game, &resources, &options, &profile);
            if (game.phase == GAME_PAUSED || game.phase == GAME_UPGRADE ||
                game.phase == GAME_OVER)
                drawRunOverlay(&game, &options);
            if (options.noticeTimer > 0.0f)
                GuiLabel((Rectangle){ GetScreenWidth()*0.5f - 120.0f,
                                      30.0f, 240.0f, 28.0f },
                         "SCREENSHOT SAVED");
        }
        if (takeScreenshot) TakeScreenshot(SCREENSHOT_FILE);
        EndDrawing();
        if (takeScreenshot) options.noticeTimer = 1.7f;

        if (startRun)
        {
            GameStart(&game, options.difficulty, (WeaponMode)options.weapon,
                      options.spawnPoint);
            game.camera.offset = (Vector2){ GetScreenWidth()*0.5f,
                                            GetScreenHeight()*0.5f };
            game.camera.zoom = options.zoom;
            runSaved = false;
        }
    }

    saveProfile(&profile);
    unloadResources(&resources);
    CloseWindow();
    return 0;
}
