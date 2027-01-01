#pragma once

import std;

namespace gui::audio {
    [[nodiscard]] std::string soundPath(std::string_view name);

    [[nodiscard]] std::vector<std::string> soundFiles(std::string_view name);
}
