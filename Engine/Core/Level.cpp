#include "Level.h"

static Grid makeTestGrid() {
    Grid grid(16, 16);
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

Level makeTestLevel() {
    Level level;
    level.name = "Test Level";
    level.grid = makeTestGrid();

    level.textures.push_back(*Texture::load("basalt.jpg", TextureKind::Tile));
    level.textures.push_back(*Texture::load("gecko.jpg", TextureKind::Tile));

    level.sprites.push_back(*Texture::load("ye.png", TextureKind::Sprite));

    level.billboards = {
        { Vec2(6.5f, 8.0f), 0.3f, 0 },
        { Vec2(9.5f, 8.0f), 0.3f, 0 },
    };

    level.enemies = {
        { 0 },
        { 1 },
    };

    level.player.pos = Vec2(8.8f, 10.8f);
    return level;
}

int Level::addEnemy(Vec2 pos, int sprite, float width) {
    billboards.push_back({ pos, width, sprite });
    Enemy enemy;
    enemy.billboardIndex = static_cast<uint32_t>(billboards.size() - 1);
    enemies.push_back(enemy);
    return static_cast<int>(enemies.size() - 1);
}

void Level::removeEnemy(int index) {
    uint32_t billboard = enemies[index].billboardIndex;
    enemies.erase(enemies.begin() + index);
    billboards.erase(billboards.begin() + billboard);
    for (Enemy& enemy : enemies)
        if (enemy.billboardIndex > billboard)
            enemy.billboardIndex--;
}

void Level::update(const Input& input, float dt) {
    player.update(input, grid, dt);

    for (Enemy& enemy : enemies) {
        Billboard& billboard = billboards[enemy.billboardIndex];
        Vec2 vectorToPlayer{ player.pos.x - billboard.pos.x, player.pos.y - billboard.pos.y };
        if (vectorToPlayer.sqrMagnitude() < enemy.viewDistance * enemy.viewDistance)
            enemy.foundTarget = true;

        if (enemy.foundTarget) {
            if (vectorToPlayer.sqrMagnitude() > enemy.targetStopRadius * enemy.targetStopRadius) {
                billboard.pos += vectorToPlayer.normalized() * enemy.walkSpeed * dt;
            }
        }
    }
}
