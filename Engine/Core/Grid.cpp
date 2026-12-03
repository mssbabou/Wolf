#include "Grid.h"

#include <cmath>

std::optional<GridHit> raycastGrid(Vec2 origin, Vec2 direction, const Grid& g, float maxDist) {
    int cx = (int)std::floor(origin.x), cy = (int)std::floor(origin.y);
    int stepX = direction.x > 0 ? 1 : -1;
    int stepY = direction.y > 0 ? 1 : -1;

    float tDeltaX = direction.x != 0 ? std::abs(1 / direction.x) : INFINITY;
    float tDeltaY = direction.y != 0 ? std::abs(1 / direction.y) : INFINITY;

    float tMaxX = (direction.x > 0 ? (cx + 1 - origin.x) : (origin.x - cx)) * tDeltaX;
    float tMaxY = (direction.y > 0 ? (cy + 1 - origin.y) : (origin.y - cy)) * tDeltaY;

    float d = 0;
    while (d <= maxDist) {
        bool vertical;
        if (tMaxX < tMaxY) { cx += stepX; d = tMaxX; tMaxX += tDeltaX; vertical = true; }
        else { cy += stepY; d = tMaxY; tMaxY += tDeltaY; vertical = false; }

        if (!g.inBounds(cx, cy)) return std::nullopt;
        if (g.filled(cx, cy)) {
            Vec2 p = origin + direction * d;
            float t = vertical ? p.y - std::floor(p.y) : p.x - std::floor(p.x);
            if ((vertical && stepX < 0) || (!vertical && stepY > 0)) t = 1.0f - t;
            return GridHit{ cx, cy, d, vertical, t };
        }
    }
    return std::nullopt;
}
