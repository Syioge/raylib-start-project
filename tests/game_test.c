#include "game.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>

static void test_start_and_move(void)
{
    Game game = { 0 };
    GameStart(&game, 1, WEAPON_SINGLE, (Vector2){ 1300.0f, 900.0f });
    assert(game.phase == GAME_RUNNING);
    assert(game.player.health == game.player.maxHealth);
    assert(game.player.position.x == 1300.0f);

    GameInput input = { 0 };
    input.move.x = 1.0f;
    GameUpdate(&game, &input, 0.05f);
    assert(fabsf(game.player.position.x - 1312.75f) < 0.01f);
    assert(game.player.position.y == 900.0f);
}

static void test_dash_and_world_bounds(void)
{
    Game game = { 0 };
    GameStart(&game, 0, WEAPON_RAPID, (Vector2){ 45.0f, 45.0f });

    GameInput input = { 0 };
    input.move = (Vector2){ -1.0f, 0.0f };
    input.dashPressed = true;
    GameUpdate(&game, &input, 0.05f);
    assert(game.player.position.x == 40.0f);
    assert(game.player.dashCooldown > 1.0f);
    assert(game.player.hurtTimer > 0.0f);
}

static void test_upgrade_and_score(void)
{
    Game game = { 0 };
    GameStart(&game, 2, WEAPON_SPREAD, (Vector2){ 900.0f, 700.0f });
    game.kills = 3;
    game.score = 150;
    game.elapsed = 12.0f;
    assert(GameCurrentScore(&game) == 370);
    game.score = 500;
    assert(GameCurrentScore(&game) == 720);

    int oldDamage = game.player.damage;
    game.phase = GAME_UPGRADE;
    GameChooseUpgrade(&game, 0);
    assert(game.player.damage == oldDamage + 1);
    assert(game.phase == GAME_RUNNING);
}

int main(void)
{
    test_start_and_move();
    test_dash_and_world_bounds();
    test_upgrade_and_score();
    puts("Cardstorm game logic tests passed.");
    return 0;
}
