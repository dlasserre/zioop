#include <nlohmann/json.hpp>
#include <cstdlib>
#include "zioop/gui/app/renderer.hpp"

int main() {
    {
        gui::app::Renderer renderer(
        1280,
        720,
        "Zioop Arena"
    );
        renderer.drawWorld();
    }

    return EXIT_SUCCESS;
}
