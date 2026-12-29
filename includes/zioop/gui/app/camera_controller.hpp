#pragma once

#include <raylib.h>

#include "zioop/gui/snapshot.hpp"


namespace gui::app {
    class CameraController {
    public:
        void update(float deltaTime, float wheel, std::optional<Vector3> focus = {});

        void beginFollow(Vector3 focus);

        void centerOn(const MatrixSnapshot &matrix);

        // Flies from the void to the usual place. Any key or click makes it quicker.
        void arrive(const MatrixSnapshot &matrix);

        [[nodiscard]] const Camera3D &camera() const {
            return m_camera;
        }

    private:
        void playArrival(float deltaTime);

        // Above the clouds and around the island.
        void keepNear();

        Camera3D m_camera{
            .position = {10.0f, 10.0f, 10.0f},
            .up = {0.0f, 1.0f, 0.0f},
            .fovy = 60.0f,
            .projection = CAMERA_PERSPECTIVE
        };

        static constexpr float ArrivalTime = 6.5f;

        Camera3D m_home{m_camera}; // The usual place.
        float m_span{12.0f};       // Size of the board.
        float m_arrival{ArrivalTime};
        bool m_hurried{false};
    };
}
