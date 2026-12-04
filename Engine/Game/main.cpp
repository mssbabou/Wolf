#include <SDL3/SDL.h>

#include "GameWindow.h"
#include "Input.h"
#include "Level.h"
#include "Renderer.h"

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    GameWindow gameWindow;
    if (!gameWindow.create("Ulvesteen"))
        return 1;

    Level level = makeTestLevel();
    Input input;
    Renderer renderer;
    renderer.apply(level.view);

    int framesCounted = 0;
    float fpsTimer = 0.0f;
    char fpsText[32] = "";

    bool running = true;
    Uint64 last = SDL_GetTicksNS();
    while (running) {
        Uint64 now = SDL_GetTicksNS();
        float dt = (now - last) / 1e9f;
        last = now;

        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT)
                running = false;
            gameWindow.handleEvent(event);
        }
        input.update();

        level.update(input, dt);

        renderer.render(level.player, level.grid, level.billboards, level.textures, level.sprites);
        gameWindow.drawWorld(renderer.pixels());

        framesCounted++;
        fpsTimer += dt;
        if (fpsTimer >= 0.5f) {
            SDL_snprintf(fpsText, sizeof(fpsText), "%.1f FPS", framesCounted / fpsTimer);
            framesCounted = 0;
            fpsTimer = 0.0f;
        }
        SDL_SetRenderDrawColor(gameWindow.renderer, 255, 255, 255, 255);
        SDL_RenderDebugText(gameWindow.renderer, 8.0f, 8.0f, fpsText);

        gameWindow.present();
    }

    gameWindow.destroy();
    SDL_Quit();
    return 0;
}
