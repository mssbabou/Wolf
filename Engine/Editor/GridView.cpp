#define IMGUI_DEFINE_MATH_OPERATORS
#include <imgui.h>

#include "GridView.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>

namespace {

constexpr float MinZoom = 2.0f, MaxZoom = 128.0f;

const char* const ToolNames[] = { "Wall", "Floor", "Start", "End", "Enemy" };

constexpr ImU32 BackgroundColor = IM_COL32(20, 20, 24, 255);
constexpr ImU32 FloorTint       = IM_COL32(85, 85, 95, 255);
constexpr ImU32 GridLineColor   = IM_COL32(0, 0, 0, 70);
constexpr ImU32 BorderColor     = IM_COL32(255, 255, 255, 90);
constexpr ImU32 HoverColor      = IM_COL32(255, 255, 255, 200);
constexpr ImU32 StartColor      = IM_COL32(255, 210, 60, 255);
constexpr ImU32 EndColor        = IM_COL32(70, 210, 100, 255);
constexpr ImU32 EndFill         = IM_COL32(70, 210, 100, 80);
constexpr ImU32 EnemyColor      = IM_COL32(230, 70, 60, 255);
constexpr ImU32 BillboardColor  = IM_COL32(170, 170, 170, 255);
constexpr ImU32 SelectedColor   = IM_COL32(255, 255, 255, 255);
constexpr ImU32 ViewRangeColor  = IM_COL32(230, 70, 60, 90);

ImTextureID textureId(SDL_Texture* texture) { return (ImTextureID)(intptr_t)texture; }

void paintLine(Grid& grid, int x0, int y0, int x1, int y1, uint8_t tile) {
    int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    while (true) {
        if (grid.inBounds(x0, y0)) grid.at(x0, y0) = tile;
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

float billboardRadius(const Billboard& b, float zoom) { return std::max(b.width * 0.5f * zoom, 4.0f); }

}

void GridView::draw(EditorState& state) {
    Level& level = state.level;
    Grid& grid = level.grid;
    if (state.selectedEnemy >= (int)level.enemies.size())
        state.selectedEnemy = -1;

    ImGui::Begin("Grid", nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    for (int i = 0; i < IM_ARRAYSIZE(ToolNames); i++) {
        Tool tool = static_cast<Tool>(i);
        if (i > 0) ImGui::SameLine();
        ImGui::BeginDisabled(tool == Tool::Enemy && level.sprites.empty());
        if (ImGui::RadioButton(ToolNames[i], state.tool == tool))
            state.tool = tool;
        ImGui::EndDisabled();
    }
    ImGui::SameLine();
    if (ImGui::Button("Fit"))
        autoFit = true;
    ImGui::SameLine();
    ImGui::TextDisabled("Right-drag: pan   Wheel: zoom");

    ImVec2 canvasPos = ImGui::GetCursorScreenPos();
    ImVec2 canvasSize = ImGui::GetContentRegionAvail();
    canvasSize.x = std::max(canvasSize.x, 1.0f);
    canvasSize.y = std::max(canvasSize.y, 1.0f);
    ImVec2 canvasEnd = canvasPos + canvasSize;
    ImGui::InvisibleButton("canvas", canvasSize,
        ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    bool hovered = ImGui::IsItemHovered();
    bool active = ImGui::IsItemActive();
    ImGuiIO& io = ImGui::GetIO();

    if (active && (ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0.0f) || ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0.0f))) {
        offsetX += io.MouseDelta.x;
        offsetY += io.MouseDelta.y;
        autoFit = false;
    }

    if (hovered && io.MouseWheel != 0.0f) {
        autoFit = false;
        float gx = (io.MousePos.x - canvasPos.x - offsetX) / zoom;
        float gy = (io.MousePos.y - canvasPos.y - offsetY) / zoom;
        zoom = std::clamp(zoom * std::pow(1.2f, io.MouseWheel), MinZoom, MaxZoom);
        offsetX = io.MousePos.x - canvasPos.x - gx * zoom;
        offsetY = io.MousePos.y - canvasPos.y - gy * zoom;
    }

    if (autoFit) {
        zoom = std::clamp(std::min(canvasSize.x / grid.width, canvasSize.y / grid.height) * 0.9f, MinZoom, MaxZoom);
        offsetX = (canvasSize.x - grid.width * zoom) * 0.5f;
        offsetY = (canvasSize.y - grid.height * zoom) * 0.5f;
    }

    ImVec2 origin(canvasPos.x + offsetX, canvasPos.y + offsetY);
    auto toScreen = [&](float gx, float gy) { return ImVec2(origin.x + gx * zoom, origin.y + gy * zoom); };

    Vec2 mouse((io.MousePos.x - origin.x) / zoom, (io.MousePos.y - origin.y) / zoom);
    int tileX = (int)std::floor(mouse.x), tileY = (int)std::floor(mouse.y);
    bool onGrid = grid.inBounds(tileX, tileY);
    Vec2 tileCentre(tileX + 0.5f, tileY + 0.5f);

    bool leftClicked = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    bool leftHeld = active && ImGui::IsMouseDown(ImGuiMouseButton_Left);
    if (!leftHeld) {
        painting = false;
        draggingEnemy = false;
    }

    switch (state.tool) {
    case Tool::Wall:
    case Tool::Floor:
        if (leftHeld && !level.textures.empty()) {
            uint8_t tex = (uint8_t)std::clamp(state.brushTexture, 0, (int)level.textures.size() - 1);
            uint8_t tile = state.tool == Tool::Wall ? Tile::wall(tex) : Tile::open(tex);
            if (!painting) {
                lastPaintX = tileX;
                lastPaintY = tileY;
                painting = true;
            }
            paintLine(grid, lastPaintX, lastPaintY, tileX, tileY, tile);
            lastPaintX = tileX;
            lastPaintY = tileY;
        }
        break;

    case Tool::PlayerStart:
        if (leftHeld && onGrid)
            level.player.pos = tileCentre;
        break;

    case Tool::PlayerEnd:
        if (leftHeld && onGrid) {
            level.playerEndX = tileX;
            level.playerEndY = tileY;
        }
        break;

    case Tool::Enemy:
        if (leftClicked) {
            int pick = -1;
            float best = FLT_MAX;
            for (int i = 0; i < (int)level.enemies.size(); i++) {
                const Billboard& b = level.billboards[level.enemies[i].billboardIndex];
                ImVec2 d = io.MousePos - toScreen(b.pos.x, b.pos.y);
                float distSq = d.x * d.x + d.y * d.y;
                float r = std::max({ billboardRadius(b, zoom), zoom * 0.4f, 10.0f });
                if (distSq <= r * r && distSq < best) {
                    best = distSq;
                    pick = i;
                }
            }
            if (pick < 0 && onGrid && !level.sprites.empty()) {
                int sprite = std::clamp(state.brushSprite, 0, (int)level.sprites.size() - 1);
                pick = level.addEnemy(tileCentre, sprite);
            }
            state.selectedEnemy = pick;
            draggingEnemy = pick >= 0;
            if (draggingEnemy) {
                const Billboard& b = level.billboards[level.enemies[pick].billboardIndex];
                grabX = b.pos.x - mouse.x;
                grabY = b.pos.y - mouse.y;
            }
        }
        if (draggingEnemy && leftHeld) {
            Billboard& b = level.billboards[level.enemies[state.selectedEnemy].billboardIndex];
            b.pos.x = std::clamp(mouse.x + grabX, 0.0f, (float)grid.width);
            b.pos.y = std::clamp(mouse.y + grabY, 0.0f, (float)grid.height);
        }
        break;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(canvasPos, canvasEnd, true);
    dl->AddRectFilled(canvasPos, canvasEnd, BackgroundColor);

    int x0 = std::max(0, (int)std::floor((canvasPos.x - origin.x) / zoom));
    int y0 = std::max(0, (int)std::floor((canvasPos.y - origin.y) / zoom));
    int x1 = std::min(grid.width, (int)std::ceil((canvasEnd.x - origin.x) / zoom));
    int y1 = std::min(grid.height, (int)std::ceil((canvasEnd.y - origin.y) / zoom));

    // One pass per texture, so ImGui batches each texture into a single draw call
    for (int t = 0; t < (int)level.textures.size(); t++) {
        SDL_Texture* preview = t < (int)state.texturePreviews.size() ? state.texturePreviews[t] : nullptr;
        for (int y = y0; y < y1; y++) {
            for (int x = x0; x < x1; x++) {
                uint8_t tile = grid.at(x, y);
                if (Tile::texIndex(tile) != t) continue;
                bool wall = Tile::isWall(tile);
                ImVec2 p0 = toScreen((float)x, (float)y), p1 = toScreen(x + 1.0f, y + 1.0f);
                if (preview) dl->AddImage(textureId(preview), p0, p1, ImVec2(0, 0), ImVec2(1, 1), wall ? IM_COL32_WHITE : FloorTint);
                else         dl->AddRectFilled(p0, p1, wall ? IM_COL32(160, 160, 160, 255) : IM_COL32(60, 60, 66, 255));
            }
        }
    }

    if (zoom >= 6.0f) {
        for (int x = x0; x <= x1; x++)
            dl->AddLine(toScreen((float)x, (float)y0), toScreen((float)x, (float)y1), GridLineColor);
        for (int y = y0; y <= y1; y++)
            dl->AddLine(toScreen((float)x0, (float)y), toScreen((float)x1, (float)y), GridLineColor);
    }
    dl->AddRect(toScreen(0, 0), toScreen((float)grid.width, (float)grid.height), BorderColor);

    {
        ImVec2 p0 = toScreen((float)level.playerEndX, (float)level.playerEndY);
        ImVec2 p1 = toScreen(level.playerEndX + 1.0f, level.playerEndY + 1.0f);
        dl->AddRectFilled(p0, p1, EndFill);
        dl->AddRect(p0, p1, EndColor, 0.0f, 0, 2.0f);
        if (zoom >= 14.0f) {
            ImVec2 textSize = ImGui::CalcTextSize("E");
            dl->AddText((p0 + p1 - textSize) * 0.5f, EndColor, "E");
        }
    }

    std::vector<int> enemyOfBillboard(level.billboards.size(), -1);
    for (int i = 0; i < (int)level.enemies.size(); i++)
        if (level.enemies[i].billboardIndex < level.billboards.size())
            enemyOfBillboard[level.enemies[i].billboardIndex] = i;
    for (int i = 0; i < (int)level.billboards.size(); i++) {
        const Billboard& b = level.billboards[i];
        ImVec2 p = toScreen(b.pos.x, b.pos.y);
        float r = billboardRadius(b, zoom);
        bool isEnemy = enemyOfBillboard[i] >= 0;
        dl->AddCircleFilled(p, r, isEnemy ? EnemyColor : BillboardColor);
        if (isEnemy && enemyOfBillboard[i] == state.selectedEnemy) {
            dl->AddCircle(p, r + 3.0f, SelectedColor, 0, 2.0f);
            dl->AddCircle(p, level.enemies[state.selectedEnemy].viewDistance * zoom, ViewRangeColor, 0, 1.5f);
        }
    }

    {
        ImVec2 p = toScreen(level.player.pos.x, level.player.pos.y);
        Vec2 dir = level.player.dir();
        float r = std::max(zoom * 0.3f, 4.0f);
        dl->AddLine(p, p + ImVec2(dir.x, dir.y) * std::max(zoom * 0.7f, 10.0f), StartColor, 2.0f);
        dl->AddCircleFilled(p, r, StartColor);
    }

    if (hovered && onGrid)
        dl->AddRect(toScreen((float)tileX, (float)tileY), toScreen(tileX + 1.0f, tileY + 1.0f), HoverColor, 0.0f, 0, 2.0f);

    char info[64];
    std::snprintf(info, sizeof(info), "%dx%d", grid.width, grid.height);
    if (hovered && onGrid)
        std::snprintf(info, sizeof(info), "%dx%d   tile %d, %d", grid.width, grid.height, tileX, tileY);
    dl->AddText(canvasPos + ImVec2(8, 6), IM_COL32(220, 220, 220, 255), info);

    dl->PopClipRect();
    ImGui::End();
}
