#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>
#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>

#include "EditorState.h"
#include "GridView.h"
#include "Http.h"
#include "Level.h"
#include "MapFile.h"
#include "PathQueue.h"
#include "Texture.h"

static void buildDefaultLayout(ImGuiID dockspaceId) {
    ImGui::DockBuilderRemoveNode(dockspaceId);
    ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockspaceId, ImGui::GetMainViewport()->WorkSize);

    ImGuiID centre = dockspaceId;
    ImGuiID left = ImGui::DockBuilderSplitNode(centre, ImGuiDir_Left, 0.25f, nullptr, &centre);
    ImGuiID right = ImGui::DockBuilderSplitNode(centre, ImGuiDir_Right, 0.33f, nullptr, &centre);
    ImGuiID leftBottom = ImGui::DockBuilderSplitNode(left, ImGuiDir_Down, 0.4f, nullptr, &left);
    ImGuiID rightBottom = ImGui::DockBuilderSplitNode(right, ImGuiDir_Down, 0.45f, nullptr, &right);

    ImGui::DockBuilderDockWindow("Grid", centre);
    ImGui::DockBuilderDockWindow("Map", left);
    ImGui::DockBuilderDockWindow("Lighting", leftBottom);
    ImGui::DockBuilderDockWindow("Camera", leftBottom);
    ImGui::DockBuilderDockWindow("Textures", right);
    ImGui::DockBuilderDockWindow("Enemy", rightBottom);
    ImGui::DockBuilderFinish(dockspaceId);
}

constexpr int MinMapSize = 3;

static Level makeEmptyLevel(int width, int height, Level& current) {
    Level level;
    level.name = "Untitled";
    level.textures = std::move(current.textures);
    level.sprites = std::move(current.sprites);
    level.grid = Grid(width, height);
    for (int x = 0; x < width; x++) {
        level.grid.at(x, 0) = Tile::wall(0);
        level.grid.at(x, height - 1) = Tile::wall(0);
    }
    for (int y = 0; y < height; y++) {
        level.grid.at(0, y) = Tile::wall(0);
        level.grid.at(width - 1, y) = Tile::wall(0);
    }
    level.player.pos = Vec2(1.5f, 1.5f);
    level.playerEndX = width - 2;
    level.playerEndY = height - 2;
    return level;
}

