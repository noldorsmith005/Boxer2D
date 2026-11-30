#include "../modules/boxer.hpp"
#include <iostream>

using namespace Boxer;

int main(int argc, char* argv[]) {
    Engine engine;
    if (!engine.init(argc, argv, "Boxer 2D Engine", 1280, 720)) {
        std::cerr << "Failed to initialize Boxer Engine!" << std::endl;
        return 1;
    }

    World world;
    engine.world = world;

    while (engine.isRunning()) {
        engine.step();
    }

    engine.shutdown();
    return 0;
}
