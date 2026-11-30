#include "Renderer.h"

#include <algorithm>
#include <cstring>

Renderer::Renderer()
    : pixelBuffer(screenWidth * screenHeight),
      ceilingBuffer(horizonRow * screenWidth),
      planeShade(horizonRow * screenWidth) {
    bakeShading();
}

void Renderer::bakeShading() {
    float halfFovTan = std::tan(degToRad(horizontalFOV / 2));
    float focal = (screenWidth / 2.0f) / halfFovTan;

    for (int k = 0; k < horizonRow; k++) {
        float rowDist = (0.5f * focal) / (k + 0.5f);
        for (int c = 0; c < screenWidth; c++) {
            float screenX = 2.0f * (c + 0.5f) / screenWidth - 1.0f;
            float dist = rowDist * std::sqrt(1.0f + (screenX * halfFovTan) * (screenX * halfFovTan));
            planeShade[k * screenWidth + c] = distanceShade(dist);
        }
    }

    for (int y = 0; y < horizonRow; y++) {
        int k = horizonRow - 1 - y;
        for (int c = 0; c < screenWidth; c++) {
            float shade = planeShade[k * screenWidth + c];
            uint8_t r = (uint8_t)(60 * shade);
            uint8_t g = (uint8_t)(60 * shade);
            uint8_t b = (uint8_t)(70 * shade);
            ceilingBuffer[y * screenWidth + c] = (r << 16) | (g << 8) | b;
        }
    }
}

void Renderer::render(const Player& player, const Grid& grid, const std::vector<Billboard>& billboards, const TextureArray& textures) {
    View view;
    view.pos = player.pos;
    view.rotation = player.rotation;
    view.forward = player.dir();
    view.right = Vec2{ -view.forward.y, view.forward.x };
    view.halfFovTan = std::tan(degToRad(horizontalFOV / 2));
    view.focal = (screenWidth / 2.0f) / view.halfFovTan;

    std::memcpy(pixelBuffer.data(), ceilingBuffer.data(), ceilingBuffer.size() * sizeof(uint32_t));

    drawFloor(view, grid, textures);
    drawWalls(view, grid, textures);
    drawBillboards(view, billboards, textures);
}

void Renderer::drawFloor(const View& view, const Grid& grid, const TextureArray& textures) {
    Vec2 rayLeft = view.forward - view.right * view.halfFovTan;

    for (int y = horizonRow; y < screenHeight; y++) {
        float rowDist = (0.5f * view.focal) / ((y + 0.5f) - horizonRow);
        Vec2 step = view.right * (2.0f * view.halfFovTan / screenWidth) * rowDist;
        Vec2 world = view.pos + rayLeft * rowDist + step * 0.5f;
        uint32_t* row = pixelBuffer.data() + y * screenWidth;
        const float* shadeRow = planeShade.data() + (y - horizonRow) * screenWidth;

        for (int c = 0; c < screenWidth; c++) {
            int cx = (int)std::floor(world.x), cy = (int)std::floor(world.y);
            const Texture& floorTex = textures[grid.inBounds(cx, cy) ? grid.tex(cx, cy) : 0];
            row[c] = (floorTex.sample(world.x, world.y) * shadeRow[c]).packed();
            world += step;
        }
    }
}

void Renderer::drawWalls(const View& view, const Grid& grid, const TextureArray& textures) {
    std::fill(zBuffer.begin(), zBuffer.end(), INFINITY);

    for (int c = 0; c < screenWidth; c++) {
        float screenX = 2.0f * (c + 0.5f) / screenWidth - 1.0f;
        float angle = view.rotation + radToDeg(std::atan(screenX * view.halfFovTan));
        Vec2 direction = Vec2::fromAngle(degToRad(angle));

        auto hit = raycastGrid(view.pos, direction, grid, 50.0f);
        if (!hit) continue;

        float perpDist = hit->d * std::cos(degToRad(angle - view.rotation));
        zBuffer[c] = perpDist;
        int sizePixels = static_cast<int>(view.focal / perpDist);
        float sizePixelsFloat = static_cast<float>(sizePixels);
        float distanceFalloff = distanceShade(hit->d);
        int start = (screenHeight - sizePixels) / 2;
        int pBegin = std::max(0, -start);
        int pEnd = std::min(sizePixels, screenHeight - start);
        const Texture& texture = textures[grid.tex(hit->cx, hit->cy)];

        for (int p = pBegin; p < pEnd; p++) {
            int y = start + p;
            Vec2 texel{ hit->t, static_cast<float>(p) / sizePixelsFloat };
            Color textureColorSample = texture.sample(texel.x, texel.y) * distanceFalloff;
            pixelBuffer[y * screenWidth + c] = textureColorSample.packed();
        }
    }
}

void Renderer::drawBillboards(const View& view, const std::vector<Billboard>& billboards, const TextureArray& textures) {
    struct VisibleBillboard { const Billboard* b; float depth; float side; float dist; };
    std::vector<VisibleBillboard> visible;
    for (const Billboard& b : billboards) {
        Vec2 d = b.pos - view.pos;
        float depth = d.dot(view.forward);
        if (depth > 0.01f)
            visible.push_back({ &b, depth, d.dot(view.right), d.magnitude() });
    }
    std::sort(visible.begin(), visible.end(),
        [](const VisibleBillboard& a, const VisibleBillboard& b) { return a.depth > b.depth; });

    for (const VisibleBillboard& vb : visible) {
        const Texture& tex = textures[vb.b->tex];
        float unitPixels = view.focal / vb.depth;
        float wPix = vb.b->width * unitPixels;
        float hPix = wPix * (static_cast<float>(tex.height) / tex.width);
        float centerX = (screenWidth / 2.0f) + (vb.side / vb.depth) * view.focal;
        float floorY = horizonRow + 0.5f * unitPixels;
        float left = centerX - wPix / 2;
        float top = floorY - hPix;
        float shade = distanceShade(vb.dist);

        int c0 = std::max(0, (int)std::floor(left));
        int c1 = std::min(screenWidth, (int)std::ceil(left + wPix));
        int y0 = std::max(0, (int)std::floor(top));
        int y1 = std::min(screenHeight, (int)std::ceil(top + hPix));

        for (int c = c0; c < c1; c++) {
            if (vb.depth >= zBuffer[c]) continue;
            float u = (c + 0.5f - left) / wPix;
            if (u < 0.0f || u >= 1.0f) continue;

            for (int y = y0; y < y1; y++) {
                float v = (y + 0.5f - top) / hPix;
                if (v < 0.0f || v >= 1.0f) continue;
                Color col = tex.sampleClamped(u, v);
                if (col.a < 128) continue;
                pixelBuffer[y * screenWidth + c] = (col * shade).packed();
            }
        }
    }
}
