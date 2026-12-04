#include "Common.h"

int main() {
    EM.addElement(Element("Viewport", -0.9, -0.9, 1.0, 1.0, 0.929411, 0.631372, 0.941176, {1.0, 1.0}));
    EM.addElement(Element("Navigation", -1.0, -0.9, -0.9, 1.0, 0.560784, 0.721568, 0.941176, {5.0, 1.0}));
    EM.addElement(Element("Titlebar", -1.0, -1.0, 1.0, -0.9, 0.541176, 0.729411, 0.698039, {1.0, 1.5}));

    Application app;

    try {
        app.run();
    }
    catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}