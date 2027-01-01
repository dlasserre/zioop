#pragma once

#include <raylib.h>


namespace gui::render {
    [[nodiscard]] Matrix placementTransform(Vector3 position, float rotationDegrees, float scale);
}
