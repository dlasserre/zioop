#include "zioop/gui/app/camera_controller.hpp"

#include <rcamera.h>
#include <raymath.h>

import std;


namespace gui::app {
    namespace {
        bool touched() {
            for (int key = KEY_SPACE; key <= KEY_KB_MENU; ++key) {
                if (IsKeyDown(key)) {
                    return true;
                }
            }
            return IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || GetMouseWheelMove() != 0.0f;
        }
    }

    void CameraController::update(const float deltaTime, const float wheel, const std::optional<Vector3> focus) {
        if (m_arrival < ArrivalTime) {
            playArrival(deltaTime);
            return;
        }

        constexpr float speed = 4.0f;
        constexpr float sensitivity = 0.12f;

        const float boost = IsKeyDown(KEY_LEFT_SHIFT) ? 2.5f : 1.0f;
        const float step = speed * boost * deltaTime;

        const auto axis = [](const int positive, const int alternatePositive, const int negative, const int alternateNegative) {
            return static_cast<float>(IsKeyDown(positive) || IsKeyDown(alternatePositive))
                   - static_cast<float>(IsKeyDown(negative) || IsKeyDown(alternateNegative));
        };

        const Vector3 movement{
            axis(KEY_W, KEY_UP, KEY_S, KEY_DOWN) * step + wheel * 0.6f,
            axis(KEY_D, KEY_RIGHT, KEY_A, KEY_LEFT) * step,
            axis(KEY_SPACE, KEY_PAGE_UP, KEY_LEFT_CONTROL, KEY_PAGE_DOWN) * step
        };
        const bool dragging = IsMouseButtonDown(MOUSE_BUTTON_RIGHT) && IsWindowFocused();
        if (dragging && !IsCursorHidden()) {
            DisableCursor();
        } else if (!dragging && IsCursorHidden()) {
            EnableCursor();
        } else if (dragging) {
            const Vector2 mouse = GetMouseDelta();
            CameraYaw(&m_camera, -mouse.x * sensitivity * DEG2RAD, focus.has_value());
            CameraPitch(&m_camera, -mouse.y * sensitivity * DEG2RAD, true, false, focus.has_value());
        }

        if (focus) {
            const float blend = 1.0f - std::exp(-8.0f * deltaTime);
            const Vector3 shift = Vector3Scale(Vector3Subtract(*focus, m_camera.target), blend);
            m_camera.position = Vector3Add(m_camera.position, shift);
            m_camera.target = Vector3Add(m_camera.target, shift);
            const float zoom = -wheel * 0.6f;
            if (zoom != 0.0f) {
                CameraMoveToTarget(&m_camera, std::max(zoom, 0.6f - Vector3Distance(m_camera.position, m_camera.target)));
            }
            return;
        }
        CameraMoveForward(&m_camera, movement.x, false);
        CameraMoveRight(&m_camera, movement.y, false);
        CameraMoveUp(&m_camera, movement.z);
        keepNear();
    }

    void CameraController::keepNear() {
        constexpr float lowest = -8.0f;
        const float farthest = m_span * 1.5f + 40.0f;

        const Vector3 away = Vector3ClampValue(Vector3Subtract(m_camera.position, m_home.target), 0.0f, farthest);
        Vector3 allowed = Vector3Add(m_home.target, away);
        allowed.y = std::max(allowed.y, lowest);

        const Vector3 shift = Vector3Subtract(allowed, m_camera.position);
        m_camera.position = allowed;
        m_camera.target = Vector3Add(m_camera.target, shift);
    }

    void CameraController::arrive(const MatrixSnapshot &matrix) {
        centerOn(matrix);
        m_arrival = -0.8f; // The loading screen still hides the game.
        m_hurried = false;
        playArrival(0.0f);
    }

    void CameraController::playArrival(const float deltaTime) {
        m_hurried = m_hurried || (m_arrival > 0.0f && touched());
        m_arrival += std::min(deltaTime, 0.05f) * (m_hurried ? 6.0f : 1.0f); // The first frames are slow.

        const float x = Clamp(m_arrival / ArrivalTime, 0.0f, 1.0f);
        const float t = x * x * (3.0f - 2.0f * x);

        // Turns around the island and comes closer.
        const Vector3 last = Vector3Subtract(m_home.position, m_home.target);
        const float angle = std::atan2(last.z, last.x) + Lerp(75.0f * DEG2RAD, 0.0f, t);
        const float distance = Lerp(m_span * 0.7f + 30.0f, std::hypot(last.x, last.z), t);
        const float height = Lerp(m_span * 0.35f + 3.0f, last.y, t);

        m_camera.position = {
            m_home.target.x + distance * std::cos(angle), m_home.target.y + height,
            m_home.target.z + distance * std::sin(angle)
        };
        m_camera.target = m_home.target;
        m_camera.target.y -= m_span * 0.2f * (1.0f - t);
    }

    void CameraController::beginFollow(const Vector3 focus) {
        const auto forward = Vector3Normalize(Vector3Subtract(m_camera.target, m_camera.position));
        const float distance = std::max(0.6f, Vector3DotProduct(Vector3Subtract(focus, m_camera.position), forward));
        m_camera.target = Vector3Add(m_camera.position, Vector3Scale(forward, distance));
        m_arrival = ArrivalTime;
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
        m_home = m_camera;
        m_span = distance;
        m_arrival = ArrivalTime;
    }
}
