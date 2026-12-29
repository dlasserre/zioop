#include "zioop/gui/water.hpp"

#include "zioop/gui/assets.hpp"

import std;


namespace gui {
    namespace {
        std::string readShader(const std::string_view name) {
            const auto path = assetPath(std::format("shaders/{}", name));
            std::ifstream file(path);
            if (!file) {
                throw std::runtime_error("Missing shader " + path);
            }
            return {std::istreambuf_iterator<char>(file), {}};
        }
    }

    Water::Water() {
        // GLSL has no #include: the text shared by both shaders is simply put in front of each one.
        const std::string shared = "#version 330\n" + readShader("water_waves.glsl");
        const std::string vertex = shared + readShader("water.vs");
        const std::string fragment = shared + readShader("water.fs");
        m_shader = LoadShaderFromMemory(vertex.c_str(), fragment.c_str());
        // When the compilation fails, raylib gives back its default shader, which knows nothing about waves.
        m_timeLoc = GetShaderLocation(m_shader, "time");
        if (!IsShaderValid(m_shader) || m_timeLoc < 0) {
            throw std::runtime_error("Unable to load the water shader");
        }
        m_seedLoc = GetShaderLocation(m_shader, "seed");
        m_emissiveLoc = GetShaderLocation(m_shader, "emissive");
        m_dropsLoc = GetShaderLocation(m_shader, "drops");
    }

    Water::~Water() {
        UnloadShader(m_shader);
    }

    void Water::prepare(const Lighting &lighting, const float time) const {
        lighting.shareWith(m_shader);
        SetShaderValue(m_shader, m_timeLoc, &time, SHADER_UNIFORM_FLOAT);
    }

    void Water::draw(
        const Mesh &mesh,
        const Material &material,
        const Matrix &transform,
        const float seed,
        const float emissive,
        const std::span<const Splash> splashes
    ) const {
        std::array<Vector4, MaxSplashes> drops{};
        for (std::size_t i = 0; i < std::min(splashes.size(), drops.size()); ++i) {
            const auto &[position, age, strength] = splashes[i];
            drops[i] = {position.x, position.y, age, strength};
        }
        SetShaderValueV(m_shader, m_dropsLoc, drops.data(), SHADER_UNIFORM_VEC4, static_cast<int>(drops.size()));
        SetShaderValue(m_shader, m_seedLoc, &seed, SHADER_UNIFORM_FLOAT);
        SetShaderValue(m_shader, m_emissiveLoc, &emissive, SHADER_UNIFORM_FLOAT);

        Material copy = material;
        copy.shader = m_shader;
        DrawMesh(mesh, copy, transform);
    }
}
