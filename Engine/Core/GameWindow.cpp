#include "GameWindow.h"

#include <cmath>

#include <SDL3_image/SDL_image.h>

#include "Assets.h"
#include "Renderer.h"

bool GameWindow::create(const char* title) {
    window = SDL_CreateWindow(title, screenWidth, screenHeight, SDL_WINDOW_HIGH_PIXEL_DENSITY);
    renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;
    if (!window || !renderer) {
        SDL_Log("Window/renderer failed: %s", SDL_GetError());
        return false;
    }

    fitToPixels();
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);

    pixelBufferTex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, screenWidth, screenHeight);
    SDL_SetTextureScaleMode(pixelBufferTex, SDL_SCALEMODE_NEAREST);

    const Asset* crosshairAsset = findAsset("crosshair.png");
    crosshairTexture = crosshairAsset
        ? IMG_LoadTexture_IO(renderer, SDL_IOFromConstMem(crosshairAsset->data, crosshairAsset->size), true)
        : nullptr;
    SDL_GetTextureSize(crosshairTexture, &crosshairW, &crosshairH);

    SDL_SetRenderVSync(renderer, 1);
    return true;
}

void GameWindow::destroy() {
    SDL_DestroyTexture(crosshairTexture);
    SDL_DestroyTexture(pixelBufferTex);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
}

void GameWindow::handleEvent(const SDL_Event& event) {
    if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || event.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED)
        fitToPixels();
}

void GameWindow::fitToPixels() {
    float density = SDL_GetWindowPixelDensity(window);
    if (density <= 0.0f) density = 1.0f;
    int w = (int)std::lround(screenWidth / density);
    int h = (int)std::lround(screenHeight / density);
    int cw, ch;
    SDL_GetWindowSize(window, &cw, &ch);
    if (cw != w || ch != h) {
        SDL_SetWindowSize(window, w, h);
        SDL_SyncWindow(window);
    }
}

void GameWindow::drawWorld(const uint32_t* pixels) {
    SDL_SetRenderDrawColor(renderer, 30, 30, 36, 255);
    SDL_RenderClear(renderer);

    SDL_UpdateTexture(pixelBufferTex, nullptr, pixels, screenWidth * sizeof(uint32_t));
    SDL_RenderTexture(renderer, pixelBufferTex, nullptr, nullptr);

    SDL_FRect crosshairRect;
    crosshairRect.w = crosshairW;
    crosshairRect.h = crosshairH;
    crosshairRect.x = screenWidth / 2 - crosshairW / 2;
    crosshairRect.y = screenHeight / 2 - crosshairH / 2;
    SDL_RenderTexture(renderer, crosshairTexture, nullptr, &crosshairRect);
}

void GameWindow::present() {
    SDL_RenderPresent(renderer);
}
