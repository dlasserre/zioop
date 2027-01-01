#include "zioop/gui/app/selection.hpp"

#include <raymath.h>

import std;

namespace gui::app {
    void Selection::selectNext(const scene::MatrixSnapshot &snapshot) {
        if (snapshot.agents.empty()) {
            return;
        }
        auto next = m_agent ? snapshot.agents.upper_bound(*m_agent) : snapshot.agents.begin();
        if (next == snapshot.agents.end()) {
            next = snapshot.agents.begin();
        }
        m_agent = next->first;
        forgetClick();
    }

    bool Selection::click(const std::optional<std::size_t> picked, const Vector2 mouse) {
        const double now = GetTime();
        const bool sameAgent = picked && picked == m_agent;
        const bool doubleClick = sameAgent && now - m_lastClick <= 0.4 &&
                                 Vector2DistanceSqr(mouse, m_lastPosition) <= 64.0f;
        const bool startsFollowing = doubleClick && !m_following;
        m_following = doubleClick || (sameAgent && m_following);
        m_agent = picked;
        m_lastClick = picked && !doubleClick ? now : -1.0;
        m_lastPosition = mouse;
        return startsFollowing;
    }

    void Selection::clear() {
        m_agent.reset();
        m_following = false;
        forgetClick();
    }
}
