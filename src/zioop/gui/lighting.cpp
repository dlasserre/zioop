#include "zioop/gui/lighting.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/assets.hpp"

import std;


namespace gui {
    namespace {
        std::string shaderPath(const char *name) {
            return (std::filesystem::path(GetApplicationDirectory()) / "assets" / "shaders" / name).string();
        }

        // lit.fs starts with the text shared with the grass: GLSL has no #include.
        Shader loadLitShader() {
            const std::string fragment = "#version 330\n" + readText("shaders/marks.glsl") + readText("shaders/lit.fs");
            const Shader shader = LoadShaderFromMemory(readText("shaders/lit.vs").c_str(), fragment.c_str());
            if (GetShaderLocation(shader, "markCount") < 0) {
                throw std::runtime_error("Unable to load shader lit.fs");
            }
            return shader;
        }

        Shader loadShader(const char *vertex, const char *fragment) {
            const auto vertexPath = vertex ? shaderPath(vertex) : std::string{};
            const auto fragmentPath = shaderPath(fragment);
            const Shader shader = LoadShader(vertex ? vertexPath.c_str() : nullptr, fragmentPath.c_str());
            if (!IsShaderValid(shader)) {
                throw std::runtime_error("Unable to load shader " + fragmentPath);
            }
            return shader;
        }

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

        void setVector(const Shader shader, const int location, const Vector3 value) {
            SetShaderValue(shader, location, &value, SHADER_UNIFORM_VEC3);
        }

        void setFloat(const Shader shader, const int location, const float value) {
            SetShaderValue(shader, location, &value, SHADER_UNIFORM_FLOAT);
        }
    }

    Lighting::Lighting()
        : m_lit(loadLitShader()),
          m_depth(loadShader("lit.vs", "depth.fs")),
          m_outline(loadShader("outline.vs", "outline.fs")),
          m_outlinePixelLoc(GetShaderLocation(m_outline, "pixelSize")),
          m_sky(loadShader(nullptr, "sky.fs")),
          m_shadowMap(loadShadowMap(ShadowMapResolution)) {
        m_lit.locs[SHADER_LOC_VECTOR_VIEW] = GetShaderLocation(m_lit, "viewPos");
        m_viewPositionLoc = m_lit.locs[SHADER_LOC_VECTOR_VIEW];
        m_keyDirectionLoc = GetShaderLocation(m_lit, "keyDirection");
        m_keyColorLoc = GetShaderLocation(m_lit, "keyColor");
        m_skyAmbientLoc = GetShaderLocation(m_lit, "skyAmbient");
        m_groundAmbientLoc = GetShaderLocation(m_lit, "groundAmbient");
        m_fogColorLoc = GetShaderLocation(m_lit, "fogColor");
        m_fogDensityLoc = GetShaderLocation(m_lit, "fogDensity");
        m_emissiveLoc = GetShaderLocation(m_lit, "emissive");
        m_glowLoc = GetShaderLocation(m_lit, "glow");
        m_waterHighlightLoc = GetShaderLocation(m_lit, "waterHighlight");
        m_swayLoc = GetShaderLocation(m_lit, "sway");
        m_swimLoc = GetShaderLocation(m_lit, "swim");
        m_depthSwimLoc = GetShaderLocation(m_depth, "swim");
        m_flapLoc = GetShaderLocation(m_lit, "flap");
        m_depthFlapLoc = GetShaderLocation(m_depth, "flap");
        m_matteLoc = GetShaderLocation(m_lit, "matte");
        m_timeLoc = GetShaderLocation(m_lit, "time");
        setGlow({0.0f, 0.0f, 0.0f});
        m_lightViewProjectionLoc = GetShaderLocation(m_lit, "lightVP");
        m_shadowMapLoc = GetShaderLocation(m_lit, "shadowMap");
        m_shadowStrengthLoc = GetShaderLocation(m_lit, "shadowStrength");
        m_pointCountLoc = GetShaderLocation(m_lit, "pointCount");
        m_pointPositionLoc = GetShaderLocation(m_lit, "pointPosition");
        m_pointColorLoc = GetShaderLocation(m_lit, "pointColor");
        m_pointRadiusLoc = GetShaderLocation(m_lit, "pointRadius");

        constexpr int resolution = ShadowMapResolution;
        SetShaderValue(m_lit, GetShaderLocation(m_lit, "shadowMapResolution"), &resolution, SHADER_UNIFORM_INT);

        m_skyResolutionLoc = GetShaderLocation(m_sky, "resolution");
        m_skyForwardLoc = GetShaderLocation(m_sky, "cameraForward");
        m_skyRightLoc = GetShaderLocation(m_sky, "cameraRight");
        m_skyUpLoc = GetShaderLocation(m_sky, "cameraUp");
        m_skyTanHalfFovLoc = GetShaderLocation(m_sky, "tanHalfFov");
        m_skySunDirectionLoc = GetShaderLocation(m_sky, "sunDirection");
        m_skySunColorLoc = GetShaderLocation(m_sky, "sunColor");
        m_skyZenithLoc = GetShaderLocation(m_sky, "zenithColor");
        m_skyHorizonLoc = GetShaderLocation(m_sky, "horizonColor");
        m_skyNightLoc = GetShaderLocation(m_sky, "night");
        m_skyTimeLoc = GetShaderLocation(m_sky, "time");
        m_skyCameraLoc = GetShaderLocation(m_sky, "cameraPosition");
        m_skyKeyDirectionLoc = GetShaderLocation(m_sky, "keyDirection");
        m_skyKeyColorLoc = GetShaderLocation(m_sky, "keyColor");
        m_skyCloudAmbientLoc = GetShaderLocation(m_sky, "skyAmbient");
    }

