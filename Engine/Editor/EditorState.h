#pragma once
#include <vector>

#include <SDL3/SDL.h>

#include "Level.h"

enum class Tool { Wall, Floor, PlayerStart, PlayerEnd, Enemy };

struct EditorState {
    Level level;

    std::vector<SDL_Texture*> texturePreviews, spritePreviews;

    Tool tool = Tool::Wall;
    int brushTexture = 0;
    int brushSprite = 0;
    int selectedEnemy = -1;
};
