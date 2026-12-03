#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include "GameWindow.h"
#include "Input.h"
#include "Level.h"
#include "Renderer.h"
#include "Texture.h"

struct TextureImportQueue {
    std::mutex mutex;
    std::vector<std::string> paths;
};

static void SDLCALL onTextureFilesChosen(void* userdata, const char* const* filelist, int) {
    if (!filelist) {
        SDL_Log("File dialog failed: %s", SDL_GetError());
        return;
    }
    auto* queue = static_cast<TextureImportQueue*>(userdata);
    std::lock_guard<std::mutex> lock(queue->mutex);
    for (; *filelist; ++filelist)
        queue->paths.emplace_back(*filelist);
}

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    GameWindow gameWindow;
    if (!gameWindow.create("Ulvesteen Editor"))
        return 1;
    SDL_Renderer* sdlRenderer = gameWindow.renderer;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
    ImGui::StyleColorsDark();

    ImGui_ImplSDL3_InitForSDLRenderer(gameWindow.window, sdlRenderer);
    ImGui_ImplSDLRenderer3_Init(sdlRenderer);

    Level level = makeTestLevel();
    Input input;
    Renderer renderer;

    auto makePreview = [&](const Texture& t) -> SDL_Texture* {
        if (t.pixels.empty()) return nullptr;
        SDL_Texture* preview = SDL_CreateTexture(sdlRenderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, t.width, t.height);
        if (!preview) return nullptr;
        SDL_UpdateTexture(preview, nullptr, t.pixels.data(), t.width * sizeof(Color));
        SDL_SetTextureScaleMode(preview, SDL_SCALEMODE_NEAREST);
        return preview;
    };
    std::vector<SDL_Texture*> texturePreviews, spritePreviews;
    for (const Texture& t : level.textures) texturePreviews.push_back(makePreview(t));
    for (const Texture& t : level.sprites) spritePreviews.push_back(makePreview(t));

    auto showPreview = [](SDL_Texture* preview, const Texture& t, int index) {
        constexpr float previewHeight = 64.0f;
        float w = previewHeight * t.width / t.height;
        if (preview) ImGui::Image((ImTextureID)(intptr_t)preview, ImVec2(w, previewHeight));
        else         ImGui::Dummy(ImVec2(w, previewHeight));
        ImGui::SameLine();
        ImGui::Text("%d\n%dx%d", index, t.width, t.height);
    };

    TextureImportQueue importQueue;
    std::string importError;
    char mapNameInput[64] = {};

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
            gameWindow.handleEvent(event);
        }
        input.update();

        std::vector<std::string> chosenPaths;
        {
            std::lock_guard<std::mutex> lock(importQueue.mutex);
            chosenPaths.swap(importQueue.paths);
        }
        for (const std::string& path : chosenPaths) {
            if (level.textures.size() >= MaxTextures) {
                importError = "Texture limit reached (" + std::to_string(MaxTextures) + ")";
                break;
            }
            auto tex = Texture::loadFile(path.c_str(), TextureKind::Tile);
            if (!tex) {
                importError = "Could not load " + path;
                continue;
            }
            importError.clear();
            level.textures.push_back(std::move(*tex));
            texturePreviews.push_back(makePreview(level.textures.back()));
        }

        level.update(input, dt);

        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        ImGui::Begin("Map");
        ImGui::InputText("Map Name", mapNameInput, sizeof(mapNameInput));
        ImGui::End();

        ImGui::Begin("Performance");
        ImGui::Text("%.1f FPS", io.Framerate);
        ImGui::End();

        ImGui::Begin("Lighting");
        if (ImGui::SliderFloat("Fog density", &renderer.fogDensity, 0.0f, 0.5f))
            renderer.bakeShading();
        if (ImGui::ColorEdit3("Fog color", renderer.fogColor))
            renderer.bakeShading();
        ImGui::End();

        ImGui::Begin("Camera");
        ImGui::SliderFloat("FOV", &renderer.horizontalFOV, 70.0f, 120.0f);
        ImGui::End();

        ImGui::Begin("Textures");
        if (ImGui::CollapsingHeader("Tile textures", ImGuiTreeNodeFlags_DefaultOpen)) {
            int removeIndex = -1;
            for (int i = 0; i < (int)level.textures.size(); i++) {
                ImGui::PushID(i);
                showPreview(texturePreviews[i], level.textures[i], i);
                ImGui::SameLine();
                ImGui::BeginDisabled(level.textures.size() <= 1);
                if (ImGui::Button("Remove")) removeIndex = i;
                ImGui::EndDisabled();
                ImGui::PopID();
            }
            if (removeIndex >= 0) {
                SDL_DestroyTexture(texturePreviews[removeIndex]);
                texturePreviews.erase(texturePreviews.begin() + removeIndex);
                level.textures.erase(level.textures.begin() + removeIndex);
                level.grid.removeTexture(static_cast<uint8_t>(removeIndex));
            }

            ImGui::BeginDisabled(level.textures.size() >= MaxTextures);
            if (ImGui::Button("Add texture...")) {
                static const SDL_DialogFileFilter filters[] = { { "Images", "png;jpg;jpeg" } };
                SDL_ShowOpenFileDialog(onTextureFilesChosen, &importQueue, gameWindow.window, filters, 1, nullptr, true);
            }
            ImGui::EndDisabled();
            if (!importError.empty())
                ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", importError.c_str());
        }
        if (ImGui::CollapsingHeader("Sprites", ImGuiTreeNodeFlags_DefaultOpen)) {
            for (int i = 0; i < (int)level.sprites.size(); i++)
                if (spritePreviews[i]) showPreview(spritePreviews[i], level.sprites[i], i);
        }
        ImGui::End();

        ImGui::Render();

        renderer.render(level.player, level.grid, level.billboards, level.textures, level.sprites);
        gameWindow.drawWorld(renderer.pixels());

        SDL_SetRenderScale(sdlRenderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), sdlRenderer);
        SDL_SetRenderScale(sdlRenderer, 1.0f, 1.0f);
        gameWindow.present();
    }

    for (SDL_Texture* preview : texturePreviews) SDL_DestroyTexture(preview);
    for (SDL_Texture* preview : spritePreviews) SDL_DestroyTexture(preview);

    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    gameWindow.destroy();
    SDL_Quit();
    return 0;
}
