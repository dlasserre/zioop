#include "zioop/gui/audio/listener.hpp"

#include <raymath.h>

import std;

namespace gui::audio {
    Heard Hear(const Camera3D &ears, const Vector3 place) {
        const Vector3 forward = Vector3Subtract(ears.target, ears.position);
        const Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, ears.up));
        const Vector3 way = Vector3Subtract(place, ears.position);
        const float distance = Vector3Length(way);
        return {distance, distance > 0.0f ? 0.6f * Vector3DotProduct(way, right) / distance : 0.0f};
    }

    float RaylibPan(const float pan) {
        return 0.5f - 0.5f * pan;
    }
}
