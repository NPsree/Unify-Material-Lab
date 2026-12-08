#include "Common.h"

// int main() {
//     Application app;


//     // ===================================================
//     // GLASS MATERIALS
//     // ===================================================

//     MaterialID glass = app.createMaterial({
//         .type = MaterialType::Glass,
//         .glass = {
//             .refractiveIndex = 1.5f,
//             .dispersion = 0.012f,
//             .blurStrength = 1.5f,
//             .tint = {0.2f, 0.7f, 1.0f},
//             .absorptionStrength = 0.000005f,
//             .reflectionStrength = 3.0f
//         }
//     });

//     MaterialID glass_green = app.createMaterial({
//         .type = MaterialType::Glass,
//         .glass = {
//             .dispersion = 0.1f,
//             .blurStrength = .7f,
//             .blurPower = 6.0f,
//             .tint = {0.3f, 1.0f, 0.1f},
//             .absorptionStrength = 0.3f,
//             .absorptionPower = 3.0f,
//             .reflectionStrength = 5.0f
//         },
//         .roughness = 0.0
//     });

//     MaterialID glass_pink = app.createMaterial({
//         .type = MaterialType::Glass,
//         .glass = {
//             .refractiveIndex = 1.33f,
//             .dispersion = 0.005f,
//             .spectralSamples = 6,
//             .blurStrength = 0.4f,
//             .absorptionStrength = 0.3f,
//             .absorptionPower = 4.5f
//         },
//         .roughness = 0.0
//     });

//     MaterialID glass_gold = app.createMaterial({
//         .type = MaterialType::Glass,
//         .glass = {
//             .dispersion = 0.1f,
//             .blurStrength = 0.5f,
//             .tint = {1.0f, 0.71f, 0.29f},
//             .absorptionStrength = 0.003f,
//             .absorptionPower = 13.0f
//         },
//         .roughness = 0.0
//     });

//     // ===================================================
//     // METALLIC MATERIALS
//     // ===================================================

//     MaterialID green_metal = app.createMaterial({
//         .type = MaterialType::Metal,
//         .metal = {
//             .reflectance = {0.3f, 1.0f, 0.1f}
//         },
//         .roughness = 0.0
//     });

//     MaterialID pink_metal = app.createMaterial({
//         .type = MaterialType::Metal,
//         .metal = {
//             .reflectance = {1.0f, 0.33f, 0.799f}
//         },
//         .roughness = 0.0
//     });

//     MaterialID gold = app.createMaterial({
//         .type = MaterialType::Metal,
//         .metal = {
//             .reflectance = {1.0f, 0.71f, 0.29f}
//         },
//         .roughness = 0.0
//     });

//     MaterialID silver = app.createMaterial({
//         .type = MaterialType::Metal,
//         .metal = {
//             .reflectance = {0.95f, 0.95f, 0.95f}
//         }
//     });

//     // ===================================================
//     // IRIDESCENT MATERIALS
//     // ===================================================

//     MaterialID pearl = app.createMaterial({
//         .type = MaterialType::Iridescent,
//         .iridescent = {
//             .filmMu = 1.8f,
//             .substrateMu = 1.3f,
//             .reflectionStrength = 5.8f,
//             .transmissionStrength = 0.75f,
//             .backgroundGap = 50.0f,
//             .blurLevel = 4.0f,
//             .spectralSamples = 6,
//             .film = {
//                 .baseThickness = 262.5f,
//                 .amplitude = 50.0f,
//                 .frequency = 4.0f,
//                 .speed = 0.55f,
//                 .seed = 42
//             }
//         },
//         .disturbance = {
//             .type = DisturbanceType::Marble,
//             .d_f = 0.15f,
//             .d_o = 0.0f,
//             .frequency = 5.0f,
//             .turbulence = 2.5f,
//             .speed = 0.15f,
//             .seed = 71
//         },
//         .roughness = 0.4f
//     });

//     // ===================================================
//     // MATMAPS
//     // ===================================================

//     float blend = 3.0;
//     float f = 0.2;
//     float o = 0.0;
//     float w = 0.05;

//     MatMapID cow_green = app.createMatMap({
//         .type = MatMapType::Cow,
//         .baseMaterial = glass_green,
//         .patchMaterial = green_metal,
//         .boundaryBlendWidth = blend,
//         .emboss = {
//             .enabled = true,
//             .e_f = f,
//             .e_o = o,
//             .bevelWidth = w
//         },
//         .cow = {
//             .frequency = 5.0f,
//             .threshold = 0.5f,
//             .irregularity = 0.1f,
//             .speed = 0.025f,
//             .seed = 42
//         }
//     });

