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
    uint8_t damage = 10;

    bool foundTarget = false;
    std::vector<Vec2> path;
    float repathTimer = 0.0f;
    float attackTimer = 0.0f;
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
    bool won = false;

    bool dead() const { return player.health <= 0; }
    bool exitOpen() const { return enemies.empty(); }
    bool over() const { return won || dead(); }

    void update(const Input& input, float dt);

    int addEnemy(Vec2 pos, int sprite, float width = 0.3f);
    void removeEnemy(int index);

private:
    void shoot();
    void updateEnemies(float dt);
};

Level makeTestLevel();