    Lighting::~Lighting() {
        rlUnloadFramebuffer(m_shadowMap.id);
        rlUnloadTexture(m_shadowMap.depth.id);
        UnloadShader(m_sky);
        UnloadShader(m_depth);
        UnloadShader(m_outline);
        UnloadShader(m_lit);
    }

    void Lighting::setEnvironment(
        const DayCycle::Environment &environment,
        const Camera3D &camera,
        std::vector<PointLight> lights
    ) {
        m_environment = environment;

        setVector(m_lit, m_viewPositionLoc, camera.position);
        setVector(m_lit, m_keyDirectionLoc, environment.keyDirection);
        setVector(m_lit, m_keyColorLoc, environment.keyColor);
        setVector(m_lit, m_skyAmbientLoc, environment.skyAmbient);
        setVector(m_lit, m_groundAmbientLoc, environment.groundAmbient);
        setVector(m_lit, m_fogColorLoc, environment.horizonColor);
        setFloat(m_lit, m_fogDensityLoc, environment.fogDensity);
        setFloat(m_lit, m_shadowStrengthLoc, environment.shadowStrength);

        chooseLights(lights, camera);

        std::array<Vector3, MaxPointLights> positions{};
        std::array<Vector3, MaxPointLights> colors{};
        std::array<float, MaxPointLights> radii{};
        for (std::size_t i = 0; i < lights.size(); ++i) {
            positions[i] = lights[i].position;
            colors[i] = lights[i].color;
            radii[i] = lights[i].radius;
        }

        const int count = static_cast<int>(lights.size());
        SetShaderValue(m_lit, m_pointCountLoc, &count, SHADER_UNIFORM_INT);
        SetShaderValueV(m_lit, m_pointPositionLoc, positions.data(), SHADER_UNIFORM_VEC3, MaxPointLights);
        SetShaderValueV(m_lit, m_pointColorLoc, colors.data(), SHADER_UNIFORM_VEC3, MaxPointLights);
        SetShaderValueV(m_lit, m_pointRadiusLoc, radii.data(), SHADER_UNIFORM_FLOAT, MaxPointLights);

        m_viewPosition = camera.position;
        m_lights = std::move(lights);
    }

    void Lighting::chooseLights(std::vector<PointLight> &lights, const Camera3D &camera) {
        // Distance to the eye, not to the point it looks at: turning the camera must not switch a lamp off.
        const auto rank = [&](const PointLight &light) {
            return light.priority ? 0.0f : Vector3Distance(light.position, camera.position);
        };
        if (lights.size() > MaxPointLights) {
            std::ranges::sort(lights, {}, rank);
            const float limit = rank(lights[MaxPointLights]);
            lights.resize(MaxPointLights);
            for (PointLight &light: lights) {
                // The last ones fade out before another lamp takes their place.
                light.color = Vector3Scale(light.color, Clamp((limit - rank(light)) / 2.0f, 0.0f, 1.0f));
            }
        }

        // A lamp outside the picture lights nothing in it. The shine on the water goes twice as far.
        const float aspect = static_cast<float>(GetScreenWidth()) / static_cast<float>(std::max(1, GetScreenHeight()));
        lookThrough(MatrixMultiply(GetCameraMatrix(camera), MatrixPerspective(camera.fovy * DEG2RAD, aspect, 0.01, 1000.0)));
        std::erase_if(lights, [&](const PointLight &light) {
            return !sees(light.position, light.radius * 2.0f);
        });
    }