//     MatMapID cow_pink = app.createMatMap({
//         .type = MatMapType::Cow,
//         .baseMaterial = glass_pink,
//         .patchMaterial = glass_green,
//         .boundaryBlendWidth = blend,
//         .emboss = {
//             .enabled = true,
//             .e_f = f,
//             .e_o = o,
//             .bevelWidth = w
//         },
//         .cow = {
//             .frequency = 5.0f,
//             .threshold = 0.5f,
//             .irregularity = 0.1f,
//             .speed = 0.25f,
//             .seed = 42
//         }
//     });

//     MatMapID cow_gold = app.createMatMap({
//         .type = MatMapType::Cow,
//         .baseMaterial = glass_gold,
//         .patchMaterial = gold,
//         .boundaryBlendWidth = blend,
//         .emboss = {
//             .enabled = true,
//             .e_f = f,
//             .e_o = o,
//             .bevelWidth = 3*w
//         },
//         .cow = {
//             .frequency = 5.0f,
//             .threshold = 0.5f,
//             .irregularity = 0.1f,
//             .speed = 0.025f,
//             .seed = 42
//         }
//     });

//     MatMapID cow = app.createMatMap({
//         .type = MatMapType::Cow,
//         .baseMaterial = glass,
//         .patchMaterial = gold,
//         .boundaryBlendWidth = blend,
//         .cow = {
//             .frequency = 5.0f,
//             .threshold = 0.6f,
//             .irregularity = 0.25f,
//             .speed = 0.25f,
//             .seed = 42
//         }
//     });

//     MatMapID ladybug = app.createMatMap({
//         .type = MatMapType::Ladybug,
//         .baseMaterial = glass_pink,
//         .patchMaterial = glass_green,
//         .boundaryBlendWidth = 2.0f,
//         .emboss = {
//             .enabled = true,
//             .e_f = 0.2f,
//             .e_o = 0.1f,
//             .bevelWidth = 0.05f
//         },
//         .ladybug = {
//             .frequency = 7.0f,
//             .radius = 0.27f,
//             .jitter = 0.08f,
//             .speed = 0.0f,
//             .seed = 42
//         }
//     });

//     MatMapID marble = app.createMatMap({
//         .type = MatMapType::Marble,
//         .baseMaterial = glass_green,
//         .patchMaterial = gold,
//         .boundaryBlendWidth = 2.0f,
//         .emboss = {
//             .enabled = true,
//             .e_f = f,
//             .e_o = o,
//             .bevelWidth = 5 * w
//         },
//         .marble = {
//             .frequency = 7.0f,
//             .veinWidth = 0.36f,
//             .turbulence = 5.0f,
//             .speed = 0.1f,
//             .seed = 42
//         }
//     });

//     MatMapID marble_pink = app.createMatMap({
//         .type = MatMapType::Marble,
//         .baseMaterial = glass_pink,
//         .patchMaterial = pink_metal,
//         .boundaryBlendWidth = 2.0f,
//         .emboss = {
//             .enabled = true,
//             .e_f = f,
//             .e_o = o,
//             .bevelWidth = 25 * w
//         },
//         .marble = {
//             .frequency = 5.0f,
//             .veinWidth = 0.26f,
//             .turbulence = 3.5f,
//             .speed = 0.1f,
//             .seed = 42
//         }
//     });

//     MatMapID pmap = app.createMatMap({
//         .type = MatMapType::Marble,
//         .baseMaterial = pink_metal,
//         .patchMaterial = pearl,
//         .boundaryBlendWidth = 2.0f,
//         .disturbanceBlendWidth = 1.75f,
//         .emboss = {
//             .enabled = true,
//             .e_f = 3 * f,
//             .e_o = o,
//             .bevelWidth = 25 * w
//         },
//         .marble = {
//             .frequency = 5.0f,
//             .veinWidth = 0.26f,
//             .turbulence = 3.5f,
//             .speed = 0.1f,
//             .seed = 42
//         }
//     });
   

//     // ===================================================
//     // ELEMENTS
//     // ===================================================

//     Element viewport("Viewport", -0.6, -0.5, 1.0, 1.0, 0.929411, 0.631372, 0.941176, {1.0, 1.0});
//     Element navigation("Navigation", -1.2, -0.5, -0.7, 1.0, 0.560784, 0.721568, 0.941176, {1.3, 1.0});
//     Element titlebar("Titlebar", -1.0, -1.2, 1.0, -0.7, 0.541176, 0.729411, 0.698039, {1.0, 1.3});
//     Element bar("Bar", -1.0, -0.7, 1.0, -0.5, 0.541176, 0.729411, 0.698039, {1.0, 1.3});

