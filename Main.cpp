#include "Common.h"

int main() {
    Application app;

    MaterialID glass = app.createMaterial({.type = MaterialType::Glass});
    MaterialID metal = app.createMaterial({.type = MaterialType::Metal});

    Element viewport("Viewport", -0.9, -0.9, 1.0, 1.0, 0.929411, 0.631372, 0.941176, {1.0, 1.0});

    Element navigation("Navigation", -1.0, -0.9, -0.9, 1.0, 0.560784, 0.721568, 0.941176, {1.5, 1.0});

    Element titlebar("Titlebar", -1.0, -1.0, 1.0, -0.9, 0.541176, 0.729411, 0.698039, {1.0, 1.5});

    viewport.setGeometry({
        .thickness = 40.0f,
        .heightExponent = 2.0f,
        .edgeSharpness = 3
    });

    navigation.setGeometry({
        .thickness = 60.0f,
        .heightExponent = 3.0f,
        .edgeSharpness = 1
    });

    titlebar.setGeometry({
        .thickness = 25.0f,
        .heightExponent = 2.0f,
        .edgeSharpness = 1
    });

    viewport.setMaterial(glass);
    navigation.setMaterial(metal);
    titlebar.setMaterial(metal);

    EM.addElement(viewport);
    EM.addElement(navigation);
    EM.addElement(titlebar);

    try {
        app.run();
    }
    catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}