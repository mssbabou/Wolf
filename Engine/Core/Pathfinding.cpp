#include "Pathfinding.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <queue>

std::vector<Vec2> findPath(const Grid& grid, int startX, int startY, int goalX, int goalY) {
    if (!grid.inBounds(startX, startY) || !grid.inBounds(goalX, goalY) || grid.filled(goalX, goalY))
        return {};
    if (startX == goalX && startY == goalY)
        return {};

    constexpr float Diagonal = 1.41421356f;
    auto open = [&](int x, int y) { return grid.inBounds(x, y) && !grid.filled(x, y); };
    auto index = [&](int x, int y) { return y * grid.width + x; };
    auto heuristic = [&](int x, int y) {
        float dx = static_cast<float>(std::abs(x - goalX)), dy = static_cast<float>(std::abs(y - goalY));
        return std::max(dx, dy) + (Diagonal - 1.0f) * std::min(dx, dy);
    };

    struct Node {
        float f;
        int i;
        bool operator>(const Node& o) const { return f > o.f; }
    };
    std::priority_queue<Node, std::vector<Node>, std::greater<Node>> frontier;
    std::vector<float> cost(grid.tiles.size(), INFINITY);
    std::vector<int> cameFrom(grid.tiles.size(), -1);

    const int start = index(startX, startY), goal = index(goalX, goalY);
    cost[start] = 0.0f;
    frontier.push({ heuristic(startX, startY), start });

    while (!frontier.empty()) {
        Node node = frontier.top();
        frontier.pop();
        if (node.i == goal) break;

        int x = node.i % grid.width, y = node.i / grid.width;
        if (node.f > cost[node.i] + heuristic(x, y) + 1e-4f) continue;

        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                if (dx == 0 && dy == 0) continue;
                int nx = x + dx, ny = y + dy;
                if (!open(nx, ny)) continue;
                if (dx != 0 && dy != 0 && (!open(x + dx, y) || !open(x, y + dy))) continue;

                float newCost = cost[node.i] + (dx != 0 && dy != 0 ? Diagonal : 1.0f);
                int next = index(nx, ny);
                if (newCost < cost[next]) {
                    cost[next] = newCost;
                    cameFrom[next] = node.i;
                    frontier.push({ newCost + heuristic(nx, ny), next });
                }
            }
        }
    }

    std::vector<Vec2> path;
    if (cameFrom[goal] == -1) return path;
    for (int i = goal; i != start; i = cameFrom[i])
        path.push_back(Vec2{ i % grid.width + 0.5f, i / grid.width + 0.5f });
    return path;
}

bool lineOfSight(const Grid& grid, Vec2 from, Vec2 to) {
    Vec2 d = to - from;
    float dist = d.magnitude();
    if (dist < 1e-4f) return true;
    auto hit = raycastGrid(from, d / dist, grid, dist);
    return !hit || hit->d >= dist;
}
