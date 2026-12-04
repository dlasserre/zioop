#include "zioop/gui/render/effects/look.hpp"

import std;


namespace gui::render {
    float LookLength(const std::size_t level) {
        return std::max(0.8f, static_cast<float>(level) - 0.4f) * zioop::CELL_SIZE;
    }

    float LookFade(const float time) {
        if (time < 1.1f) {
            return 1.0f;
        }
        return std::clamp(1.0f - (time - 1.1f) / (scene::LookDuration - 1.1f), 0.0f, 1.0f);
    }

    Vector3 EyePosition(const FrameView &view, const scene::AgentMotion &motion) {
        return {
            motion.current.x + motion.lookDirection.x * 0.06f,
            view.terrain.heightAt(motion.current.x, motion.current.z) + 0.05f + view.assets.agent().height * 0.7f,
            motion.current.z + motion.lookDirection.z * 0.06f
        };
    }
}
