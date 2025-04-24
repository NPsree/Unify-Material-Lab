#include "Common.h"

int main() {
    Application app;
    Element a(-1.0, -1.0, 1.0, -0.9, 0.541176, 0.729411, 0.698039);
    Element b(-1.0, -0.9, 1.0, 1.0, 0.929411, 0.631372, 0.941176);
    Element c(-1.0, -0.9, -0.9, 1.0, 0.560784, 0.721568, 0.941176);

    try {
        app.run();
    }
    catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}