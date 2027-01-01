#include "zioop/gui/audio/sound_files.hpp"

#include <raylib.h>

#include "zioop/gui/assets/model_loader.hpp"

import std;

namespace gui::audio {
    std::string SoundPath(const std::string_view name) {
        return assets::assetPath(std::format("sounds/{}.ogg", name));
    }

    std::vector<std::string> SoundFiles(const std::string_view name) {
        if (const auto path = SoundPath(name); FileExists(path.c_str())) {
            return {path};
        }
        std::vector<std::string> files;
        for (int number = 1; number <= 3; ++number) {
            if (const auto path = SoundPath(std::format("{}_{}", name, number)); FileExists(path.c_str())) {
                files.push_back(path);
            }
        }
        return files;
    }
}
