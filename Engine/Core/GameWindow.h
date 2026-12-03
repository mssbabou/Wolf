#pragma once
#include <cstdint>

#include <SDL3/SDL.h>

struct GameWindow {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;

    bool create(const char* title);
    void destroy();

    void handleEvent(const SDL_Event& event);
    void drawWorld(const uint32_t* pixels);
    void present();

private:
    void fitToPixels();

    SDL_Texture* pixelBufferTex = nullptr;
    SDL_Texture* crosshairTexture = nullptr;
    float crosshairW = 1.0f, crosshairH = 1.0f;
};
