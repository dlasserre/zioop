#include "zioop/gui/render/effects/life_effects.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/render/effects/additive_scope.hpp"
#include "zioop/gui/render/effects/dragon_fire.hpp"
#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/render/effects/forge_steam.hpp"
#include "zioop/gui/render/effects/life/fire_passage.hpp"
#include "zioop/gui/render/effects/life/forge_passage.hpp"
#include "zioop/gui/render/effects/life/lantern_passage.hpp"
#include "zioop/gui/render/effects/life/light_passage.hpp"
#include "zioop/gui/render/effects/life/passage.hpp"
#include "zioop/gui/render/effects/life/storm_passage.hpp"
#include "zioop/gui/render/effects/storm_bolt.hpp"
#include "zioop/gui/render/palette.hpp"

import std;

namespace gui::render {
    void DrawLifeEffects(const FrameView &view, const float night) {
        const std::vector<Passage> passages = FindPassages(view);
        if (passages.empty()) {
            return;
        }
        const auto drawStorms = [&](const Lightning &lightning) {
            for (const auto &passage: passages) {
                if (passage.element == Element::Storm && !passage.peaceful) {
                    passage.birth ? DrawStormBirth(lightning, passage, night) : DrawStormDeath(lightning, passage, night);
                }
            }
        };

        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
        for (const auto &passage: passages) {
            if (passage.element == Element::Forge && !passage.peaceful) {
                DrawForgeSteam(view, passage, night);
            }
        }
        EndBlendMode();
        BeginBlendMode(BLEND_ALPHA);
        for (const auto &passage: passages) {
            DrawFireSmoke(view, passage);
            if (passage.element == Element::Fire && !passage.peaceful) {
                DrawFireSparks(view, passage, night, false);
            } else if (passage.element == Element::Forge && !passage.peaceful) {
                DrawForgeSparks(view, passage, night, false);
            } else if (passage.element == Element::Lantern && !passage.peaceful) {
                DrawSkyLanterns(view, passage, night, false);
            }
        }
        drawStorms({view, false});
        EndBlendMode();

        view.terrain.flames().begin(view.elapsed);
        for (const auto &passage: passages) {
            if (passage.element == Element::Fire && !passage.peaceful) {
                DrawFireFlames(view, passage);
            }
        }
        view.terrain.flames().end();

        const AdditiveScope additive;
        for (const auto &passage: passages) {
            if (passage.peaceful) {
                DrawPeace(view, passage, night);
            } else if (passage.element == Element::Fire) {
                DrawFireSparks(view, passage, night, true);
            } else if (passage.element == Element::Forge) {
                DrawForgeSparks(view, passage, night, true);
            } else if (passage.element == Element::Lantern) {
                DrawSkyLanterns(view, passage, night, true);
            } else if (passage.element == Element::Light) {
                DrawLightBeam(view, passage, night);
            }
        }
        drawStorms({view, true});
    }

    std::generator<PointLight> LifeLights(const FrameView &view, const float night) {
        for (const auto &passage: FindPassages(view)) {
            const float age = passage.age;
            const auto level = static_cast<float>(passage.level);
            const float flicker = 0.88f + 0.12f * std::sin(age * 43.0f) * std::sin(age * 17.0f);
            float strength = 0.0f;
            Vector3 color = ColorVector(passage.color, 1.0f);
            if (passage.peaceful) {
                strength = 0.7f * Wave(age, 0.0f, 0.6f, 1.1f, 2.0f);
            } else if (passage.element == Element::Fire || passage.element == Element::Forge) {
                color = {1.0f, 0.46f, 0.15f};
                strength = passage.birth ? Wave(age, 0.0f, 0.5f, 1.0f, 1.65f) : Wave(age, 0.0f, 0.4f, 0.9f, 1.7f);
                strength *= (1.2f + 0.6f * level) * flicker;
            } else if (passage.element == Element::Storm) {
                color = {0.35f, 0.85f, 1.0f};
                const float strike = passage.birth ? Wave(age, BOLT_FALL, BOLT_FALL + 0.02f, BOLT_FALL + 0.2f, BOLT_FALL + 0.5f)
                                                   : 0.7f * Wave(age, LAST_SPARK, LAST_SPARK + 0.03f, LAST_SPARK + 0.12f, LAST_SPARK + 0.35f);
                const float glow = passage.birth ? Wave(age, 0.0f, 0.2f, 1.1f, 1.65f) : Wave(age, 0.0f, 0.4f, 0.9f, 1.6f);
                strength = (1.6f + 1.1f * level) * strike * flicker + (0.4f + 0.3f * level) * glow * flicker;
            } else if (passage.element == Element::Lantern) {
                color = {1.0f, 0.58f, 0.32f};
                strength = (0.8f + 0.4f * level) * (passage.birth ? Wave(age, 0.0f, 0.7f, 1.0f, 1.65f) : Wave(age, 0.0f, 0.2f, 0.9f, 1.7f));
            } else {
                strength = 1.3f * (passage.birth ? Wave(age, 0.0f, 0.4f, 0.8f, 1.5f) : Wave(age, 0.0f, 0.4f, 1.0f, 1.8f));
            }
            if (strength > 0.01f) {
                co_yield PointLight{
                    .position = Vector3Add(passage.feet, {0.0f, 0.15f + passage.height * 0.5f, 0.0f}),
                    .color = Vector3Scale(color, strength * (0.45f + 0.75f * night)),
                    .radius = 1.6f + 0.5f * level,
                    .priority = true
                };
            }
        }
    }

    std::vector<GroundMark> GroundMarks(const FrameView &view) {
        std::vector<GroundMark> marks;
        for (const auto &corpse: view.scene.corpses()) {
            const int level = std::max({FireLevel(corpse.motion), StormLevel(corpse.motion), ForgeLevel(corpse.motion)});
            if (corpse.peaceful || level == 0 || corpse.age < 0.0f) {
                continue;
            }
            marks.push_back({
                .position = view.corpseFeet(corpse),
                .radius = 0.22f + 0.06f * static_cast<float>(level),
                .strength = Wave(corpse.age, 0.0f, 1.0f, 4.2f, scene::MarkDuration),
                .heat = Wave(corpse.age, 0.0f, 0.8f, 1.2f, 4.7f),
                .storm = StormLevel(corpse.motion) > 0
            });
        }
        return marks;
    }
}
