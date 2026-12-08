#ifndef CARDSTORM_GAME_H
#define CARDSTORM_GAME_H

#include "raylib.h"

#define WORLD_WIDTH 2600.0f
#define WORLD_HEIGHT 1800.0f
#define MAX_ENEMIES 96
#define MAX_SHOTS 180
#define MAX_PICKUPS 160
#define MAX_PARTICLES 240

typedef enum {
    GAME_TITLE,
    GAME_RUNNING,
    GAME_PAUSED,
    GAME_UPGRADE,
    GAME_OVER
} GamePhase;

typedef enum {
    WEAPON_SINGLE,
    WEAPON_SPREAD,
    WEAPON_RAPID
} WeaponMode;

typedef struct {
    Vector2 position;
    Vector2 velocity;
    float radius;
    float dashCooldown;
    float dashTimer;
    float hurtTimer;
    float fireRate;
    int health;
    int maxHealth;
    int xp;
    int nextLevelXp;
    int level;
    int damage;
} Player;

typedef struct {
    Vector2 position;
    Vector2 velocity;
    float radius;
    float contactCooldown;
    int health;
    int maxHealth;
    int cardId;
    bool boss;
    bool active;
} Enemy;

typedef struct {
    Vector2 position;
    Vector2 velocity;
    float radius;
    float life;
    int damage;
    bool active;
} Shot;

typedef struct {
    Vector2 position;
    float radius;
    int value;
    bool active;
} ExperienceOrb;

typedef struct {
    Vector2 position;
    Vector2 velocity;
    float life;
    float maxLife;
    float radius;
    Color color;
    bool active;
} GameParticle;

typedef struct {
    Vector2 move;
    Vector2 aimWorld;
    bool hasAim;
    bool dashPressed;
} GameInput;

typedef struct {
    Player player;
    Enemy enemies[MAX_ENEMIES];
    Shot shots[MAX_SHOTS];
    ExperienceOrb orbs[MAX_PICKUPS];
    GameParticle particles[MAX_PARTICLES];
    Camera2D camera;
    GamePhase phase;
    WeaponMode weapon;
    float elapsed;
    float spawnTimer;
    float fireTimer;
    float damageFlash;
    int difficulty;
    int wave;
    int kills;
    int score;
    int bossWaveSpawned;
} Game;

void GameStart(Game *game, int difficulty, WeaponMode weapon, Vector2 spawnPoint);
void GameUpdate(Game *game, const GameInput *input, float delta);
void GameChooseUpgrade(Game *game, int choice);
int GameCurrentScore(const Game *game);

#endif
