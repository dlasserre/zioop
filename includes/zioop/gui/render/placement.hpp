#pragma once

#include <raylib.h>


namespace gui::render {
    [[nodiscard]] Matrix PlacementTransform(Vector3 position, float rotationDegrees, float scale);
}
