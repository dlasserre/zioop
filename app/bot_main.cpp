#include <raylib.h>

import std;

int main()
{

    std::mt19937 gen(std::random_device{}());                          // livre numéro 42
    std::uniform_int_distribution<int> de(1, 6);   // convertit en dé
    for (int i = 0; i < 5; ++i) {
        std::print("{} ", de(gen));
    }

    // constexpr int width = 800;
    // constexpr int height = 450;
    // constexpr int fps = 60;

    // InitWindow(width, height, "Mon premier shader");
    // SetTargetFPS(fps);

    // const Shader shader = LoadShader(nullptr, "./assets/shaders/test.fs");
    // const int emplacementTemps = GetShaderLocation(shader, "time");
    // const int resolutionLocation = GetShaderLocation(shader, "resolution");

    // const Vector2 resolution{
    //     .x = static_cast<float>(GetRenderWidth()),
    //     .y = static_cast<float>(GetRenderHeight())
    // };
    // SetShaderValue(shader, resolutionLocation, &resolution, SHADER_ATTRIB_VEC2);

    // while (!WindowShouldClose()) {
    //     const auto seconds = static_cast<float>(GetTime());
    //     SetShaderValue(shader, emplacementTemps, &seconds, SHADER_UNIFORM_FLOAT);
    //     BeginDrawing();
    //     ClearBackground(BLACK);

    //     BeginShaderMode(shader);
    //     DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), WHITE);
    //     EndShaderMode();

    //     EndDrawing();
    // }

    // UnloadShader(shader);
    // CloseWindow();
}