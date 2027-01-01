#pragma once

#include <raylib.h>

#include "zioop/gui/scene/snapshot.hpp"


namespace gui::app {
    class CameraController {
    public:
        void update(float deltaTime, float wheel, std::optional<Vector3> focus = {});

        void beginFollow(Vector3 focus);

        void centerOn(const scene::MatrixSnapshot &matrix);

        void arrive(const scene::MatrixSnapshot &matrix);

        [[nodiscard]] const Camera3D &camera() const {
            return m_camera;
        }

    private:
        void playArrival(float deltaTime);

        void keepNear();

        Camera3D m_camera{
            .position = {10.0f, 10.0f, 10.0f},
            .up = {0.0f, 1.0f, 0.0f},
            .fovy = 60.0f,
            .projection = CAMERA_PERSPECTIVE
        };

        static constexpr float ArrivalTime = 6.5f;

        Camera3D m_home{m_camera};
        float m_span{12.0f};
        float m_arrival{ArrivalTime};
        bool m_hurried{false};
    };
}
