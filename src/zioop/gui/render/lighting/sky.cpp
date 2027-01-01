#include "zioop/gui/render/lighting/sky.hpp"

#include <raymath.h>

#include "zioop/gui/render/lighting/shader_loader.hpp"

import std;

namespace gui::render {
    Sky::Sky() : m_shader(LoadShaderFiles(nullptr, "sky.fs")) {
        m_resolutionLoc = GetShaderLocation(m_shader, "resolution");
        m_forwardLoc = GetShaderLocation(m_shader, "cameraForward");
        m_rightLoc = GetShaderLocation(m_shader, "cameraRight");
        m_upLoc = GetShaderLocation(m_shader, "cameraUp");
        m_tanHalfFovLoc = GetShaderLocation(m_shader, "tanHalfFov");
        m_sunDirectionLoc = GetShaderLocation(m_shader, "sunDirection");
        m_sunColorLoc = GetShaderLocation(m_shader, "sunColor");
        m_zenithLoc = GetShaderLocation(m_shader, "zenithColor");
        m_horizonLoc = GetShaderLocation(m_shader, "horizonColor");
        m_nightLoc = GetShaderLocation(m_shader, "night");
        m_timeLoc = GetShaderLocation(m_shader, "time");
        m_cameraLoc = GetShaderLocation(m_shader, "cameraPosition");
        m_keyDirectionLoc = GetShaderLocation(m_shader, "keyDirection");
        m_keyColorLoc = GetShaderLocation(m_shader, "keyColor");
        m_cloudAmbientLoc = GetShaderLocation(m_shader, "skyAmbient");
    }

    Sky::~Sky() {
        UnloadShader(m_shader);
    }

    void Sky::draw(const world::DayCycle::Environment &environment, const Camera3D &camera, const float time) const {
        const Vector3 forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
        const Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, camera.up));
        const Vector3 up = Vector3CrossProduct(right, forward);
        const Vector2 resolution{static_cast<float>(GetRenderWidth()), static_cast<float>(GetRenderHeight())};
        const float tanHalfFov = std::tan(camera.fovy * DEG2RAD * 0.5f);

        SetShaderValue(m_shader, m_resolutionLoc, &resolution, SHADER_UNIFORM_VEC2);
        SetVector(m_shader, m_forwardLoc, forward);
        SetVector(m_shader, m_rightLoc, right);
        SetVector(m_shader, m_upLoc, up);
        SetFloat(m_shader, m_tanHalfFovLoc, tanHalfFov);
        SetVector(m_shader, m_sunDirectionLoc, environment.sunDirection);
        SetVector(m_shader, m_sunColorLoc, environment.sunColor);
        SetVector(m_shader, m_zenithLoc, environment.zenithColor);
        SetVector(m_shader, m_horizonLoc, environment.horizonColor);
        SetFloat(m_shader, m_nightLoc, environment.night);
        SetFloat(m_shader, m_timeLoc, time);
        SetVector(m_shader, m_cameraLoc, camera.position);
        SetVector(m_shader, m_keyDirectionLoc, environment.keyDirection);
        SetVector(m_shader, m_keyColorLoc, environment.keyColor);
        SetVector(m_shader, m_cloudAmbientLoc, environment.skyAmbient);

        BeginShaderMode(m_shader);
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), WHITE);
        EndShaderMode();
    }
}
