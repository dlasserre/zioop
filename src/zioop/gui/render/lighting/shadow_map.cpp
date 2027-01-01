#include "zioop/gui/render/lighting/shadow_map.hpp"

#include <raymath.h>
#include <rlgl.h>

import std;

namespace gui::render {
    namespace {
        RenderTexture2D loadShadowMap(const int size) {
            RenderTexture2D target{};
            target.id = rlLoadFramebuffer();
            target.texture.width = size;
            target.texture.height = size;

            if (target.id == 0) {
                throw std::runtime_error("Unable to create shadow map framebuffer");
            }

            rlEnableFramebuffer(target.id);
            target.depth.id = rlLoadTextureDepth(size, size, false);
            target.depth.width = size;
            target.depth.height = size;
            target.depth.format = 19;
            target.depth.mipmaps = 1;
            rlFramebufferAttach(target.id, target.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
            const bool complete = rlFramebufferComplete(target.id);
            rlDisableFramebuffer();

            if (!complete) {
                throw std::runtime_error("Shadow map framebuffer is incomplete");
            }
            return target;
        }
    }

    ShadowMap::ShadowMap() : m_target(loadShadowMap(Resolution)) {
    }

    ShadowMap::~ShadowMap() {
        rlUnloadFramebuffer(m_target.id);
        rlUnloadTexture(m_target.depth.id);
    }

    void ShadowMap::begin(const Vector3 center, const float radius, const Vector3 lightDirection) {
        const Camera3D lightCamera{
            .position = Vector3Add(center, Vector3Scale(lightDirection, 60.0f)),
            .target = center,
            .up = std::abs(lightDirection.y) > 0.99f ? Vector3{0.0f, 0.0f, 1.0f} : Vector3{0.0f, 1.0f, 0.0f},
            .fovy = radius * 2.0f,
            .projection = CAMERA_ORTHOGRAPHIC
        };

        BeginTextureMode(m_target);
        ClearBackground(WHITE);
        rlSetClipPlanes(1.0, 140.0);
        BeginMode3D(lightCamera);
        m_viewProjection = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
    }

    void ShadowMap::end() {
        EndMode3D();
        EndTextureMode();
        rlSetClipPlanes(RL_CULL_DISTANCE_NEAR, RL_CULL_DISTANCE_FAR);
    }
}
