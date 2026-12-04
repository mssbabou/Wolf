#pragma once
#include "EditorState.h"

class GridView {
public:
    void fitOnNextDraw() { autoFit = true; }

    void draw(EditorState& state);

private:
    float zoom = 32.0f;
    float offsetX = 0, offsetY = 0;
    bool autoFit = true;

    bool painting = false;
    int lastPaintX = 0, lastPaintY = 0;
    bool draggingEnemy = false;
    float grabX = 0, grabY = 0;
};