    void Lighting::setMarks(std::vector<GroundMark> marks) {
        // Too many of them: the oldest ones are the weakest.
        std::ranges::sort(marks, std::ranges::greater{}, &GroundMark::strength);
        if (marks.size() > MaxMarks) {
            marks.resize(MaxMarks);
        }
        m_marks = std::move(marks);
        shareMarks(m_lit);
    }

    void Lighting::shareMarks(const Shader shader) const {
        const int location = GetShaderLocation(shader, "markCount");
        if (location < 0) {
            return;
        }
        std::array<Vector4, MaxMarks> places{};
        std::array<Vector3, MaxMarks> styles{};
        for (std::size_t i = 0; i < m_marks.size(); ++i) {
            const auto &[position, radius, strength, heat, storm] = m_marks[i];
            places[i] = {position.x, position.z, radius, strength};
            styles[i] = {heat, storm ? 1.0f : 0.0f, position.y};
        }
        const int count = static_cast<int>(m_marks.size());
        SetShaderValue(shader, location, &count, SHADER_UNIFORM_INT);
        SetShaderValueV(shader, GetShaderLocation(shader, "markPlace"), places.data(), SHADER_UNIFORM_VEC4, MaxMarks);
        SetShaderValueV(shader, GetShaderLocation(shader, "markStyle"), styles.data(), SHADER_UNIFORM_VEC3, MaxMarks);
    }

    void Lighting::setMagic(const Vector4 zone) {
        m_magicZone = zone;
        shareMagic(m_lit);
    }

    void Lighting::setTrails(const Texture2D map, const Vector4 place, const float time) {
        m_trailMap = map;
        m_trailPlace = place;
        m_trailTime = time;
        shareMagic(m_lit);
    }

    void Lighting::shareMagic(const Shader shader) const {
        constexpr int slot = TrailSlot;
        SetShaderValue(shader, GetShaderLocation(shader, "magicZone"), &m_magicZone, SHADER_UNIFORM_VEC4);
        SetShaderValue(shader, GetShaderLocation(shader, "trailMap"), &slot, SHADER_UNIFORM_INT);
        SetShaderValue(shader, GetShaderLocation(shader, "trailPlace"), &m_trailPlace, SHADER_UNIFORM_VEC4);
        SetShaderValue(shader, GetShaderLocation(shader, "trailTime"), &m_trailTime, SHADER_UNIFORM_FLOAT);
    }

    void Lighting::shareWith(const Shader shader) const {
        const auto at = [&](const char *name) { return GetShaderLocation(shader, name); };

        setVector(shader, at("viewPos"), m_viewPosition);
        setVector(shader, at("keyDirection"), m_environment.keyDirection);
        setVector(shader, at("keyColor"), m_environment.keyColor);
        setVector(shader, at("skyAmbient"), m_environment.skyAmbient);
        setVector(shader, at("groundAmbient"), m_environment.groundAmbient);
        setVector(shader, at("fogColor"), m_environment.horizonColor);
        setFloat(shader, at("fogDensity"), m_environment.fogDensity);

        setFloat(shader, at("shadowStrength"), m_environment.shadowStrength);
        SetShaderValueMatrix(shader, at("lightVP"), m_lightViewProjection);
        constexpr int slot = ShadowSlot;
        SetShaderValue(shader, at("shadowMap"), &slot, SHADER_UNIFORM_INT);
        constexpr int resolution = ShadowMapResolution;
        SetShaderValue(shader, at("shadowMapResolution"), &resolution, SHADER_UNIFORM_INT);

        std::array<Vector3, MaxPointLights> positions{};
        std::array<Vector3, MaxPointLights> colors{};
        std::array<float, MaxPointLights> radii{};
        for (std::size_t i = 0; i < m_lights.size(); ++i) {
            positions[i] = m_lights[i].position;
            colors[i] = m_lights[i].color;
            radii[i] = m_lights[i].radius;
        }
        const int count = static_cast<int>(m_lights.size());
        SetShaderValue(shader, at("pointCount"), &count, SHADER_UNIFORM_INT);
        SetShaderValueV(shader, at("pointPosition"), positions.data(), SHADER_UNIFORM_VEC3, MaxPointLights);
        SetShaderValueV(shader, at("pointColor"), colors.data(), SHADER_UNIFORM_VEC3, MaxPointLights);
        SetShaderValueV(shader, at("pointRadius"), radii.data(), SHADER_UNIFORM_FLOAT, MaxPointLights);
        shareMarks(shader);
        shareMagic(shader);
    }

    void Lighting::setMatte(const float amount) const {
        setFloat(m_lit, m_matteLoc, amount);
    }

