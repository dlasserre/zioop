#include "zioop/gui/assets/model_sockets.hpp"

import std;

namespace gui::assets {
    int FindBone(const Model &model, const std::string_view name) {
        const auto bones = std::span{model.bones, static_cast<std::size_t>(model.boneCount)};
        const auto it = std::ranges::find_if(bones, [&](const BoneInfo &bone) { return name == bone.name; });
        return it == bones.end() ? -1 : static_cast<int>(it - bones.begin());
    }

    FireSockets FindFireSockets(const Model &model) {
        const auto find = [&](const std::string_view name) { return FindBone(model, name); };
        FireSockets fire;
        fire.crest[0] = find("fire_crest_0M");
        for (std::size_t i = 1; i < fire.crest.size(); ++i) {
            fire.crest[i] = find(std::format("fire_crest_{}{}", (i + 1) / 2, i % 2 == 1 ? 'L' : 'R'));
        }
        for (std::size_t i = 0; i < fire.back.size(); ++i) {
            fire.back[i] = find(std::format("fire_back_{}", i));
        }
        fire.nose = {find("fire_nose_L"), find("fire_nose_R")};
        const auto missing = [](const int bone) { return bone < 0; };
        const bool complete = std::ranges::none_of(fire.crest, missing) && std::ranges::none_of(fire.back, missing) &&
                              std::ranges::none_of(fire.nose, missing);
        fire.mouth = complete ? find("fire_mouth") : -1;
        return fire;
    }

    BoltSockets FindBoltSockets(const Model &model) {
        const auto find = [&](const std::string_view name) { return FindBone(model, name); };
        BoltSockets bolt;
        for (std::size_t i = 0; i < bolt.back.size(); ++i) {
            bolt.back[i] = find(std::format("bolt_back_{}", i));
        }
        bolt.antenna = {find("bolt_antenna_L"), find("bolt_antenna_R")};
        bolt.tail = find("bolt_tail");
        const auto missing = [](const int bone) { return bone < 0; };
        const bool complete = std::ranges::none_of(bolt.back, missing) && std::ranges::none_of(bolt.antenna, missing) &&
                              !missing(bolt.tail);
        bolt.mouth = complete ? find("bolt_mouth") : -1;
        return bolt;
    }

    ForgeSockets FindForgeSockets(const Model &model) {
        const auto find = [&](const std::string_view name) { return FindBone(model, name); };
        ForgeSockets forge{
            .steam = {find("forge_steam_L"), find("forge_steam_R")},
            .heart = find("forge_heart"),
            .fist = find("forge_fist_R")
        };
        const bool complete = std::ranges::min(forge.steam) >= 0 && forge.heart >= 0 && forge.fist >= 0;
        forge.mouth = complete ? find("forge_mouth") : -1;
        return forge;
    }

    LampSockets FindLampSockets(const Model &model) {
        const auto find = [&](const std::string_view name) { return FindBone(model, name); };
        LampSockets lamp{.flame = find("lamp_flame"), .tip = find("flamme2")};
        for (const std::string_view name: {"lamp_hand_G", "lamp_hand_D"}) {
            if (const int bone = find(name); bone >= 0) {
                lamp.hands.push_back(bone);
            }
        }
        for (int bone = find("lamp_drop_0"); bone >= 0; bone = find(std::format("lamp_drop_{}", lamp.drops.size()))) {
            lamp.drops.push_back(bone);
        }
        lamp.mouth = lamp.flame >= 0 && lamp.tip >= 0 ? find("lamp_mouth") : -1;
        return lamp;
    }
}
