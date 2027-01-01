#pragma once

import std;

namespace gui::audio {
    [[nodiscard]] std::string SoundPath(std::string_view name);

    [[nodiscard]] std::vector<std::string> SoundFiles(std::string_view name);
}
