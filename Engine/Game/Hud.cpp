#include "Hud.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

#include "Renderer.h"

namespace {

void fill(SDL_Renderer* r, float x, float y, float w, float h, Uint8 red, Uint8 green, Uint8 blue, Uint8 alpha = 255) {
    SDL_SetRenderDrawColor(r, red, green, blue, alpha);
    SDL_FRect rect{ x, y, w, h };
    SDL_RenderFillRect(r, &rect);
}

void text(SDL_Renderer* r, float x, float y, float scale, const std::string& s, SDL_Color c) {
    SDL_SetRenderScale(r, scale, scale);
    SDL_SetRenderDrawColor(r, 0, 0, 0, c.a);
    SDL_RenderDebugText(r, x / scale + 1, y / scale + 1, s.c_str());
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_RenderDebugText(r, x / scale, y / scale, s.c_str());
    SDL_SetRenderScale(r, 1.0f, 1.0f);
}

void centredText(SDL_Renderer* r, float y, float scale, const std::string& s, SDL_Color c) {
    float width = s.size() * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE * scale;
    text(r, (screenWidth - width) / 2, y, scale, s, c);
}

void drawGun(SDL_Renderer* r, const Player& player) {
    float cx = screenWidth / 2.0f + 90.0f;
    float top = screenHeight - 190.0f;

    if (player.gunKick > 0.06f) {
        fill(r, cx - 26, top - 52, 52, 40, 255, 150, 30);
        fill(r, cx - 14, top - 64, 28, 64, 255, 220, 90);
        fill(r, cx - 8, top - 44, 16, 30, 255, 255, 220);
    }
    fill(r, cx - 14, top - 10, 28, 40, 30, 30, 34);
    fill(r, cx - 40, top + 26, 80, 70, 70, 70, 78);
    fill(r, cx - 36, top + 30, 8, 62, 120, 120, 130);
    fill(r, cx - 46, top + 92, 92, 110, 40, 40, 45);
    fill(r, cx - 46, top + 92, 92, 8, 25, 25, 28);
}

void drawHealth(SDL_Renderer* r, const Level& level) {
    const Player& p = level.player;
    float x = 24, y = screenHeight - 52, w = 260, h = 28;
    float fraction = std::clamp(p.health / float(Player::MaxHealth), 0.0f, 1.0f);
    bool low = fraction <= 0.3f;

    fill(r, x - 3, y - 3, w + 6, h + 6, 0, 0, 0, 200);
    fill(r, x, y, w, h, 60, 15, 12);
    fill(r, x, y, w * fraction, h, low ? 230 : 200, low ? 40 : 30, 25);
    fill(r, x, y, w * fraction, h / 2, 255, 255, 255, 50);
    text(r, x + 10, y + 6, 2.0f, "HP " + std::to_string(p.health), { 255, 255, 255, 255 });

    if (level.exitOpen()) {
        std::string open = "EXIT OPEN";
        text(r, screenWidth - 24 - open.size() * 16.0f, y + 6, 2.0f, open, { 110, 255, 110, 255 });
    } else {
        std::string enemies = "ENEMIES " + std::to_string(level.enemies.size());
        text(r, screenWidth - 24 - enemies.size() * 16.0f, y + 6, 2.0f, enemies, { 255, 255, 255, 255 });
    }
}

}

void drawHud(SDL_Renderer* r, const Level& level) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

    if (!level.over())
        drawGun(r, level.player);
    drawHealth(r, level);

    if (level.player.hurtTimer > 0.0f)
        fill(r, 0, 0, screenWidth, screenHeight, 200, 0, 0, Uint8(110 * level.player.hurtTimer / 0.35f));

    if (level.dead()) {
        fill(r, 0, 0, screenWidth, screenHeight, 90, 0, 0, 170);
        centredText(r, screenHeight / 2.0f - 70, 8.0f, "YOU DIED", { 255, 60, 40, 255 });
    } else if (level.won) {
        fill(r, 0, 0, screenWidth, screenHeight, 0, 0, 0, 170);
        centredText(r, screenHeight / 2.0f - 70, 8.0f, "LEVEL COMPLETE", { 255, 210, 80, 255 });
    }
    if (level.over())
        centredText(r, screenHeight / 2.0f + 20, 2.5f, "R to play again   Esc for the menu", { 230, 230, 230, 255 });

    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
}
