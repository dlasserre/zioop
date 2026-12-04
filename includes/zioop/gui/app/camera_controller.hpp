#pragma once

#include <raylib.h>

#include "zioop/gui/snapshot.hpp"


namespace gui::app {
    class CameraController {
    public:
        void update(float deltaTime);

        void centerOn(const MatrixSnapshot &matrix);

        [[nodiscard]] const Camera3D &camera() const {
            return m_camera;
        }

    private:
        Camera3D m_camera{
            .position = {10.0f, 10.0f, 10.0f},
            .up = {0.0f, 1.0f, 0.0f},
            .fovy = 60.0f,
            .projection = CAMERA_PERSPECTIVE
        };
    };
}
