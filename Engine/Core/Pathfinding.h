#pragma once
#include <vector>

#include "Grid.h"
#include "MathUtils.h"

std::vector<Vec2> findPath(const Grid& grid, int startX, int startY, int goalX, int goalY);

bool lineOfSight(const Grid& grid, Vec2 from, Vec2 to);
