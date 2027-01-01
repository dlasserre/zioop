#pragma once


#include <raylib.h>

import std;

namespace gui::scene {

    class Agent {
    public:
        explicit Agent(const std::string& asset);

        ~Agent();

        Agent(const Agent&) = delete;
        Agent& operator=(const Agent&) = delete;

        [[nodiscard]]
        Model& getModel() {
            return m_model;
        }

        [[nodiscard]]
        const Model& getModel() const {
            return m_model;
        }

        [[nodiscard]]
        ModelAnimation* getAnimations() const {
            return m_animations;
        }

        [[nodiscard]]
        unsigned int getAnimationCount() const {
            return m_animCount;
        }

    private:
        Model m_model{};

        ModelAnimation* m_animations{nullptr};

        int m_animCount{0};
    };

}
