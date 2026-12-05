#include "Common.h"

int main() {
    Application app;

    MaterialID glass = app.createMaterial({
        .type = MaterialType::Glass,
        .glass = {
            .refractiveIndex = 1.5f,
            .dispersion = 0.012f,
            .blurStrength = 1.5f,
            .tint = {0.2f, 0.7f, 1.0f},
            .absorptionStrength = 0.000005f,
            .reflectionStrength = 3.0f
        }
    });

    MaterialID glass_green = app.createMaterial({
        .type = MaterialType::Glass,
        .glass = {
            .dispersion = 0.1f,
            .blurStrength = 1.5f,
            .blurPower = 6.0f,
            .tint = {0.3f, 1.0f, 0.1f},
            .absorptionStrength = 0.00000005f,
            .absorptionPower = 3.0f,
            .reflectionStrength = 0.0f
        }
    });

    MaterialID gold = app.createMaterial({
        .type = MaterialType::Metal,
        .metal = {
            .reflectance = {1.0f, 0.71f, 0.29f}
        }
    });

    MaterialID silver = app.createMaterial({
        .type = MaterialType::Metal,
        .metal = {
            .reflectance = {0.95f, 0.95f, 0.95f}
        }
    });

    MatMapID cow = app.createMatMap({
        .type = MatMapType::Cow,
        .baseMaterial = glass,
        .patchMaterial = gold
    });

    Element viewport("Viewport", -0.9, -0.9, 1.0, 1.0, 0.929411, 0.631372, 0.941176, {1.0, 1.0});

    Element navigation("Navigation", -1.0, -0.9, -0.9, 1.0, 0.560784, 0.721568, 0.941176, {1.5, 1.0});

    Element titlebar("Titlebar", -1.0, -1.5, 1.0, -0.9, 0.541176, 0.729411, 0.698039, {1.0, 1.5});

    viewport.setGeometry({
        .thickness = 60.0f,
        .heightExponent = 2.0f,
        .edgeSharpness = 3
    });

    navigation.setGeometry({
        .thickness = 60.0f,
        .heightExponent = 2.0f,
        .edgeSharpness = 1
    });

    titlebar.setGeometry({
        .thickness = 60.0f,
        .heightExponent = 2.0f,
        .edgeSharpness = 3
    });

    // viewport.setMaterial(glass);
    viewport.setMatMap(cow);
    navigation.setMaterial(gold);
    titlebar.setMaterial(glass_green);

    viewport.setRipple({
        .amplitude = 0.65f,
        .c_f = 0.9f
    });

    // navigation.setRipple({
    //     .enabled = false
    // });

    titlebar.setRipple({
        .amplitude = 2.3f,
        .v_wave = 160.0f,
        .timeScale = 2.0f
    });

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