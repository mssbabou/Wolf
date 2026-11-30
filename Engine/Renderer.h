#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "Billboard.h"
#include "Grid.h"
#include "MathUtils.h"
#include "Player.h"
#include "Texture.h"

constexpr int screenWidth = 1280;
constexpr int screenHeight = 720;

class Renderer {
public:
    float horizontalFOV = 80.0f;
    float fogDensity = 0.3f;

    Renderer();

    void bakeShading();
    void render(const Player& player, const Grid& grid, const std::vector<Billboard>& billboards, const TextureArray& textures);

    const uint32_t* pixels() const { return pixelBuffer.data(); }

private:
    static constexpr int horizonRow = screenHeight / 2;

    struct View {
        Vec2 pos, forward, right;
        float rotation;
        float halfFovTan;
        float focal;
    };

    float distanceShade(float d) const { return std::exp(-d * fogDensity); }

    void drawFloor(const View& view, const Grid& grid, const TextureArray& textures);
    void drawWalls(const View& view, const Grid& grid, const TextureArray& textures);
    void drawBillboards(const View& view, const std::vector<Billboard>& billboards, const TextureArray& textures);

    std::vector<uint32_t> pixelBuffer;
    std::vector<uint32_t> ceilingBuffer;
    std::vector<float> planeShade;
    std::array<float, screenWidth> zBuffer;
};
