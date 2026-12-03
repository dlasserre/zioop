#include <nlohmann/json.hpp>
#include <cstdlib>
#include "zioop/gui/renderer.hpp"

int main() {
    {
        gui::Renderer renderer(
        1280,
        720,
        "Zioop Arena"
    );
        renderer.drawWorld();
    }

    return EXIT_SUCCESS;
}
