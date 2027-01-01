#include "zioop/game/mystery_box.hpp"

namespace game {

    void MysteryBox::open(Agent& agent, const Clock::time_point now) {
        for (const auto &[type, quantity]: m_resources) {
            for (std::size_t i = 0; i < quantity; ++i) {
                agent.getInventory().add(Resource{
                    .type = type
                }, now);
            }
        }
    }

}