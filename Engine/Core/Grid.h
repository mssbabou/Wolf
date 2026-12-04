#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

#include "MathUtils.h"

namespace Tile {
    constexpr uint8_t WallBit = 0x80;
    constexpr uint8_t TexMask = 0x7F;

    constexpr uint8_t wall(uint8_t tex) { return WallBit | (tex & TexMask); }
    constexpr uint8_t open(uint8_t tex) { return tex & TexMask; }

    constexpr bool    isWall(uint8_t t)   { return (t & WallBit) != 0; }
    constexpr uint8_t texIndex(uint8_t t) { return t & TexMask; }
}

constexpr int MaxGridSize = 1024;

struct Grid {
    int width = 0, height = 0;
    std::vector<uint8_t> tiles;

    Grid(int w, int h) : width(w), height(h), tiles(w * h, Tile::open(0)) {}

    bool inBounds(int x, int y) const {
        return x >= 0 && y >= 0 && x < width && y < height;
    }

    uint8_t& at(int x, int y) { return tiles[y * width + x]; }
    uint8_t  at(int x, int y) const { return tiles[y * width + x]; }

    bool    filled(int x, int y) const { return Tile::isWall(at(x, y)); }
    uint8_t tex(int x, int y)    const { return Tile::texIndex(at(x, y)); }

    void resize(int w, int h) {
        Grid resized(w, h);
        for (int y = 0; y < std::min(h, height); y++)
            for (int x = 0; x < std::min(w, width); x++)
                resized.at(x, y) = at(x, y);
        *this = std::move(resized);
    }

    void removeTexture(uint8_t index) {
        for (uint8_t& t : tiles) {
            uint8_t tex = Tile::texIndex(t);
            if (tex == index) tex = 0;
            else if (tex > index) tex--;
            t = (t & Tile::WallBit) | tex;
        }
    }
};

struct GridHit { int cx, cy; float d; bool hitVerticalWall; float t; };

std::optional<GridHit> raycastGrid(Vec2 origin, Vec2 direction, const Grid& g, float maxDist);
