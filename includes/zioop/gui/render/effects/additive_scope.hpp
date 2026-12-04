#pragma once

#include <raylib.h>
#include <rlgl.h>


namespace gui::render {
    class AdditiveScope {
    public:
        AdditiveScope() {
            rlDrawRenderBatchActive();
            BeginBlendMode(BLEND_ADDITIVE);
            rlDisableDepthMask();
        }

        ~AdditiveScope() {
            EndBlendMode();
            rlEnableDepthMask();
        }

        AdditiveScope(const AdditiveScope &) = delete;

        AdditiveScope &operator=(const AdditiveScope &) = delete;
    };
}