static void clampPlayerToGrid(Level& level) {
    const Grid& grid = level.grid;
    level.player.pos.x = std::clamp(level.player.pos.x, 0.5f, grid.width - 0.5f);
    level.player.pos.y = std::clamp(level.player.pos.y, 0.5f, grid.height - 0.5f);
    level.playerEndX = std::clamp(level.playerEndX, 0, grid.width - 1);
    level.playerEndY = std::clamp(level.playerEndY, 0, grid.height - 1);
}

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow("Ulvesteen Editor", 1280, 720, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    SDL_Renderer* sdlRenderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;
    if (!window || !sdlRenderer) {
        SDL_Log("Window/renderer failed: %s", SDL_GetError());
        return 1;
    }
    SDL_SetRenderVSync(sdlRenderer, 1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
    ImGui::StyleColorsDark();

    ImGui_ImplSDL3_InitForSDLRenderer(window, sdlRenderer);
    ImGui_ImplSDLRenderer3_Init(sdlRenderer);

    EditorState state;
    state.level = makeTestLevel();
    Level& level = state.level;
    GridView gridView;

    auto makePreview = [&](const Texture& t) -> SDL_Texture* {
        if (t.pixels.empty()) return nullptr;
        SDL_Texture* preview = SDL_CreateTexture(sdlRenderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, t.width, t.height);
        if (!preview) return nullptr;
        SDL_UpdateTexture(preview, nullptr, t.pixels.data(), t.width * sizeof(Color));
        SDL_SetTextureScaleMode(preview, SDL_SCALEMODE_NEAREST);
        return preview;
    };
    auto rebuildPreviews = [&] {
        for (SDL_Texture* preview : state.texturePreviews) SDL_DestroyTexture(preview);
        for (SDL_Texture* preview : state.spritePreviews) SDL_DestroyTexture(preview);
        state.texturePreviews.clear();
        state.spritePreviews.clear();
        for (const Texture& t : level.textures) state.texturePreviews.push_back(makePreview(t));
        for (const Texture& t : level.sprites) state.spritePreviews.push_back(makePreview(t));
    };
    rebuildPreviews();

    auto showPreview = [](SDL_Texture* preview, const Texture& t, int index, bool selected) -> bool {
        constexpr float previewHeight = 64.0f;
        ImVec2 size(previewHeight * t.width / t.height, previewHeight);
        ImGui::PushStyleColor(ImGuiCol_Button, selected ? ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive) : ImVec4(0, 0, 0, 0));
        bool clicked = preview ? ImGui::ImageButton("preview", (ImTextureID)(intptr_t)preview, size)
                               : ImGui::Button("?", size);
        ImGui::PopStyleColor();
        ImGui::SameLine();
        ImGui::Text("%d\n%dx%d", index, t.width, t.height);
        return clicked;
    };

    PathQueue importQueue, openQueue, saveQueue;
    std::string importError;

    std::string mapPath;
    std::string mapStatus;
    int resizeInput[2] = { level.grid.width, level.grid.height };
    int newMapInput[2] = { 16, 16 };

    std::string serverUrl = "https://wolf.blackmesa.dk";
    std::string author;
    std::string uploadStatus;
    auto upload = [&] {
        std::string url = serverUrl;
        while (!url.empty() && url.back() == '/') url.pop_back();
        url += "/api/maps?author=" + urlEncode(author);
        HttpResponse response = httpRequest("POST", url, serializeMap(level), "application/octet-stream");
        if (!response.error.empty())
            uploadStatus = "Upload failed: " + response.error;
        else if (response.status != 201)
            uploadStatus = "Upload failed (" + std::to_string(response.status) + "): " + response.bodyText().substr(0, 200);
        else
            uploadStatus = "Uploaded \"" + level.name + "\" to the website";
    };

    auto onLevelReplaced = [&] {
        rebuildPreviews();
        importError.clear();
        state.selectedEnemy = -1;
        state.brushTexture = 0;
        state.brushSprite = 0;
        resizeInput[0] = level.grid.width;
        resizeInput[1] = level.grid.height;
        gridView.fitOnNextDraw();
    };

    static const SDL_DialogFileFilter mapFilters[] = { { "Map", "gmap" } };
    auto saveTo = [&](std::string path) {
        if (!path.ends_with(".gmap")) path += ".gmap";
        if (saveMap(path.c_str(), level)) {
            mapPath = path;
            mapStatus = "Saved " + path;
        } else {
            mapStatus = "Could not save " + path;
        }
    };
    auto showSaveDialog = [&] {
        SDL_ShowSaveFileDialog(PathQueue::onFilesChosen, &saveQueue, window, mapFilters, 1, mapPath.empty() ? nullptr : mapPath.c_str());
    };
    auto showOpenDialog = [&] {
        SDL_ShowOpenFileDialog(PathQueue::onFilesChosen, &openQueue, window, mapFilters, 1, nullptr, false);
    };
    auto save = [&] {
        if (mapPath.empty()) showSaveDialog();
        else saveTo(mapPath);
    };

    bool resetLayout = false;
    bool openNewMapPopup = false;

    bool running = true;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT)
                running = false;
        }

        for (const std::string& path : importQueue.take()) {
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
            state.texturePreviews.push_back(makePreview(level.textures.back()));
        }

        for (const std::string& path : openQueue.take()) {
            if (auto loaded = loadMap(path.c_str())) {
                level = std::move(*loaded);
                onLevelReplaced();
                mapPath = path;
                mapStatus = "Opened " + path;
            } else {
                mapStatus = "Could not open " + path;
            }
        }
        for (const std::string& path : saveQueue.take())
            saveTo(path);

        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        if (ImGui::BeginMainMenuBar()) {
            if (ImGui::BeginMenu("File")) {
                if (ImGui::MenuItem("New Map...")) openNewMapPopup = true;
                if (ImGui::MenuItem("Open...")) showOpenDialog();
                if (ImGui::MenuItem("Save")) save();
                if (ImGui::MenuItem("Save As...")) showSaveDialog();
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("View")) {
                if (ImGui::MenuItem("Reset Layout")) resetLayout = true;
                ImGui::EndMenu();
            }
            ImGui::EndMainMenuBar();
        }

        ImGuiID dockspaceId = ImGui::GetID("EditorDockSpace");
        if (resetLayout || !ImGui::DockBuilderGetNode(dockspaceId)) {
            buildDefaultLayout(dockspaceId);
            resetLayout = false;
        }
        ImGui::DockSpaceOverViewport(dockspaceId);

        gridView.draw(state);

        ImGui::Begin("Map");
        ImGui::InputText("Name", &level.name);
        if (ImGui::Button("New..."))
            openNewMapPopup = true;
        ImGui::SameLine();
        if (ImGui::Button("Open..."))
            showOpenDialog();
        ImGui::SameLine();
        if (ImGui::Button("Save"))
            save();
        ImGui::SameLine();
        if (ImGui::Button("Save As..."))
            showSaveDialog();
        if (!mapStatus.empty())
            ImGui::TextWrapped("%s", mapStatus.c_str());

        ImGui::SeparatorText("Size");
        ImGui::Text("Current: %d x %d", level.grid.width, level.grid.height);
        ImGui::InputInt2("##resize", resizeInput);
        ImGui::SameLine();
        if (ImGui::Button("Resize")) {
            resizeInput[0] = std::clamp(resizeInput[0], MinMapSize, MaxGridSize);
            resizeInput[1] = std::clamp(resizeInput[1], MinMapSize, MaxGridSize);
            level.grid.resize(resizeInput[0], resizeInput[1]);
            clampPlayerToGrid(level);
            gridView.fitOnNextDraw();
        }

        ImGui::SeparatorText("Player");
        ImGui::DragFloat2("Start", &level.player.pos.x, 0.05f, 0.0f, (float)std::max(level.grid.width, level.grid.height), "%.2f");
        ImGui::SliderFloat("Facing", &level.player.rotation, 0.0f, 360.0f, "%.0f deg");
        int end[2] = { level.playerEndX, level.playerEndY };
        if (ImGui::InputInt2("End", end)) {
            level.playerEndX = end[0];
            level.playerEndY = end[1];
        }
        clampPlayerToGrid(level);

        ImGui::SeparatorText("Website");
        ImGui::InputText("Server", &serverUrl);
        ImGui::InputTextWithHint("Author", "Your name", &author);
        ImGui::BeginDisabled(author.empty());
        if (ImGui::Button("Upload map"))
            upload();
        ImGui::EndDisabled();
        if (!uploadStatus.empty())
            ImGui::TextWrapped("%s", uploadStatus.c_str());
        ImGui::End();

        if (openNewMapPopup) {
            ImGui::OpenPopup("New Map");
            openNewMapPopup = false;
        }
        if (ImGui::BeginPopupModal("New Map", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("Replaces the current map. Textures and sprites are kept.");
            ImGui::InputInt2("Size", newMapInput);
            if (ImGui::Button("Create")) {
                int w = std::clamp(newMapInput[0], MinMapSize, MaxGridSize);
                int h = std::clamp(newMapInput[1], MinMapSize, MaxGridSize);
                level = makeEmptyLevel(w, h, level);
                onLevelReplaced();
                mapPath.clear();
                mapStatus.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel"))
                ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        ImGui::Begin("Lighting");
        ImGui::SliderFloat("Fog density", &level.view.fogDensity, 0.0f, 0.5f);
        ImGui::ColorEdit3("Fog color", level.view.fogColor);
        ImGui::End();

        ImGui::Begin("Camera");
        ImGui::SliderFloat("FOV", &level.view.horizontalFOV, 70.0f, 120.0f);
        ImGui::End();

        ImGui::Begin("Textures");
        if (ImGui::CollapsingHeader("Tile textures", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::TextDisabled("Click one to paint with it");
            int removeIndex = -1;
            for (int i = 0; i < (int)level.textures.size(); i++) {
                ImGui::PushID(i);
                if (showPreview(state.texturePreviews[i], level.textures[i], i, i == state.brushTexture))
                    state.brushTexture = i;
                ImGui::SameLine();
                ImGui::BeginDisabled(level.textures.size() <= 1);
                if (ImGui::Button("Remove")) removeIndex = i;
                ImGui::EndDisabled();
                ImGui::PopID();
            }
            if (removeIndex >= 0) {
                SDL_DestroyTexture(state.texturePreviews[removeIndex]);
                state.texturePreviews.erase(state.texturePreviews.begin() + removeIndex);
                level.textures.erase(level.textures.begin() + removeIndex);
                level.grid.removeTexture(static_cast<uint8_t>(removeIndex));
                if (state.brushTexture > removeIndex) state.brushTexture--;
                state.brushTexture = std::clamp(state.brushTexture, 0, (int)level.textures.size() - 1);
            }

            ImGui::BeginDisabled(level.textures.size() >= MaxTextures);
            if (ImGui::Button("Add texture...")) {
                static const SDL_DialogFileFilter filters[] = { { "Images", "png;jpg;jpeg" } };
                SDL_ShowOpenFileDialog(PathQueue::onFilesChosen, &importQueue, window, filters, 1, nullptr, true);
            }
            ImGui::EndDisabled();
            if (!importError.empty())
                ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", importError.c_str());
        }
        if (ImGui::CollapsingHeader("Sprites", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::TextDisabled("Click one to use it for new enemies");
            ImGui::PushID("sprites");
            for (int i = 0; i < (int)level.sprites.size(); i++) {
                ImGui::PushID(i);
                if (showPreview(state.spritePreviews[i], level.sprites[i], i, i == state.brushSprite))
                    state.brushSprite = i;
                ImGui::PopID();
            }
            ImGui::PopID();
        }
        ImGui::End();

        ImGui::Begin("Enemy");
        if (state.selectedEnemy >= 0 && state.selectedEnemy < (int)level.enemies.size()) {
            Enemy& enemy = level.enemies[state.selectedEnemy];
            Billboard& billboard = level.billboards[enemy.billboardIndex];

            ImGui::Text("Enemy %d of %d", state.selectedEnemy + 1, (int)level.enemies.size());
            ImGui::DragFloat2("Position", &billboard.pos.x, 0.05f, 0.0f, 0.0f, "%.2f");
            if (!level.sprites.empty()) {
                ImGui::SliderInt("Sprite", &billboard.sprite, 0, (int)level.sprites.size() - 1);
                billboard.sprite = std::clamp(billboard.sprite, 0, (int)level.sprites.size() - 1);
                if (SDL_Texture* preview = state.spritePreviews[billboard.sprite]) {
                    const Texture& t = level.sprites[billboard.sprite];
                    ImGui::Image((ImTextureID)(intptr_t)preview, ImVec2(48.0f * t.width / t.height, 48.0f));
                }
            }
            ImGui::DragFloat("Width", &billboard.width, 0.01f, 0.05f, 4.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);

            ImGui::SeparatorText("Behaviour");
            const uint8_t minHealth = 1, maxHealth = 255;
            ImGui::DragScalar("Health", ImGuiDataType_U8, &enemy.health, 0.2f, &minHealth, &maxHealth);
            const uint8_t minDamage = 0, maxDamage = 100;
            ImGui::DragScalar("Damage", ImGuiDataType_U8, &enemy.damage, 0.2f, &minDamage, &maxDamage);
            ImGui::DragFloat("Walk speed", &enemy.walkSpeed, 0.01f, 0.0f, 10.0f, "%.2f");
            ImGui::DragFloat("View distance", &enemy.viewDistance, 0.05f, 0.0f, 64.0f, "%.1f");
            ImGui::DragFloat("Attack range", &enemy.targetStopRadius, 0.01f, 0.0f, 16.0f, "%.2f");

            ImGui::Spacing();
            if (ImGui::Button("Delete enemy")) {
                level.removeEnemy(state.selectedEnemy);
                state.selectedEnemy = -1;
            }
        } else {
            ImGui::Text("%d enemies", (int)level.enemies.size());
            ImGui::TextWrapped("With the Enemy tool, click empty floor to place an enemy, or click an enemy to select it and drag to move it.");
        }
        ImGui::End();

        ImGui::Render();

        SDL_SetRenderDrawColor(sdlRenderer, 30, 30, 36, 255);
        SDL_RenderClear(sdlRenderer);

        SDL_SetRenderScale(sdlRenderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), sdlRenderer);
        SDL_SetRenderScale(sdlRenderer, 1.0f, 1.0f);
        SDL_RenderPresent(sdlRenderer);
    }

    for (SDL_Texture* preview : state.texturePreviews) SDL_DestroyTexture(preview);
    for (SDL_Texture* preview : state.spritePreviews) SDL_DestroyTexture(preview);

    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(sdlRenderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