//     // Element viewport("Viewport", -0.9, -0.8, 0.2, 0.5, 1.0, 1.0, 1.0, {1.0, 1.0});
//     // Element navigation("Navigation", -0.6, -0.5, 0.5, 0.8, 1.0, 1.0, 1.0, {1.0, 1.0});
//     // Element titlebar("Titlebar", -0.3, -0.8, 0.8, 0.5, 1.0, 1.0, 1.0, {1.0, 1.0});
//     // Element bar("Bar", 0.0, -0.3, 0.9, 0.9, 1.0, 1.0, 1.0, {1.0, 1.0});

//     viewport.setGeometry({
//         .thickness = 93.0f,
//         .heightExponent = 2.0f,
//         .edgeSharpness = 2
//     });

//     navigation.setGeometry({
//         .thickness = 60.0f,
//         .heightExponent = 2.0f,
//         .edgeSharpness = 2
//     });

//     titlebar.setGeometry({
//         .thickness = 60.0f,
//         .heightExponent = 2.0f,
//         .edgeSharpness = 2
//     });

//     bar.setGeometry({
//         .thickness = 60.0f,
//         .heightExponent = 2.0f,
//         .edgeSharpness = 2
//     });

//     // viewport.setMaterial(pearl);
//     // viewport.setMatMap(pmap);
//     // navigation.setMatMap(marble_pink);
//     // titlebar.setMatMap(cow_green);
//     // bar.setMatMap(cow_gold);

//     viewport.setMaterial(gold);
//     navigation.setMaterial(glass);
//     titlebar.setMaterial(glass_green);
//     bar.setMaterial(pearl);


//     viewport.setRipple({
//         .amplitude = 0.65f,
//         .c_f = 0.9f
//     });

//     navigation.setRipple({
//         .amp_d = 15.0,
//         .c_d = 0.0003
//     });

//     titlebar.setRipple({
//         .amplitude = 0.65f,
//         .v_wave = 160.0f,
//         .timeScale = 2.0f
//     });

//     viewport.setDisturbance({
//         // .type = DisturbanceType::Marble,
//         // .d_f = 0.15f,
//         // .d_o = 0.0f,
//         // .frequency = 5.0f,
//         // .turbulence = 2.5f,
//         // .speed = 0.15f,
//         // .seed = 71
//     });

//     navigation.setDisturbance({
//         .type = DisturbanceType::GradientNoise,
//         .d_f = 0.05f,
//         .d_o = 0.1f,
//         .frequency = 4.0f,
//         .speed = 0.2f
//     });

//     EM.addElement(viewport);
//     EM.addElement(navigation);
//     EM.addElement(titlebar);
//     EM.addElement(bar);


//     try {
//         app.run();
//     }
//     catch (const std::exception& e) {
//         std::cerr << e.what() << std::endl;
//         return EXIT_FAILURE;
//     }

//     return EXIT_SUCCESS;
// }

int main() {
    Application app;

    MaterialID glass = app.createMaterial({
        .type = MaterialType::Glass,
        .glass = {
            .refractiveIndex = 1.5f,
            .dispersion = 0.007f,
            .backgroundGap = 8.0f,
            .spectralSamples = 6,
            .tint = {0.75f, 0.9f, 1.0f},
            .absorptionStrength = 0.04f,
            .reflectionStrength = 3.0f
        }
    });

    MaterialID metal = app.createMaterial({
        .type = MaterialType::Metal,
        .metal = {
            .reflectance = {0.95f, 0.85f, 0.65f}
        }
    });

    constexpr int columns = 6;
    constexpr int rows = 4;

    for (int y = 0; y < rows; y++) {
        for (int x = 0; x < columns; x++) {
            float x1 = -0.86f + x * 0.30f;
            float y1 = -0.81f + y * 0.44f;

            Element element("Tile " + std::to_string(y * columns + x), x1, y1, x1 + 0.22f, y1 + 0.30f, 1.0f, 1.0f, 1.0f, {1.0f, 1.0f});

            element.setGeometry({
                .thickness = 12.0f,
                .heightExponent = 2.0f,
                .edgeSharpness = 3
            });

            element.setRipple({
                .enabled = false
            });

            element.setMaterial(metal);

            EM.addElement(element);
        }
    }

    try {
        app.run();
    }
    catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}