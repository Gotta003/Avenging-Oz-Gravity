#include "raylib.h"
#include <algorithm>
#include <cmath>

const int CARD_W=100;
const int CARD_H=140;

Vector2 clamp_to_window(Vector2 input, int width, int height, int screen_w, int screen_h) {
    Vector2 result{0.0f, 0.0f};
    result.x=std::clamp(input.x, 0.0f, float(screen_w-width));
    result.y=std::clamp(input.y, 0.0f, float(screen_h-height));
    return result;
}

int main() {
    //1. create the window (800x600, any title) and set the target FPS to 60
    InitWindow(800, 600, "Avenging Oz Gravity");
    const int SCREEN_W=GetScreenWidth();
    const int SCREEN_H=GetScreenHeight();
    SetTargetFPS(60);
    Vector2 cardPos={200.0f, 300.0f};
    Vector2 box{100.0f, 100.0f};
    const float SPEED=300.0f; //pixels/second
    // state lives here, before the loop (later: card position, etc.)
    while (!WindowShouldClose()) {
        // --- input + update: change the state, do not draw anything ---
        float dt=GetFrameTime();
        Vector2 dir{0.0f, 0.0f};
        if (IsKeyDown(KEY_A)) {dir.x-=1.0f;}
        if (IsKeyDown(KEY_D)) {dir.x+=1.0f;}
        if (IsKeyDown(KEY_W)) {dir.y-=1.0f;}
        if (IsKeyDown(KEY_S)) {dir.y+=1.0f;}
        float len=sqrtf(dir.x*dir.x+dir.y*dir.y);
        if (len>0) {//Normalize
            dir.x/=len;
            dir.y/=len;
        }
        box.x+=dir.x*SPEED*dt;
        box.y+=dir.y*SPEED*dt;
        box=clamp_to_window(box, CARD_W, CARD_H, SCREEN_W, SCREEN_H);
        Vector2 mouse=GetMousePosition();
        Vector2 cardTopLeft{mouse.x - CARD_W / 2.0f, mouse.y - CARD_H / 2.0f};
        cardPos=clamp_to_window(cardTopLeft, CARD_W, CARD_H, SCREEN_W, SCREEN_H);
        // ---draw---
        // begin drawing
        BeginDrawing();
        //clear background to a dark color
        ClearBackground(DARKGRAY);
        DrawRectangle(int(box.x), int(box.y), CARD_W, CARD_H, BLUE);
        DrawText(TextFormat("%.0f, %.0f", mouse.x, mouse.y), 10, 10, 20, WHITE);
        DrawRectangle(int(cardPos.x), int(cardPos.y), CARD_W, CARD_H, RAYWHITE);
        DrawText(TextFormat("box %.0f %.0f", box.x, box.y), 10, 40, 20, BLUE);
        //end drawing
        EndDrawing();
    }
    //2. close the window
    CloseWindow();
    return 0;
}