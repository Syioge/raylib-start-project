#include "game.h"

#include <math.h>
#include <string.h>

#define PLAYER_SPEED 255.0f
#define DASH_SPEED 760.0f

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

static float lengthSquared(Vector2 value)
{
    return value.x*value.x + value.y*value.y;
}

static Vector2 normalized(Vector2 value)
{
    float length = sqrtf(lengthSquared(value));
    if (length < 0.001f) return (Vector2){ 0.0f, 0.0f };
    return scale(value, 1.0f/length);
}

static float clamp(float value, float minimum, float maximum)
{
    if (value < minimum) return minimum;
    if (value > maximum) return maximum;
    return value;
}

static void addParticle(Game *game, Vector2 position, Color color, int amount)
{
    for (int n = 0; n < amount; n++)
    {
        for (int i = 0; i < MAX_PARTICLES; i++)
        {
            GameParticle *particle = &game->particles[i];
            if (particle->active) continue;

            float angle = (float)GetRandomValue(0, 359)*DEG2RAD;
            float speed = (float)GetRandomValue(55, 210);
            particle->position = position;
            particle->velocity = (Vector2){ cosf(angle)*speed, sinf(angle)*speed };
            particle->life = (float)GetRandomValue(35, 85)/100.0f;
            particle->maxLife = particle->life;
            particle->radius = (float)GetRandomValue(2, 5);
            particle->color = color;
            particle->active = true;
            break;
        }
    }
}

static void addOrb(Game *game, Vector2 position, int value)
{
    for (int i = 0; i < MAX_PICKUPS; i++)
    {
        ExperienceOrb *orb = &game->orbs[i];
        if (orb->active) continue;
        orb->position = position;
        orb->radius = 8.0f + (float)value;
        orb->value = value;
        orb->active = true;
        return;
    }
}

static bool spawnEnemy(Game *game, bool boss)
{
    for (int i = 0; i < MAX_ENEMIES; i++)
    {
        Enemy *enemy = &game->enemies[i];
        if (enemy->active) continue;

        int edge = GetRandomValue(0, 3);
        float margin = 72.0f;
        switch (edge)
        {
            case 0:
                enemy->position = (Vector2){ GetRandomValue(0, (int)WORLD_WIDTH), -margin };
                break;
            case 1:
                enemy->position = (Vector2){ WORLD_WIDTH + margin,
                                               GetRandomValue(0, (int)WORLD_HEIGHT) };
                break;
            case 2:
                enemy->position = (Vector2){ GetRandomValue(0, (int)WORLD_WIDTH),
                                               WORLD_HEIGHT + margin };
                break;
            default:
                enemy->position = (Vector2){ -margin,
                                               GetRandomValue(0, (int)WORLD_HEIGHT) };
                break;
        }
        enemy->velocity = (Vector2){ 0.0f, 0.0f };
        enemy->radius = boss ? 39.0f : (float)GetRandomValue(19, 27);
        enemy->maxHealth = boss ? 9 + game->wave*2
                                : 1 + game->wave/4 + game->difficulty;
        enemy->health = enemy->maxHealth;
        enemy->cardId = GetRandomValue(0, 51);
        enemy->contactCooldown = 0.0f;
        enemy->boss = boss;
        enemy->active = true;
        return true;
    }
    return false;
}

static void addShot(Game *game, Vector2 direction, float rotationOffset)
{
    for (int i = 0; i < MAX_SHOTS; i++)
    {
        Shot *shot = &game->shots[i];
        if (shot->active) continue;

        float c = cosf(rotationOffset);
        float s = sinf(rotationOffset);
        Vector2 rotated = {
            direction.x*c - direction.y*s,
            direction.x*s + direction.y*c
        };
        shot->position = add(game->player.position,
                             scale(rotated, game->player.radius + 9.0f));
        shot->velocity = scale(rotated, 650.0f);
        shot->radius = 7.0f;
        shot->life = 1.4f;
        shot->damage = game->player.damage;
        shot->active = true;
        return;
    }
}

static void shootAtTarget(Game *game, Vector2 target)
{
    Vector2 direction = normalized(subtract(target, game->player.position));
    if (lengthSquared(direction) < 0.5f) return;

    if (game->weapon == WEAPON_SPREAD)
    {
        addShot(game, direction, -0.24f);
        addShot(game, direction, 0.0f);
        addShot(game, direction, 0.24f);
    }
    else
    {
        addShot(game, direction, 0.0f);
    }
}

