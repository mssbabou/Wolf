#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include <SDL3/SDL.h>

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include "GameWindow.h"
#include "Http.h"
#include "Hud.h"
#include "Input.h"
#include "Level.h"
#include "MapFile.h"
#include "PathQueue.h"
#include "Renderer.h"
#include "UrlProtocol.h"

enum class Screen { Menu, Playing };

struct MapEntry {
    std::string name, path;
};

static std::string fileName(const std::string& path) {
    size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

static std::string stem(const std::string& path) {
    std::string name = fileName(path);
    size_t dot = name.find_last_of('.');
    return dot == std::string::npos ? name : name.substr(0, dot);
}

static std::string mapLinkToDownloadUrl(const std::string& link) {
    const std::string scheme = "gmap://";
    if (!link.starts_with(scheme)) return {};
    std::string rest = link.substr(scheme.size());
    while (!rest.empty() && rest.back() == '/') rest.pop_back();

    size_t slash = rest.find("/maps/");
    if (slash == std::string::npos || slash == 0) return {};
    std::string host = rest.substr(0, slash);
    std::string id = rest.substr(slash + 6);
    if (id.empty() || !std::all_of(id.begin(), id.end(), [](char c) { return c >= '0' && c <= '9'; }))
        return {};
    return "http://" + host + "/api/maps/" + id + "/file";
}

static std::string safeFileName(const std::string& name) {
    std::string out;
    for (unsigned char c : name)
        out += (c < 32 || std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos) ? '_' : char(c);
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
    return out.empty() ? "map" : out;
}

static bool sameFileContents(const std::string& path, const std::vector<uint8_t>& data) {
    size_t size = 0;
    void* existing = SDL_LoadFile(path.c_str(), &size);
    if (!existing) return false;
    bool same = size == data.size() && SDL_memcmp(existing, data.data(), size) == 0;
    SDL_free(existing);
    return same;
}

static std::string findMapsDir() {
    char* pref = SDL_GetPrefPath("Ulvesteen", "Ulvesteen");
    if (!pref) {
        SDL_Log("No pref path: %s", SDL_GetError());
        return {};
    }
    std::string base = pref;
    SDL_free(pref);
    std::string dir = base + "maps" + base.back();
    if (!SDL_CreateDirectory(dir.c_str()))
        SDL_Log("Could not create '%s': %s", dir.c_str(), SDL_GetError());
    return dir;
}

static std::vector<MapEntry> listMaps(const std::string& dir) {
    std::vector<MapEntry> maps;
    if (dir.empty()) return maps;

    int count = 0;
    char** files = SDL_GlobDirectory(dir.c_str(), "*.gmap", SDL_GLOB_CASEINSENSITIVE, &count);
    if (!files) return maps;
    for (int i = 0; i < count; i++)
        maps.push_back({ stem(files[i]), dir + files[i] });
    SDL_free(files);

    std::sort(maps.begin(), maps.end(), [](const MapEntry& a, const MapEntry& b) { return a.name < b.name; });
    return maps;
}

int main(int argc, char** argv) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    GameWindow gameWindow;
    if (!gameWindow.create("Ulvesteen"))
        return 1;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();
    ImGui::GetStyle().FontScaleMain = 1.5f;
    ImGui_ImplSDL3_InitForSDLRenderer(gameWindow.window, gameWindow.renderer);
    ImGui_ImplSDLRenderer3_Init(gameWindow.renderer);

    Screen screen = Screen::Menu;
    Level level;
    Level startLevel;
    Input input;
    Renderer renderer;

    const std::string mapsDir = findMapsDir();
    std::vector<MapEntry> maps = listMaps(mapsDir);
    PathQueue importQueue;
    std::string status;

    auto play = [&](Level loaded) {
        startLevel = std::move(loaded);
        level = startLevel;
        renderer.apply(level.view);
        screen = Screen::Playing;
        status.clear();
    };

    auto playFile = [&](const std::string& path) {
        if (auto loaded = loadMap(path.c_str())) play(std::move(*loaded));
        else status = "Could not load " + fileName(path);
    };

    auto importMap = [&](const std::string& path) {
        if (!loadMap(path.c_str())) {
            status = fileName(path) + " is not a valid map";
            return;
        }
        if (mapsDir.empty()) {
            status = "No maps folder to import into";
            return;
        }
        std::string dest = mapsDir + fileName(path);
        if (dest != path && !SDL_CopyFile(path.c_str(), dest.c_str())) {
            status = "Could not import " + fileName(path) + ": " + SDL_GetError();
            return;
        }
        maps = listMaps(mapsDir);
        status = "Imported " + stem(path);
    };

    auto openMapLink = [&](const std::string& link) {
        std::string url = mapLinkToDownloadUrl(link);
        if (url.empty()) {
            status = "Not a map link: " + link;
            return;
        }
        HttpResponse response = httpRequest("GET", url);
        if (!response.error.empty()) {
            status = "Could not download map: " + response.error;
            return;
        }
        if (response.status != 200) {
            status = "Could not download map (server answered " + std::to_string(response.status) + ")";
            return;
        }
        auto loaded = loadMapFromMemory(response.body.data(), response.body.size());
        if (!loaded) {
            status = "The downloaded map is not valid";
            return;
        }

        if (!mapsDir.empty()) {
            std::string base = mapsDir + safeFileName(loaded->name);
            std::string dest = base + ".gmap";
            for (int n = 2; SDL_GetPathInfo(dest.c_str(), nullptr) && !sameFileContents(dest, response.body); n++)
                dest = base + " (" + std::to_string(n) + ").gmap";
            if (SDL_SaveFile(dest.c_str(), response.body.data(), response.body.size()))
                maps = listMaps(mapsDir);
        }
        play(std::move(*loaded));
    };

    registerUrlProtocol();

    if (argc > 1) {
        std::string arg = argv[1];
        if (arg.starts_with("gmap://")) openMapLink(arg);
        else playFile(arg);
    }

    static const SDL_DialogFileFilter mapFilters[] = { { "Map", "gmap" } };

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
            if (screen == Screen::Menu)
                ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT)
                running = false;
            if (event.type == SDL_EVENT_DROP_FILE && event.drop.data)
                importMap(event.drop.data);
            gameWindow.handleEvent(event);
        }
        input.update();

        for (const std::string& path : importQueue.take())
            importMap(path);

        if (screen == Screen::Playing) {
            if (input.pressed(SDL_SCANCODE_ESCAPE)) {
                screen = Screen::Menu;
                continue;
            }

            if (level.over() && input.pressed(SDL_SCANCODE_R))
                level = startLevel;
            level.update(input, dt);

            renderer.render(level.player, level.grid, level.billboards, level.textures, level.sprites,
                            level.exitOpen() ? level.playerEndX : -1, level.exitOpen() ? level.playerEndY : -1);
            gameWindow.drawWorld(renderer.pixels());
            drawHud(gameWindow.renderer, level);

            framesCounted++;
            fpsTimer += dt;
            if (fpsTimer >= 0.5f) {
                SDL_snprintf(fpsText, sizeof(fpsText), "%.1f FPS", framesCounted / fpsTimer);
                framesCounted = 0;
                fpsTimer = 0.0f;
            }
            SDL_SetRenderDrawColor(gameWindow.renderer, 255, 255, 255, 255);
            SDL_RenderDebugText(gameWindow.renderer, 8.0f, 8.0f, fpsText);
        } else {
            ImGui_ImplSDLRenderer3_NewFrame();
            ImGui_ImplSDL3_NewFrame();
            ImGui::NewFrame();

            const ImGuiViewport* viewport = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
            ImGui::SetNextWindowSize(ImVec2(420.0f, 0.0f));
            ImGui::Begin("Ulvesteen", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse);

            const ImVec2 fullWidth(-FLT_MIN, 0.0f);
            ImGui::TextDisabled("WASD move, arrows turn, Space shoot");
            ImGui::SeparatorText("Built-in");
            if (ImGui::Button("Test Level", fullWidth))
                play(makeTestLevel());

            ImGui::SeparatorText("My maps");
            if (maps.empty())
                ImGui::TextDisabled("No maps yet. Import one, or drop a .gmap on the window.");
            for (const MapEntry& map : maps) {
                if (ImGui::Button(map.name.c_str(), fullWidth)) {
                    playFile(map.path);
                    break;
                }
            }

            ImGui::Spacing();
            if (ImGui::Button("Import map..."))
                SDL_ShowOpenFileDialog(PathQueue::onFilesChosen, &importQueue, gameWindow.window, mapFilters, 1, nullptr, true);
            ImGui::SameLine();
            ImGui::BeginDisabled(mapsDir.empty());
            if (ImGui::Button("Open maps folder"))
                SDL_OpenURL(((mapsDir[0] == '/' ? "file://" : "file:///") + mapsDir).c_str());
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button("Refresh"))
                maps = listMaps(mapsDir);

            if (!status.empty()) {
                ImGui::Spacing();
                ImGui::TextWrapped("%s", status.c_str());
            }

            ImGui::Spacing();
            if (ImGui::Button("Quit", fullWidth))
                running = false;

            ImGui::End();
            ImGui::Render();

            SDL_SetRenderDrawColor(gameWindow.renderer, 20, 20, 24, 255);
            SDL_RenderClear(gameWindow.renderer);
            SDL_SetRenderScale(gameWindow.renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
            ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), gameWindow.renderer);
            SDL_SetRenderScale(gameWindow.renderer, 1.0f, 1.0f);
        }

        gameWindow.present();
    }

    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    gameWindow.destroy();
    SDL_Quit();
    return 0;
}
