#include "zioop/gui/render/placement.hpp"

#include <raymath.h>


namespace gui::render {
    Matrix PlacementTransform(const Vector3 position, const float rotationDegrees, const float scale) {
        return MatrixMultiply(
            MatrixMultiply(MatrixScale(scale, scale, scale), MatrixRotateY(rotationDegrees * DEG2RAD)),
            MatrixTranslate(position.x, position.y, position.z)
        );
    }
}