static void destroyEnemy(Game *game, Enemy *enemy)
{
    enemy->active = false;
    game->kills++;
    game->score += enemy->boss ? 500 : 50;
    addOrb(game, enemy->position, enemy->boss ? 5 : 1);
    addParticle(game, enemy->position,
                enemy->boss ? (Color){ 255, 190, 96, 255 }
                            : (Color){ 110, 221, 193, 255 },
                enemy->boss ? 28 : 10);
}

void GameStart(Game *game, int difficulty, WeaponMode weapon, Vector2 spawnPoint)
{
    memset(game, 0, sizeof(*game));
    game->phase = GAME_RUNNING;
    game->difficulty = (int)clamp((float)difficulty, 0.0f, 2.0f);
    game->weapon = weapon;
    game->wave = 1;
    game->player.position = spawnPoint;
    game->player.radius = 22.0f;
    game->player.health = 5;
    game->player.maxHealth = 5;
    game->player.nextLevelXp = 5;
    game->player.level = 1;
    game->player.damage = 1;
    game->player.fireRate = 0.40f;
    game->camera.target = spawnPoint;
    game->camera.zoom = 1.0f;
    game->spawnTimer = 0.4f;
}

void GameUpdate(Game *game, const GameInput *input, float delta)
{
    if (game->phase != GAME_RUNNING) return;
    if (delta < 0.0f) delta = 0.0f;
    if (delta > 0.05f) delta = 0.05f;

    game->elapsed += delta;
    game->wave = 1 + (int)(game->elapsed/25.0f);
    game->player.dashCooldown -= delta;
    game->player.dashTimer -= delta;
    game->player.hurtTimer -= delta;
    game->fireTimer -= delta;
    game->spawnTimer -= delta;
    game->damageFlash -= delta;

    Vector2 movement = input->move;
    if (lengthSquared(movement) > 1.0f) movement = normalized(movement);
    if (input->dashPressed && game->player.dashCooldown <= 0.0f &&
        lengthSquared(movement) > 0.1f)
    {
        game->player.dashTimer = 0.15f;
        game->player.dashCooldown = 1.1f;
        game->player.hurtTimer = 0.2f;
        addParticle(game, game->player.position, (Color){ 151, 221, 255, 255 }, 16);
    }

    float playerSpeed = game->player.dashTimer > 0.0f ? DASH_SPEED : PLAYER_SPEED;
    game->player.velocity = scale(movement, playerSpeed);
    game->player.position = add(game->player.position,
                                scale(game->player.velocity, delta));
    game->player.position.x = clamp(game->player.position.x, 40.0f,
                                    WORLD_WIDTH - 40.0f);
    game->player.position.y = clamp(game->player.position.y, 40.0f,
                                    WORLD_HEIGHT - 40.0f);

    if (game->spawnTimer <= 0.0f)
    {
        float interval = 1.15f - (float)game->wave*0.035f -
                         (float)game->difficulty*0.16f;
        interval = clamp(interval, 0.22f, 1.15f);
        game->spawnTimer = interval;
        spawnEnemy(game, false);
    }
    if (game->wave >= 5 && game->wave%5 == 0 &&
        game->bossWaveSpawned != game->wave && spawnEnemy(game, true))
    {
        game->bossWaveSpawned = game->wave;
    }

    Vector2 nearestTarget = { 0.0f, 0.0f };
    float nearestDistance = WORLD_WIDTH*WORLD_WIDTH + WORLD_HEIGHT*WORLD_HEIGHT;
    int activeEnemies = 0;
    for (int i = 0; i < MAX_ENEMIES; i++)
    {
        Enemy *enemy = &game->enemies[i];
        if (!enemy->active) continue;
        activeEnemies++;
        enemy->contactCooldown -= delta;
        Vector2 toPlayer = subtract(game->player.position, enemy->position);
        float distanceSquared = lengthSquared(toPlayer);
        if (distanceSquared < nearestDistance)
        {
            nearestDistance = distanceSquared;
            nearestTarget = enemy->position;
        }

        float speed = enemy->boss ? 47.0f : 65.0f + (float)game->wave*2.0f;
        speed += (float)game->difficulty*18.0f;
        enemy->velocity = scale(normalized(toPlayer), speed);
        enemy->position = add(enemy->position, scale(enemy->velocity, delta));

        if (CheckCollisionCircles(game->player.position, game->player.radius,
                                  enemy->position, enemy->radius) &&
            enemy->contactCooldown <= 0.0f && game->player.hurtTimer <= 0.0f)
        {
            game->player.health--;
            game->player.hurtTimer = 0.85f;
            game->damageFlash = 0.22f;
            enemy->contactCooldown = 0.85f;
            game->player.position = add(game->player.position,
                                        scale(normalized(toPlayer), 36.0f));
            addParticle(game, game->player.position,
                        (Color){ 255, 100, 105, 255 }, 18);
        }
    }

    if (activeEnemies > 0 && game->fireTimer <= 0.0f)
    {
        Vector2 target = input->hasAim ? input->aimWorld : nearestTarget;
        shootAtTarget(game, target);
        float rate = game->player.fireRate;
        if (game->weapon == WEAPON_RAPID) rate *= 0.55f;
        game->fireTimer = rate;
    }

    for (int i = 0; i < MAX_SHOTS; i++)
    {
        Shot *shot = &game->shots[i];
        if (!shot->active) continue;
        shot->position = add(shot->position, scale(shot->velocity, delta));
        shot->life -= delta;
        if (shot->life <= 0.0f || shot->position.x < 0.0f ||
            shot->position.x > WORLD_WIDTH || shot->position.y < 0.0f ||
            shot->position.y > WORLD_HEIGHT)
        {
            shot->active = false;
            continue;
        }

        for (int j = 0; j < MAX_ENEMIES; j++)
        {
            Enemy *enemy = &game->enemies[j];
            if (!enemy->active ||
                !CheckCollisionCircles(shot->position, shot->radius,
                                       enemy->position, enemy->radius))
                continue;
            enemy->health -= shot->damage;
            shot->active = false;
            addParticle(game, shot->position, (Color){ 255, 229, 152, 255 }, 4);
            if (enemy->health <= 0) destroyEnemy(game, enemy);
            break;
        }
    }

    for (int i = 0; i < MAX_PICKUPS; i++)
    {
        ExperienceOrb *orb = &game->orbs[i];
        if (!orb->active) continue;
        Vector2 toPlayer = subtract(game->player.position, orb->position);
        float distanceSquared = lengthSquared(toPlayer);
        if (distanceSquared < 145.0f*145.0f)
        {
            float pullSpeed = clamp(520.0f/(sqrtf(distanceSquared) + 1.0f),
                                    60.0f, 540.0f);
            orb->position = add(orb->position,
                                scale(normalized(toPlayer), pullSpeed*delta));
        }
        if (CheckCollisionCircles(game->player.position, game->player.radius,
                                  orb->position, orb->radius))
        {
            game->player.xp += orb->value;
            orb->active = false;
            addParticle(game, game->player.position,
                        (Color){ 127, 207, 255, 255 }, 8);
            if (game->player.xp >= game->player.nextLevelXp)
            {
                game->player.xp -= game->player.nextLevelXp;
                game->player.level++;
                game->player.nextLevelXp += 3;
                game->phase = GAME_UPGRADE;
                return;
            }
        }
    }

    for (int i = 0; i < MAX_PARTICLES; i++)
    {
        GameParticle *particle = &game->particles[i];
        if (!particle->active) continue;
        particle->position = add(particle->position,
                                 scale(particle->velocity, delta));
        particle->velocity = scale(particle->velocity, 0.96f);
        particle->life -= delta;
        if (particle->life <= 0.0f) particle->active = false;
    }

    if (game->player.health <= 0) game->phase = GAME_OVER;
}

void GameChooseUpgrade(Game *game, int choice)
{
    if (choice == 0)
    {
        game->player.damage++;
    }
    else if (choice == 1)
    {
        game->player.fireRate = clamp(game->player.fireRate - 0.06f,
                                      0.12f, 0.40f);
    }
    else if (choice == 2)
    {
        game->player.maxHealth++;
        game->player.health = game->player.maxHealth;
    }

    game->phase = game->player.xp >= game->player.nextLevelXp
        ? GAME_UPGRADE : GAME_RUNNING;
}

int GameCurrentScore(const Game *game)
{
    return (int)(game->elapsed*10.0f) + game->score +
           game->player.level*100;
}
