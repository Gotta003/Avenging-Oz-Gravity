#include "raylib.h"
#include <algorithm>

const int CARD_W=100;
const int CARD_H=140;

int main() {
    //1. create the window (800x600, any title) and set the target FPS to 60
    InitWindow(800, 600, "Avenging Oz Gravity");
    SetTargetFPS(60);
    const int SCREEN_W=GetScreenWidth();
    const int SCREEN_H=GetScreenHeight();
    Vector2 cardPos;
    // state lives here, before the loop (later: card position, etc.)
    while (!WindowShouldClose()) {
        // --- input + update: change the state, do not draw anything ---
        Vector2 mouse=GetMousePosition();
        cardPos.x=std::clamp(mouse.x-CARD_W/2.0f, 0.0f, float(SCREEN_W-CARD_W));
        cardPos.y=std::clamp(mouse.y-CARD_H/2.0f, 0.0f, float(SCREEN_H-CARD_H));
        // ---draw---
        // begin drawing
        BeginDrawing();
        //clear background to a dark color
        ClearBackground(DARKGRAY);

        DrawRectangle(int(cardPos.x), int(cardPos.y), CARD_W, CARD_H, RAYWHITE);
        DrawText(TextFormat("%.0f, %.0f", mouse.x, mouse.y), 10, 10, 20, WHITE);
        //end drawing
        EndDrawing();
    }
    //2. close the window
    CloseWindow();
    return 0;
}