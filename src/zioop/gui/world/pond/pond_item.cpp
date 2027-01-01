#include "zioop/gui/world/pond/pond_item.hpp"

#include <raymath.h>

import std;

namespace gui::world {
    Matrix PlacedPondItem::transform() const {
        return MatrixMultiply(MatrixMultiply(MatrixScale(scale, scale, scale), MatrixRotateY(angle)),
                              MatrixTranslate(position.x, position.y, position.z));
    }
}
