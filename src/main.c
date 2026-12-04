#include "raylib.h"

int main(void)
{
    const int screenWidth = 960;
    const int screenHeight = 540;

    InitWindow(screenWidth, screenHeight, "raylib starter");
    SetTargetFPS(60);

    while (!WindowShouldClose())
    {
        Vector2 mousePosition = GetMousePosition();

        BeginDrawing();
        ClearBackground((Color){ 24, 30, 42, 255 });

        DrawText("Hello, raylib!", 32, 32, 36, RAYWHITE);
        DrawText("Move the mouse to move the circle. Press ESC to quit.",
                 34, 88, 20, LIGHTGRAY);
        DrawCircleV(mousePosition, 20, SKYBLUE);
        DrawFPS(24, screenHeight - 32);

        EndDrawing();
    }

    CloseWindow();
    return 0;
}
