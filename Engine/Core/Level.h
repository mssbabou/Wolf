#pragma once
#include <cstdint>
#include <string>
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

struct ViewSettings {
    float fogDensity = 0.3f;
    float fogColor[3] = { 0.0f, 0.0f, 0.0f };
    float horizontalFOV = 80.0f;
};

struct Level {
    std::string name;
    int playerEndX = 0, playerEndY = 0;
    ViewSettings view;

    Grid grid{ 0, 0 };
    TextureArray textures;
    std::vector<Texture> sprites;
    std::vector<Billboard> billboards;
    std::vector<Enemy> enemies;
    Player player;

    void update(const Input& input, float dt);

    int addEnemy(Vec2 pos, int sprite, float width = 0.3f);
    void removeEnemy(int index);
};

Level makeTestLevel();
