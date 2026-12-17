#include "Level.h"

#include <algorithm>
#include <cmath>

#include "Pathfinding.h"

namespace {
constexpr float GunCooldown = 0.25f;
constexpr float GunKickTime = 0.12f;
constexpr uint8_t GunDamage = 1;
constexpr float HitFlashTime = 0.12f;
constexpr float HurtFlashTime = 0.35f;
constexpr float AttackCooldown = 1.0f;
constexpr float RepathInterval = 0.4f;
constexpr float ChaseDirectRange = 2.0f;
}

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
    level.playerEndX = 14;
    level.playerEndY = 14;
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
    if (over()) return;

    player.update(input, grid, dt);
    player.hurtTimer = std::max(0.0f, player.hurtTimer - dt);
    player.gunKick = std::max(0.0f, player.gunKick - dt);
    player.gunCooldown = std::max(0.0f, player.gunCooldown - dt);
    for (Billboard& b : billboards)
        b.flash = std::max(0.0f, b.flash - dt);

    if ((input.held(SDL_SCANCODE_SPACE) || input.held(SDL_SCANCODE_LCTRL)) && player.gunCooldown <= 0.0f)
        shoot();

    updateEnemies(dt);

    if (exitOpen() && (int)std::floor(player.pos.x) == playerEndX && (int)std::floor(player.pos.y) == playerEndY)
        won = true;
}

void Level::shoot() {
    player.gunCooldown = GunCooldown;
    player.gunKick = GunKickTime;

    Vec2 dir = player.dir();
    auto wall = raycastGrid(player.pos, dir, grid, 100.0f);
    float nearest = wall ? wall->d : INFINITY;
    int target = -1;
    for (int i = 0; i < (int)enemies.size(); i++) {
        const Billboard& b = billboards[enemies[i].billboardIndex];
        Vec2 d = b.pos - player.pos;
        float along = d.dot(dir);
        if (along <= 0.0f || along >= nearest) continue;
        if (std::abs(d.cross(dir)) > std::max(b.width * 0.5f, 0.2f)) continue;
        nearest = along;
        target = i;
    }
    if (target < 0) return;

    Enemy& enemy = enemies[target];
    if (enemy.health <= GunDamage) {
        removeEnemy(target);
        return;
    }
    enemy.health -= GunDamage;
    enemy.foundTarget = true;
    billboards[enemy.billboardIndex].flash = HitFlashTime;
}

void Level::updateEnemies(float dt) {
    int playerX = (int)std::floor(player.pos.x), playerY = (int)std::floor(player.pos.y);

    for (Enemy& enemy : enemies) {
        Billboard& billboard = billboards[enemy.billboardIndex];
        Vec2 toPlayer = player.pos - billboard.pos;
        float dist = toPlayer.magnitude();
        bool canSee = dist < enemy.viewDistance && lineOfSight(grid, billboard.pos, player.pos);
        if (canSee) enemy.foundTarget = true;
        if (!enemy.foundTarget) continue;

        enemy.attackTimer = std::max(0.0f, enemy.attackTimer - dt);
        if (canSee && dist <= enemy.targetStopRadius) {
            if (enemy.attackTimer <= 0.0f) {
                player.health = std::max(0, player.health - enemy.damage);
                player.hurtTimer = HurtFlashTime;
                enemy.attackTimer = AttackCooldown;
            }
            continue;
        }

        Vec2 target;
        if (canSee && dist < ChaseDirectRange) {
            target = player.pos;
        } else {
            enemy.repathTimer -= dt;
            if (enemy.repathTimer <= 0.0f) {
                enemy.path = findPath(grid, (int)std::floor(billboard.pos.x), (int)std::floor(billboard.pos.y), playerX, playerY);
                enemy.repathTimer = RepathInterval;
            }
            while (!enemy.path.empty() && (enemy.path.back() - billboard.pos).sqrMagnitude() < 0.01f)
                enemy.path.pop_back();
            if (enemy.path.empty()) continue;
            target = enemy.path.back();
        }

        Vec2 step = target - billboard.pos;
        float length = step.magnitude();
        float move = enemy.walkSpeed * dt;
        billboard.pos += length <= move ? step : step * (move / length);
    }
}
