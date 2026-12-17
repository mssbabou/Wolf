#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "Billboard.h"
#include "Grid.h"
#include "Level.h"
#include "MathUtils.h"
#include "Player.h"
#include "Texture.h"

constexpr int screenWidth = 1280;
constexpr int screenHeight = 720;

class Renderer {
public:
    float horizontalFOV = 80.0f;
    float fogDensity = 0.3f;
    float fogColor[3] = { 0.0f, 0.0f, 0.0f };

    Renderer();

    void apply(const ViewSettings& settings) {
        horizontalFOV = settings.horizontalFOV;
        fogDensity = settings.fogDensity;
        for (int i = 0; i < 3; i++) fogColor[i] = settings.fogColor[i];
        bakeShading();
    }

    void bakeShading();
    void render(const Player& player, const Grid& grid, const std::vector<Billboard>& billboards,
                const TextureArray& textures, const std::vector<Texture>& sprites, int exitX = -1, int exitY = -1);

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

    Color applyFog(Color c, float shade) const {
        float fogAmount = (1.0f - shade) * 255.0f;
        auto mix = [&](uint8_t channel, float fog) {
            float v = channel * shade + fog * fogAmount;
            return uint8_t(v < 0 ? 0 : v > 255 ? 255 : v);
        };
        return { mix(c.r, fogColor[0]), mix(c.g, fogColor[1]), mix(c.b, fogColor[2]), c.a };
    }

    void drawFloor(const View& view, const Grid& grid, const TextureArray& textures, int exitX, int exitY);
    void drawWalls(const View& view, const Grid& grid, const TextureArray& textures);
    void drawBillboards(const View& view, const std::vector<Billboard>& billboards, const std::vector<Texture>& sprites);

    std::vector<uint32_t> pixelBuffer;
    std::vector<uint32_t> ceilingBuffer;
    std::vector<float> planeShade;
    std::array<float, screenWidth> zBuffer;
};
