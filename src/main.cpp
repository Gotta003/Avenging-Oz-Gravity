#include "raylib.h"

int main() {
    //1. create the window (800x600, any title) and set the target FPS to 60
    InitWindow(800, 600, "Avenging Oz Gravity");
    SetTargetFPS(60);

    // state lives here, before the loop (later: card position, etc.)
    while (!WindowShouldClose()) {
        // --- input + update: change the state, do not draw anything ---

        // ---draw---
        // begin drawing
        BeginDrawing();
        //clear background to a dark color
        ClearBackground(DARKGRAY);
        //end drawing
        EndDrawing();
    }
    //2. close the window
    CloseWindow();
    return 0;
}