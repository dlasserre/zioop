#include "zioop/gui/ui/agent/agent_marker.hpp"

#include <raymath.h>

import std;

namespace gui::ui {
    std::optional<AgentMarker> ProjectAgent(const render::FrameView &view, std::size_t id, const scene::AgentView &agent) {
        Vector3 feet = view.agentFeet(id, agent);
        Vector3 head = feet;
        head.y += std::max(view.agentBody(id, agent).height, 0.4f);
        const Vector3 body = Vector3Lerp(feet, head, 0.52f);
        const auto forward = Vector3Normalize(Vector3Subtract(view.camera.target, view.camera.position));
        const float depth = Vector3DotProduct(Vector3Subtract(body, view.camera.position), forward);
        if (depth <= 0.02f) return {};
        const Vector2 top = GetWorldToScreen(head, view.camera);
        const Vector2 center = GetWorldToScreen(body, view.camera);
        if (!std::isfinite(center.x) || !std::isfinite(center.y) ||
            center.x < 0 || center.x > GetScreenWidth() || center.y < 0 || center.y > GetScreenHeight()) return {};
        return AgentMarker{top, center, {top.x, top.y - 13}, std::max(16.0f, Vector2Distance(top, center)), depth};
    }

    std::optional<std::size_t> PickAgent(const render::FrameView &view, Vector2 mouse) {
        std::optional<std::size_t> best;
        float distance = std::numeric_limits<float>::max();
        float depth = std::numeric_limits<float>::max();
        for (const auto &[id, agent]: view.snapshot.agents) {
            const auto mark = ProjectAgent(view, id, agent);
            if (!mark) continue;
            const float body = Vector2Distance(mouse, mark->body);
            const float badge = Vector2Distance(mouse, mark->badge);
            float score = body <= mark->radius + 4 ? body : std::numeric_limits<float>::max();
            if (view.selected != id && badge <= 13) score = std::min(score, badge);
            if (score == std::numeric_limits<float>::max()) continue;
            if (score < distance || (score == distance && mark->depth < depth)) {
                best = id;
                distance = score;
                depth = mark->depth;
            }
        }
        return best;
    }
}
