#pragma once
#include <mutex>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

struct PathQueue {
    std::mutex mutex;
    std::vector<std::string> paths;

    std::vector<std::string> take() {
        std::lock_guard<std::mutex> lock(mutex);
        std::vector<std::string> out;
        out.swap(paths);
        return out;
    }

    static void SDLCALL onFilesChosen(void* userdata, const char* const* filelist, int) {
        if (!filelist) {
            SDL_Log("File dialog failed: %s", SDL_GetError());
            return;
        }
        auto* queue = static_cast<PathQueue*>(userdata);
        std::lock_guard<std::mutex> lock(queue->mutex);
        for (; *filelist; ++filelist)
            queue->paths.emplace_back(*filelist);
    }
};
