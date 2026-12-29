#include "zioop/gui/grass.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/assets.hpp"

import std;


namespace gui {
    namespace {
        constexpr int MAX_SEGMENTS = 8;

        // Close blades are smooth curves; far ones need only a few triangles.
        int segmentsAt(const float distance) {
            return distance < 2.0f ? MAX_SEGMENTS : distance < 5.0f ? 5 : distance < 9.0f ? 4 : distance < 18.0f ? 3 : 2;
        }

        // Share of the blades that is still drawn at this distance.
        float densityAt(const float distance) {
            return Clamp(1.1f - (distance - 5.0f) / 24.0f, 0.25f, 1.0f);
        }

        // Tells which patches are in the picture, so that the others cost nothing.
        class View {
        public:
            explicit View(const Camera3D &camera)
                : m_position(camera.position),
                  m_forward(Vector3Normalize(Vector3Subtract(camera.target, camera.position))),
                  m_right(Vector3Normalize(Vector3CrossProduct(m_forward, camera.up))),
                  m_up(Vector3CrossProduct(m_right, m_forward)),
                  m_slopeY(std::tan(camera.fovy * DEG2RAD * 0.5f)),
                  m_slopeX(m_slopeY * static_cast<float>(GetRenderWidth()) / static_cast<float>(std::max(GetRenderHeight(), 1))),
                  m_reachY(std::sqrt(1.0f + m_slopeY * m_slopeY)),
                  m_reachX(std::sqrt(1.0f + m_slopeX * m_slopeX)) {
            }

            [[nodiscard]] bool contains(const Vector3 center, const float radius) const {
                const Vector3 toCenter = Vector3Subtract(center, m_position);
                const float depth = Vector3DotProduct(toCenter, m_forward);
                return depth > -radius
                       && std::abs(Vector3DotProduct(toCenter, m_right)) < depth * m_slopeX + radius * m_reachX
                       && std::abs(Vector3DotProduct(toCenter, m_up)) < depth * m_slopeY + radius * m_reachY;
            }

            // Size of one pixel, one meter away from the camera.
            [[nodiscard]] float pixelSize() const {
                return 2.0f * m_slopeY / static_cast<float>(std::max(GetRenderHeight(), 1));
            }

        private:
            Vector3 m_position;
            Vector3 m_forward;
            Vector3 m_right;
            Vector3 m_up;
            float m_slopeY;
            float m_slopeX;
            float m_reachY;
            float m_reachX;
        };
    }

    void Grass::load() {
        const std::string shared = "#version 330\n" + readText("shaders/marks.glsl");
        m_shader = LoadShaderFromMemory((shared + readText("shaders/grass.vs")).c_str(),
                                        (shared + readText("shaders/grass.fs")).c_str());
        // When the compilation fails, raylib gives back its default shader, which knows nothing about marks.
        if (GetShaderLocation(m_shader, "markCount") < 0) {
            throw std::runtime_error("Unable to load the shader of the grass");
        }
        m_viewProjectionLoc = GetShaderLocation(m_shader, "viewProjection");
        m_timeLoc = GetShaderLocation(m_shader, "time");
        m_pixelLoc = GetShaderLocation(m_shader, "pixelSize");
        m_segmentsLoc = GetShaderLocation(m_shader, "segments");
        m_thickeningLoc = GetShaderLocation(m_shader, "thickening");

        // Two triangles per segment, shared by all the blades.
        std::array<unsigned short, MAX_SEGMENTS * 6> strip{};
        for (int segment = 0; segment < MAX_SEGMENTS; ++segment) {
            int i = segment * 6;
            for (const int corner: {0, 1, 2, 2, 1, 3}) {
                strip[i++] = static_cast<unsigned short>(segment * 2 + corner);
            }
        }
        m_strip = rlLoadVertexBufferElement(strip.data(), static_cast<int>(sizeof(strip)), false);
        rlDisableVertexBufferElement();
    }

    void Grass::plant(const std::span<const Blade> blades, const Vector3 center, const float radius) {
        if (blades.empty()) {
            return;
        }

        Patch patch{.center = center, .radius = radius, .blades = static_cast<int>(blades.size())};
        patch.vertexArray = rlLoadVertexArray();
        rlEnableVertexArray(patch.vertexArray);
        patch.buffer = rlLoadVertexBuffer(blades.data(), static_cast<int>(blades.size_bytes()), false);

        // The locations match the "layout" lines of grass.vs. A divisor of 1 means one value per blade.
        const auto attribute = [](const unsigned location, const int count, const int type, const std::size_t offset) {
            rlSetVertexAttribute(location, count, type, type == RL_UNSIGNED_BYTE, sizeof(Blade), static_cast<int>(offset));
            rlEnableVertexAttribute(location);
            rlSetVertexAttributeDivisor(location, 1);
        };
        attribute(0, 4, RL_FLOAT, offsetof(Blade, root));
        attribute(1, 4, RL_FLOAT, offsetof(Blade, angle));
        attribute(2, 2, RL_FLOAT, offsetof(Blade, slope));
        attribute(3, 4, RL_UNSIGNED_BYTE, offsetof(Blade, tone));

        rlEnableVertexBufferElement(m_strip);
        rlDisableVertexArray();
        rlDisableVertexBuffer();
        rlDisableVertexBufferElement();
        m_patches.push_back(patch);
    }

    void Grass::draw(const Lighting &lighting, const Camera3D &camera, const float time) const {
        if (m_patches.empty()) {
            return;
        }

        rlDrawRenderBatchActive();
        lighting.shareWith(m_shader);
        SetShaderValueMatrix(m_shader, m_viewProjectionLoc, MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection()));
        SetShaderValue(m_shader, m_timeLoc, &time, SHADER_UNIFORM_FLOAT);
        const View view(camera);
        const float pixelSize = view.pixelSize();
        SetShaderValue(m_shader, m_pixelLoc, &pixelSize, SHADER_UNIFORM_FLOAT);

        rlEnableShader(m_shader.id);
        rlDisableBackfaceCulling();
        for (const auto &patch: m_patches) {
            if (!view.contains(patch.center, patch.radius)) {
                continue;
            }
            const float distance = std::max(0.0f, Vector3Distance(patch.center, camera.position) - patch.radius);
            const int segments = segmentsAt(distance);
            const float density = densityAt(distance);

            // Fewer but wider blades cover the ground just as well.
            const float thickening = std::pow(density, -0.7f);
            const auto rows = static_cast<float>(segments);
            rlSetUniform(m_segmentsLoc, &rows, RL_SHADER_UNIFORM_FLOAT, 1);
            rlSetUniform(m_thickeningLoc, &thickening, RL_SHADER_UNIFORM_FLOAT, 1);

            rlEnableVertexArray(patch.vertexArray);
            rlDrawVertexArrayElementsInstanced(0, segments * 6, nullptr, static_cast<int>(static_cast<float>(patch.blades) * density));
        }
        rlDisableVertexArray();
        rlEnableBackfaceCulling();
        rlDisableShader();
    }

    void Grass::clear() {
        for (const auto &patch: m_patches) {
            rlUnloadVertexArray(patch.vertexArray);
            rlUnloadVertexBuffer(patch.buffer);
        }
        m_patches.clear();
    }

    void Grass::unload() {
        clear();
        if (m_strip != 0) {
            rlUnloadVertexBuffer(m_strip);
            m_strip = 0;
        }
        if (m_shader.id != 0) {
            UnloadShader(m_shader);
            m_shader = {};
        }
    }
}
