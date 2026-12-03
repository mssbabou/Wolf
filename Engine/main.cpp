#include <cmath>
#include <vector>

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include "Assets.h"
#include "Billboard.h"
#include "Grid.h"
#include "Input.h"
#include "Player.h"
#include "Renderer.h"
#include "Texture.h"

constexpr int worldWidth = 16;
constexpr int worldHeight = 16;

static Grid makeTestGrid() {
    Grid grid(worldWidth, worldHeight);
    for (int x = 0; x < grid.width; x++) {
        grid.at(x, 0) = Tile::wall(0);
        grid.at(x, grid.height - 1) = Tile::wall(0);
    }
    for (int y = 0; y < grid.height; y++) {
        grid.at(0, y) = Tile::wall(0);
        grid.at(grid.width - 1, y) = Tile::wall(0);
    }
    grid.at(7, 7) = Tile::wall(0);
    grid.at(8, 7) = Tile::wall(1);

    for (int x = 6; x <= 9; x++)
        for (int y = 9; y <= 12; y++)
            grid.at(x, y) = Tile::open(1);

    return grid;
}

struct Enemy {
    uint32_t billboardIndex = 0;
    uint8_t health = 5;
    float walkSpeed = 0.7f;
    float targetStopRadius = 1.0f;
    float viewDistance = 8.0f;
    bool foundTarget = false;
};

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow("Ulvesteen", screenWidth, screenHeight, SDL_WINDOW_HIGH_PIXEL_DENSITY);
    SDL_Renderer* sdlRenderer = SDL_CreateRenderer(window, nullptr);
    if (!window || !sdlRenderer) {
        SDL_Log("Window/renderer failed: %s", SDL_GetError());
        return 1;
    }

    auto fitWindowToPixels = [&] {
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
    };
    fitWindowToPixels();
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);

    SDL_Texture* pixelBufferTex = SDL_CreateTexture(sdlRenderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, screenWidth, screenHeight);
    SDL_SetTextureScaleMode(pixelBufferTex, SDL_SCALEMODE_NEAREST);

    const Asset* crosshairAsset = findAsset("crosshair.png");
    SDL_Texture* crosshairTexture = crosshairAsset
        ? IMG_LoadTexture_IO(sdlRenderer, SDL_IOFromConstMem(crosshairAsset->data, crosshairAsset->size), true)
        : nullptr;
    float crosshairTexW = 1.0f, crosshairTexH = 1.0f;
    SDL_GetTextureSize(crosshairTexture, &crosshairTexW, &crosshairTexH);

    SDL_SetRenderVSync(sdlRenderer, 1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
    ImGui::StyleColorsDark();

    ImGui_ImplSDL3_InitForSDLRenderer(window, sdlRenderer);
    ImGui_ImplSDLRenderer3_Init(sdlRenderer);

    Grid grid = makeTestGrid();

    TextureArray textures;
    textures[0] = *Texture::load("basalt.jpg", TextureKind::Tile);
    textures[1] = *Texture::load("gecko.jpg", TextureKind::Tile);
    textures[2] = *Texture::load("ye.png", TextureKind::Sprite);

    std::vector<Billboard> billboards = {
        { Vec2(6.5f, 8.0f), 0.3f, 2 },
    };

    Enemy enemy;
    enemy.billboardIndex = 0;

    Player player;
    player.pos = Vec2(8.8f, 10.8f);

    Input input;
    Renderer renderer;

    bool running = true;
    Uint64 last = SDL_GetTicksNS();
    while (running) {
        Uint64 now = SDL_GetTicksNS();
        float dt = (now - last) / 1e9f;
        last = now;

        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT)
                running = false;
            if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || event.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED)
                fitWindowToPixels();
        }
        input.update();

        player.update(input, grid, dt);

        // Simple enemy logic
        Billboard& billboard = billboards[enemy.billboardIndex];
        Vec2 vectorToPlayer{ player.pos.x - billboard.pos.x, player.pos.y - billboard.pos.y };
        if (vectorToPlayer.sqrMagnitude() < enemy.viewDistance * enemy.viewDistance)
            enemy.foundTarget = true;

        if (enemy.foundTarget) {
            if (vectorToPlayer.sqrMagnitude() > enemy.targetStopRadius * enemy.targetStopRadius) {
                billboard.pos += vectorToPlayer.normalized() * enemy.walkSpeed * dt;
            }

        }

        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        ImGui::Begin("Performance");
        ImGui::Text("%.1f FPS", io.Framerate);
        ImGui::End();

        ImGui::Begin("Lighting");
        if (ImGui::SliderFloat("Fog density", &renderer.fogDensity, 0.0f, 0.5f))
            renderer.bakeShading();
        ImGui::End();

        ImGui::Begin("Camera");
        ImGui::SliderFloat("FOV", &renderer.horizontalFOV, 70.0f, 120.0f);
        ImGui::End();

        ImGui::Render();
        SDL_SetRenderDrawColor(sdlRenderer, 30, 30, 36, 255);
        SDL_RenderClear(sdlRenderer);

        renderer.render(player, grid, billboards, textures);

        SDL_UpdateTexture(pixelBufferTex, NULL, renderer.pixels(), screenWidth * sizeof(uint32_t));
        SDL_RenderTexture(sdlRenderer, pixelBufferTex, NULL, NULL);

        SDL_FRect crosshairRect;
        crosshairRect.w = crosshairTexW;
        crosshairRect.h = crosshairTexH;
        crosshairRect.x = screenWidth / 2 - crosshairTexW / 2;
        crosshairRect.y = screenHeight / 2 - crosshairTexH / 2;
        SDL_RenderTexture(sdlRenderer, crosshairTexture, NULL, &crosshairRect);

        SDL_SetRenderScale(sdlRenderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), sdlRenderer);
        SDL_SetRenderScale(sdlRenderer, 1.0f, 1.0f);
        SDL_RenderPresent(sdlRenderer);
    }

    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(sdlRenderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
