#pragma once
#include <algorithm>
#include <array>

#include <SDL3/SDL.h>

struct Input {
    std::array<bool, SDL_SCANCODE_COUNT> prev{}, curr{};

    void update() {
        prev = curr;
        const bool* keys = SDL_GetKeyboardState(nullptr);
        std::copy(keys, keys + SDL_SCANCODE_COUNT, curr.begin());
    }

    bool held(SDL_Scancode k)     const { return curr[k]; }
    bool pressed(SDL_Scancode k)  const { return curr[k] && !prev[k]; }
    bool released(SDL_Scancode k) const { return !curr[k] && prev[k]; }
};
