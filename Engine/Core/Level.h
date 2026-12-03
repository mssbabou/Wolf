#pragma once
#include <cstdint>
#include <vector>

#include "Billboard.h"
#include "Grid.h"
#include "Input.h"
#include "Player.h"
#include "Texture.h"

struct Enemy {
    uint32_t billboardIndex = 0;
    uint8_t health = 5;
    float walkSpeed = 0.7f;
    float targetStopRadius = 1.0f;
    float viewDistance = 8.0f;
    bool foundTarget = false;
};

struct Level {
    Grid grid{ 0, 0 };
    TextureArray textures;
    std::vector<Texture> sprites;
    std::vector<Billboard> billboards;
    std::vector<Enemy> enemies;
    Player player;

    void update(const Input& input, float dt);
};

Level makeTestLevel();