    void Lighting::setSway(const float amount, const float time) const {
        setFloat(m_lit, m_swayLoc, amount);
        setFloat(m_lit, m_timeLoc, time);
    }

    void Lighting::setSwim(const Vector3 stroke) const {
        SetShaderValue(m_lit, m_swimLoc, &stroke, SHADER_UNIFORM_VEC3);
        SetShaderValue(m_depth, m_depthSwimLoc, &stroke, SHADER_UNIFORM_VEC3); // The shadow swims too.
    }

    void Lighting::setFlap(const Vector4 wings) const {
        SetShaderValue(m_lit, m_flapLoc, &wings, SHADER_UNIFORM_VEC4);
        SetShaderValue(m_depth, m_depthFlapLoc, &wings, SHADER_UNIFORM_VEC4); // The shadow beats too.
    }

    void Lighting::drawSky(const Camera3D &camera, const float time) const {
        const Vector3 forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
        const Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, camera.up));
        const Vector3 up = Vector3CrossProduct(right, forward);
        const Vector2 resolution{static_cast<float>(GetRenderWidth()), static_cast<float>(GetRenderHeight())};
        const float tanHalfFov = std::tan(camera.fovy * DEG2RAD * 0.5f);

        SetShaderValue(m_sky, m_skyResolutionLoc, &resolution, SHADER_UNIFORM_VEC2);
        setVector(m_sky, m_skyForwardLoc, forward);
        setVector(m_sky, m_skyRightLoc, right);
        setVector(m_sky, m_skyUpLoc, up);
        setFloat(m_sky, m_skyTanHalfFovLoc, tanHalfFov);
        setVector(m_sky, m_skySunDirectionLoc, m_environment.sunDirection);
        setVector(m_sky, m_skySunColorLoc, m_environment.sunColor);
        setVector(m_sky, m_skyZenithLoc, m_environment.zenithColor);
        setVector(m_sky, m_skyHorizonLoc, m_environment.horizonColor);
        setFloat(m_sky, m_skyNightLoc, m_environment.night);
        setFloat(m_sky, m_skyTimeLoc, time);
        setVector(m_sky, m_skyCameraLoc, camera.position);
        setVector(m_sky, m_skyKeyDirectionLoc, m_environment.keyDirection);
        setVector(m_sky, m_skyKeyColorLoc, m_environment.keyColor);
        setVector(m_sky, m_skyCloudAmbientLoc, m_environment.skyAmbient);

        BeginShaderMode(m_sky);
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), WHITE);
        EndShaderMode();
    }

    void Lighting::beginShadowPass(const Vector3 center, const float radius) {
        m_pass = Pass::Shadow;

        const Vector3 direction = m_environment.keyDirection;
        const Camera3D lightCamera{
            .position = Vector3Add(center, Vector3Scale(direction, 60.0f)),
            .target = center,
            .up = std::abs(direction.y) > 0.99f ? Vector3{0.0f, 0.0f, 1.0f} : Vector3{0.0f, 1.0f, 0.0f},
            .fovy = radius * 2.0f,
            .projection = CAMERA_ORTHOGRAPHIC
        };

        BeginTextureMode(m_shadowMap);
        ClearBackground(WHITE);
        rlSetClipPlanes(1.0, 140.0);
        BeginMode3D(lightCamera);
        m_lightViewProjection = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
        lookThrough(m_lightViewProjection);
    }

    void Lighting::lookThrough(const Matrix &viewProjection) {
        const Matrix &m = viewProjection;
        const Vector4 x{m.m0, m.m4, m.m8, m.m12};
        const Vector4 y{m.m1, m.m5, m.m9, m.m13};
        const Vector4 w{m.m3, m.m7, m.m11, m.m15};
        m_sides = {Vector4Add(w, x), Vector4Subtract(w, x), Vector4Add(w, y), Vector4Subtract(w, y)};
        for (Vector4 &side: m_sides) {
            side = Vector4Scale(side, 1.0f / std::max(Vector3Length({side.x, side.y, side.z}), 0.000001f));
        }
    }

    bool Lighting::sees(const Vector3 center, const float radius) const {
        return std::ranges::all_of(m_sides, [&](const Vector4 &side) {
            return side.x * center.x + side.y * center.y + side.z * center.z + side.w > -radius;
        });
    }

    bool Lighting::sees(const BoundingBox &bounds, const Matrix &transform) const {
        const Vector3 center = Vector3Transform(Vector3Lerp(bounds.min, bounds.max, 0.5f), transform);
        const float scale = Vector3Length({transform.m0, transform.m1, transform.m2});
        constexpr float margin = 0.05f; // For the plants that lean in the wind.
        return sees(center, Vector3Distance(bounds.min, bounds.max) * 0.5f * scale + margin);
    }

    void Lighting::endShadowPass() {
        EndMode3D();
        EndTextureMode();
        rlSetClipPlanes(RL_CULL_DISTANCE_NEAR, RL_CULL_DISTANCE_FAR);
        m_pass = Pass::Color;
    }

    void Lighting::beginColorPass() {
        lookThrough(MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection()));
        SetShaderValueMatrix(m_lit, m_lightViewProjectionLoc, m_lightViewProjection);
        constexpr int slot = ShadowSlot;
        SetShaderValue(m_lit, m_shadowMapLoc, &slot, SHADER_UNIFORM_INT);
        rlActiveTextureSlot(ShadowSlot);
        rlEnableTexture(m_shadowMap.depth.id);
        rlActiveTextureSlot(TrailSlot);
        rlEnableTexture(m_trailMap.id);
        rlActiveTextureSlot(0);
    }

    void Lighting::endColorPass() const {
        rlActiveTextureSlot(TrailSlot);
        rlDisableTexture();
        rlActiveTextureSlot(ShadowSlot);
        rlDisableTexture();
        rlActiveTextureSlot(0);
    }

    void Lighting::setEmissive(const float value) const {
        if (m_pass == Pass::Color) {
            setFloat(m_lit, m_emissiveLoc, value);
        }
    }

    void Lighting::setWaterHighlight(const Vector2 band) const {
        SetShaderValue(m_lit, m_waterHighlightLoc, &band, SHADER_UNIFORM_VEC2);
    }

    void Lighting::setGlow(const Vector3 color) const {
        setVector(m_lit, m_glowLoc, color);
    }

    void Lighting::drawMesh(const Mesh &mesh, const Material &material, const Matrix &transform) const {
        Material copy = material;
        copy.shader = m_pass == Pass::Shadow ? m_depth : m_lit;
        setEmissive(0.0f);
        DrawMesh(mesh, copy, transform);
    }

    void Lighting::beginShapes() const {
        setEmissive(0.0f);
        BeginShaderMode(m_pass == Pass::Shadow ? m_depth : m_lit);
    }

    void Lighting::endShapes() const {
        EndShaderMode();
    }

    void Lighting::drawOutline(const Model &model, const Matrix &transform) const {
        const Vector2 pixelSize{2.0f / std::max(1, GetScreenWidth()), 2.0f / std::max(1, GetScreenHeight())};
        SetShaderValue(m_outline, m_outlinePixelLoc, &pixelSize, SHADER_UNIFORM_VEC2);
        const Matrix world = MatrixMultiply(model.transform, transform);
        rlDrawRenderBatchActive();
        rlSetCullFace(RL_CULL_FACE_FRONT);
        for (int i = 0; i < model.meshCount; ++i) {
            Material material = model.materials[model.meshMaterial[i]];
            material.shader = m_outline;
            DrawMesh(model.meshes[i], material, world);
        }
        rlSetCullFace(RL_CULL_FACE_BACK);
    }

    void Lighting::drawModel(
        const Model &model,
        const Matrix &transform,
        const Color tint,
        const std::span<const float> emissive,
        const float emissiveScale
    ) const {
        const Matrix world = MatrixMultiply(model.transform, transform);
        const Shader shader = m_pass == Pass::Shadow ? m_depth : m_lit;

        for (int i = 0; i < model.meshCount; ++i) {
            const int index = model.meshMaterial[i];
            Material material = model.materials[index];
            material.shader = shader;

            Color &diffuse = material.maps[MATERIAL_MAP_DIFFUSE].color;
            const Color original = diffuse;
            diffuse = {
                static_cast<unsigned char>(original.r * tint.r / 255),
                static_cast<unsigned char>(original.g * tint.g / 255),
                static_cast<unsigned char>(original.b * tint.b / 255),
                static_cast<unsigned char>(original.a * tint.a / 255)
            };

            // Leaves are photos with a transparent background: no shiny highlight on them.
            const bool leaves = material.maps[MATERIAL_MAP_DIFFUSE].texture.id != rlGetTextureIdDefault()
                                && material.maps[MATERIAL_MAP_DIFFUSE].texture.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
            if (leaves) {
                setMatte(2.0f);
            }
            setEmissive(static_cast<std::size_t>(index) < emissive.size() ? emissive[index] * emissiveScale : 0.0f);
            DrawMesh(model.meshes[i], material, world);
            if (leaves) {
                setMatte(0.0f);
            }
            diffuse = original;
        }
    }
}
