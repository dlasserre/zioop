#include "zioop/gui/app/camera_controller.hpp"

#include <rcamera.h>

import std;


namespace gui::app {
    void CameraController::update(const float deltaTime) {
        constexpr float speed = 4.0f;
        constexpr float sensitivity = 0.12f;

        const float boost = IsKeyDown(KEY_LEFT_SHIFT) ? 2.5f : 1.0f;
        const float step = speed * boost * deltaTime;

        const auto axis = [](const int positive, const int alternatePositive, const int negative, const int alternateNegative) {
            return static_cast<float>(IsKeyDown(positive) || IsKeyDown(alternatePositive))
                   - static_cast<float>(IsKeyDown(negative) || IsKeyDown(alternateNegative));
        };

        const Vector3 movement{
            axis(KEY_W, KEY_UP, KEY_S, KEY_DOWN) * step + GetMouseWheelMove() * 0.6f,
            axis(KEY_D, KEY_RIGHT, KEY_A, KEY_LEFT) * step,
            axis(KEY_SPACE, KEY_PAGE_UP, KEY_LEFT_CONTROL, KEY_PAGE_DOWN) * step
        };
        const Vector2 mouse = GetMouseDelta();
        CameraYaw(&m_camera, -mouse.x * sensitivity * DEG2RAD, false);
        CameraPitch(&m_camera, -mouse.y * sensitivity * DEG2RAD, true, false, false);
        CameraMoveForward(&m_camera, movement.x, false);
        CameraMoveRight(&m_camera, movement.y, false);
        CameraMoveUp(&m_camera, movement.z);
    }

    void CameraController::centerOn(const MatrixSnapshot &matrix) {
        const float span = static_cast<float>(std::max(matrix.width, matrix.height)) * zioop::CELL_SIZE;
        m_camera.target = {
            static_cast<float>(matrix.width - 1) * zioop::CELL_SIZE / 2.0f, 0.0f,
            static_cast<float>(matrix.height - 1) * zioop::CELL_SIZE / 2.0f
        };
        const float distance = std::max(span, 4.0f);
        m_camera.position = {
            m_camera.target.x + distance * 0.85f, distance,
            m_camera.target.z + distance * 0.85f
        };
    }
}
