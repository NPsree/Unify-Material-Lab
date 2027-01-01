#include "Common.h"
#include "DisturbanceProperties.h"

int main() {
    Application app;

    const char* elementDisturbanceEnv = std::getenv("UNIFY_ELEMENT_DISTURBANCE");
    const char* materialDisturbanceEnv = std::getenv("UNIFY_MATERIAL_DISTURBANCE");
    const char* dualDisturbanceEnv = std::getenv("UNIFY_DUAL_MATERIAL_DISTURBANCE");

    bool elementDisturbanceEnabled = elementDisturbanceEnv && std::strcmp(elementDisturbanceEnv, "1") == 0;
    bool materialDisturbanceEnabled = materialDisturbanceEnv && std::strcmp(materialDisturbanceEnv, "1") == 0;
    bool dualDisturbanceEnabled = dualDisturbanceEnv && std::strcmp(dualDisturbanceEnv, "1") == 0;
    
    // ===================================================
    // GLASS MATERIALS
    // ===================================================

    MaterialID glass = app.createMaterial({
        .type = MaterialType::Glass,
        .glass = {
            .refractiveIndex = 2.3f,
            .dispersion = 0.009f,
            .spectralSamples = 18,
            .blurStrength = .5f,
            .blurPower = 6.0f,
            .tint = {0.2f, 0.7f, 1.0f},
            .absorptionStrength = 0.000005f,
            .reflectionStrength = 2.0f
        }
    });

    MaterialID glass_green = app.createMaterial({
        .type = MaterialType::Glass,
        .glass = {
            .dispersion = 0.1f,
            .spectralSamples = 18,
            .blurStrength = .7f,
            .blurPower = 6.0f,
            .tint = {0.3f, 1.0f, 0.1f},
            .absorptionStrength = 0.3f,
            .absorptionPower = 3.0f,
            .reflectionStrength = 5.0f
        },
        .roughness = 0.0
    });

    MaterialID glass_pink = app.createMaterial({
        .type = MaterialType::Glass,
        .glass = {
            .refractiveIndex = 1.33f,
            .dispersion = 0.005f,
            .spectralSamples = 18,
            .blurStrength = 0.4f,
            .absorptionStrength = 0.3f,
            .absorptionPower = 4.5f
        },
        .roughness = 0.0
    });

    MaterialID glass_gold = app.createMaterial({
        .type = MaterialType::Glass,
        .glass = {
            .dispersion = 0.1f,
            .spectralSamples = 18,
            .blurStrength = 0.5f,
            .tint = {1.0f, 0.71f, 0.29f},
            .absorptionStrength = 0.003f,
            .absorptionPower = 13.0f
        },
        .roughness = 0.0
    });

    MaterialID glass_black = app.createMaterial({
        .type = MaterialType::Glass,
        .glass = {
            .refractiveIndex = 1.33f,
            .dispersion = 0.005f,
            .spectralSamples = 18,
            .blurStrength = 0.4f,
            .tint = {0.0f, 0.0f, 0.0f},
            .absorptionStrength = 0.5f,
            .absorptionPower = 4.5f
        },
        .roughness = 0.0
    });

    // ===================================================
    // METALLIC MATERIALS
    // ===================================================

    MaterialID green_metal = app.createMaterial({
        .type = MaterialType::Metal,
        .metal = {
            .reflectance = {0.3f, 1.0f, 0.1f}
        },
        .roughness = 0.0
    });

    MaterialID pink_metal = app.createMaterial({
        .type = MaterialType::Metal,
        .metal = {
            .reflectance = {1.0f, 0.33f, 0.799f}
        },
        .disturbance = {
            .type = materialDisturbanceEnabled && dualDisturbanceEnabled ? DisturbanceType::GradientNoise : DisturbanceType::None,
            .d_f = 0.05f,
            .d_o = 0.1f,
            .frequency = 4.0f,
            .turbulence = 2.5f,
            .speed = 0.2f,
            .seed = 42
        },
        .roughness = 0.0
    });

    MaterialID gold = app.createMaterial({
        .type = MaterialType::Metal,
        .metal = {
            .reflectance = {1.0f, 0.71f, 0.29f}
        },
        .roughness = 0.0
    });

    MaterialID silver = app.createMaterial({
        .type = MaterialType::Metal,
        .metal = {
            .reflectance = {0.95f, 0.95f, 0.95f}
        }
    });

    MaterialID black_metal_rough = app.createMaterial({
        .type = MaterialType::Metal,
        .metal = {
            .reflectance = {0.01f, 0.01f, 0.01f}
        },
        .disturbance = {
            // .type = materialDisturbanceEnabled && dualDisturbanceEnabled ? DisturbanceType::GradientNoise : DisturbanceType::None,
            .type = DisturbanceType::Marble,
            .d_f = 0.05f,
            .d_o = 0.1f,
            .frequency = 4.0f,
            .turbulence = 2.5f,
            .speed = 0.2f,
            .seed = 42
        },
        .roughness = 0.7
    });

    MaterialID black_metal = app.createMaterial({
        .type = MaterialType::Metal,
        .metal = {
            .reflectance = {0.15f, 0.15f, 0.15f}
        },
        .disturbance = {
            // .type = materialDisturbanceEnabled && dualDisturbanceEnabled ? DisturbanceType::GradientNoise : DisturbanceType::None,
            .type = DisturbanceType::Marble,
            .d_f = 0.15f,
            .d_o = 0.1f,
            .frequency = 12.0f,
            .turbulence = 3.5f,
            .speed = 0.5f,
            .seed = 42
        },
        .roughness = 0.0
    });

    // ===================================================
    // IRIDESCENT MATERIALS
    // ===================================================

    MaterialID pearl = app.createMaterial({
        .type = MaterialType::Iridescent,
        .iridescent = {
            .filmMu = 1.8f,
            .substrateMu = 1.3f,
            .reflectionStrength = 5.8f,
            .transmissionStrength = 0.75f,
            .backgroundGap = 50.0f,
            .blurLevel = 4.0f,
            .spectralSamples = 6,
            .film = {
                .baseThickness = 262.5f,
                .amplitude = 50.0f,
                .frequency = 4.0f,
                .speed = 0.55f,
                .seed = 42
            }
        },
        .disturbance = {
            .type = materialDisturbanceEnabled ? DisturbanceType::Marble : DisturbanceType::None,
            .d_f = 0.15f,
            .d_o = 0.0f,
            .frequency = 5.0f,
            .turbulence = 2.5f,
            .speed = 0.15f,
            .seed = 71
        },
        .roughness = 0.4f
    });

    // ===================================================
    // PAPER MATERIALS
    // ===================================================

    MaterialID paper = app.createMaterial({
        .type = MaterialType::Paper,
        .paper = {
            .startColour = {0.34f, 0.018f, 0.038f},
            .endColour = {0.055f, 0.003f, 0.009f},
            .grain = 0.035f,
            .environmentStrength = 6.0f,
            .fibres = 1.0f,
            .sheen = 2.85f
        },
        .roughness = 0.9f
    });

    // ===================================================
    // MATMAPS
    // ===================================================

    float blend = 3.0;
    float f = 0.2;
    float o = 0.0;
    float w = 0.05;

    MatMapID cow_green = app.createMatMap({
        .type = MatMapType::Cow,
        .baseMaterial = glass_green,
        .patchMaterial = green_metal,
        .boundaryBlendWidth = blend,
        .emboss = {
            .enabled = true,
            .e_f = f,
            .e_o = o,
            .bevelWidth = w
        },
        .cow = {
            .frequency = 5.0f,
            .threshold = 0.5f,
            .irregularity = 0.1f,
            .speed = 0.025f,
            .seed = 42
        }
    });

    MatMapID cow_pink = app.createMatMap({
        .type = MatMapType::Cow,
        .baseMaterial = glass_pink,
        .patchMaterial = glass_green,
        .boundaryBlendWidth = blend,
        .emboss = {
            .enabled = true,
            .e_f = f,
            .e_o = o,
            .bevelWidth = w
        },
        .cow = {
            .frequency = 5.0f,
            .threshold = 0.5f,
            .irregularity = 0.1f,
            .speed = 0.25f,
            .seed = 42
        }
    });

    MatMapID cow_gold = app.createMatMap({
        .type = MatMapType::Cow,
        .baseMaterial = glass_gold,
        .patchMaterial = gold,
        .boundaryBlendWidth = blend,
        .emboss = {
            .enabled = true,
            .e_f = f,
            .e_o = o,
            .bevelWidth = 3*w
        },
        .cow = {
            .frequency = 5.0f,
            .threshold = 0.5f,
            .irregularity = 0.1f,
            .speed = 0.025f,
            .seed = 42
        }
    });

    MatMapID cow = app.createMatMap({
        .type = MatMapType::Cow,
        .baseMaterial = glass,
        .patchMaterial = gold,
        .boundaryBlendWidth = blend,
        .cow = {
            .frequency = 5.0f,
            .threshold = 0.6f,
            .irregularity = 0.25f,
            .speed = 0.25f,
            .seed = 42
        }
    });

    MatMapID ladybug = app.createMatMap({
        .type = MatMapType::Ladybug,
        .baseMaterial = glass_pink,
        .patchMaterial = glass_green,
        .boundaryBlendWidth = 5.0f,
        .emboss = {
            .enabled = true,
            .e_f = 0.1f,
            .e_o = 0.0f,
            .bevelWidth = 0.15f
        },
        .ladybug = {
            .frequency = 7.0f,
            .radius = 0.27f,
            .jitter = 0.08f,
            .speed = 0.0f,
            .seed = 42
        }
    });

    MatMapID miraculous = app.createMatMap({
        .type = MatMapType::Ladybug,
        .baseMaterial = paper,
        .patchMaterial = black_metal_rough,
        .boundaryBlendWidth = 5.0f,
        .emboss = {
            .enabled = true,
            .e_f = 0.0f,
            .e_o = 0.03813f,//0.1752f,
            .bevelWidth = 0.20f
        },
        .ladybug = {
            .frequency = 7.0f,
            .radius = 0.27f,
            .jitter = 0.08f,
            .speed = 0.0f,
            .seed = 42
        }
    });

    MatMapID marble = app.createMatMap({
        .type = MatMapType::Marble,
        .baseMaterial = glass_green,
        .patchMaterial = gold,
        .boundaryBlendWidth = 2.0f,
        .emboss = {
            .enabled = true,
            .e_f = f,
            .e_o = o,
            .bevelWidth = 5 * w
        },
        .marble = {
            .frequency = 7.0f,
            .veinWidth = 0.36f,
            .turbulence = 5.0f,
            .speed = 0.1f,
            .seed = 42
        }
    });

    MatMapID marble_pink = app.createMatMap({
        .type = MatMapType::Marble,
        .baseMaterial = glass_pink,
        .patchMaterial = pink_metal,
        .boundaryBlendWidth = 2.0f,
        .emboss = {
            .enabled = true,
            .e_f = f,
            .e_o = o,
            .bevelWidth = 25 * w
        },
        .marble = {
            .frequency = 5.0f,
            .veinWidth = 0.26f,
            .turbulence = 3.5f,
            .speed = 0.1f,
            .seed = 42
        }
    });

    MatMapID pmap = app.createMatMap({
        .type = MatMapType::Marble,
        .baseMaterial = pink_metal,
        .patchMaterial = pearl,
        .boundaryBlendWidth = 2.1f,
        .disturbanceBlendWidth = 2.1f,
        .emboss = {
            .enabled = true,
            .e_f = 3 * f,
            .e_o = o,
            .bevelWidth = 25 * w
        },
        .marble = {
            .frequency = 5.0f,
            .veinWidth = 0.26f,
            .turbulence = 3.5f,
            .speed = 0.1f,
            .seed = 42
        }
    });

    MatMapID marble_black = app.createMatMap({
        .type = MatMapType::Marble,
        .baseMaterial = black_metal_rough,
        .patchMaterial = black_metal,
        .boundaryBlendWidth = 2.0f,
        .emboss = {
            .enabled = true,
            .e_f = 2 * f,
            .e_o = o,
            .bevelWidth = 25 * w
        },
        .marble = {
            .frequency = 5.0f,
            .veinWidth = 0.26f,
            .turbulence = 3.5f,
            .speed = 0.1f,
            .seed = 42
        }
    });
   

    // ===================================================
    // ALL-MATERIAL SHOWCASE
    // ===================================================

    const char* showcaseEnv = std::getenv("UNIFY_SHOWCASE");

    if (showcaseEnv && std::strcmp(showcaseEnv, "1") == 0) {

        // PAPER VARIANTS

        auto createPaper = [&](std::array<float, 3> start, std::array<float, 3> end, float fibres, float sheen, float roughness) {
            return app.createMaterial({
                .type = MaterialType::Paper,
                .paper = {
                    .startColour = start,
                    .endColour = end,
                    .grain = 0.035f,
                    .environmentStrength = 4.0f,
                    .fibres = fibres,
                    .sheen = sheen
                },
                .roughness = roughness
            });
        };

        MaterialID paper_plain = createPaper({0.34f, 0.018f, 0.038f}, {0.055f, 0.003f, 0.009f}, 1.0f, 0.0f, 0.9f);
        MaterialID grass = createPaper({0.018f, 0.14f, 0.038f}, {0.003f, 0.055f, 0.009f}, 1.0f, 2.85f, 0.9f);
        MaterialID dirt = createPaper({0.102f, 0.051f, 0.027f}, {0.033f, 0.017f, 0.009f}, 0.0f, 0.0f, 1.9f);

        // PLASTIC VARIANTS

        auto createPlastic = [&](std::array<float, 3> colour, float roughness, float strength, float falloff, float translucency, float blur, float power = 3.0f) {
            return app.createMaterial({
                .type = MaterialType::Plastic,
                .plastic = {
                    .colour = colour,
                    .refractiveIndex = 1.49f,
                    .reflectionStrength = 2.0f,
                    .environmentStrength = 4.0f,
                    .scatteringStrength = strength,
                    .scatteringFalloff = falloff,
                    .translucency = translucency,
                    .blurLevel = blur,
                    .blurPower = power
                },
                .roughness = roughness
            });
        };

        MaterialID cherry = createPlastic({0.65f, 0.012f, 0.035f}, 0.55f, 7.5f, 4.8f, 0.95f, 3.3f, 3.2f);
        MaterialID ivory = createPlastic({0.85f, 0.77f, 0.62f}, 0.25f, 1.5f, 3.0f, 0.65f, 4.0f);
        MaterialID cobalt = createPlastic({0.012f, 0.065f, 0.65f}, 0.50f, 3.0f, 2.8f, 0.90f, 1.0f);
        MaterialID graphite = createPlastic({0.018f, 0.021f, 0.028f}, 0.85f, 0.0f, 3.4f, 0.0f, 0.0f);

        // COATING VARIANTS

        MaterialProperties goldBase{};
        goldBase.type = MaterialType::Metal;
        goldBase.metal.reflectance = {1.0f, 0.71f, 0.29f};
        goldBase.metal.reflectionStrength = 1.0f;
        goldBase.roughness = 0.32f;

        MaterialID bareGold = app.createMaterial(goldBase);

        goldBase.coating = {
            .type = CoatingType::Clear,
            .coverage = 1.0f,
            .refractiveIndex = 1.52f,
            .roughness = 0.02f,
            .reflectionStrength = 5.0f
        };

        MaterialID clearGold = app.createMaterial(goldBase);

        goldBase.coating = {
            .type = CoatingType::ThinFilm,
            .coverage = 1.0f,
            .refractiveIndex = 2.0f,
            .roughness = 0.02f,
            .reflectionStrength = 0.7f,
            .substrateMu = 1.3f,
            .spectralSamples = 64,
            .film = {
                .baseThickness = 350.0f,
                .amplitude = 180.0f,
                .frequency = 4.0f,
                .speed = 0.0f,
                .phase = 7.43f,
                .seed = 314159265
            }
        };

        MaterialID filmGold = app.createMaterial(goldBase);

        goldBase.roughness = 0.0f;

        MaterialID lacqueredGold = app.createMaterial(goldBase);

        MaterialID coatedGlass = app.createMaterial({
            .type = MaterialType::Glass,
            .glass = {
                .refractiveIndex = 1.3f,
                .dispersion = 0.0f,
                .backgroundGap = 50.0f,
                .spectralSamples = 6,
                .blurStrength = 4.0f,
                .blurPower = 3.0f,
                .tint = {1.0f, 1.0f, 1.0f},
                .absorptionStrength = 0.0f,
                .reflectionStrength = 0.0f
            },
            .roughness = 0.0f,
            .coating = {
                .type = CoatingType::ThinFilm,
                .coverage = 1.0f,
                .refractiveIndex = 1.8f,
                .roughness = 0.4f,
                .reflectionStrength = 5.8f,
                .substrateMu = 1.3f,
                .spectralSamples = 64,
                .film = {
                    .baseThickness = 262.5f,
                    .amplitude = 50.0f,
                    .frequency = 4.0f,
                    .speed = 0.55f,
                    .seed = 42
                }
            }
        });

        // ADDITIONAL MATMAPS

        MatMapID obsidian = app.createMatMap({
            .type = MatMapType::Ladybug,
            .baseMaterial = glass_black,
            .patchMaterial = silver,
            .boundaryBlendWidth = 2.0f,
            .emboss = {.enabled = true, .e_f = 0.05f, .e_o = 0.0f, .bevelWidth = 0.12f},
            .ladybug = {.frequency = 5.0f, .radius = 0.27f, .jitter = 0.06f, .speed = 0.0f, .seed = 31}
        });

        MatMapID candy = app.createMatMap({
            .type = MatMapType::Ladybug,
            .baseMaterial = cherry,
            .patchMaterial = ivory,
            .boundaryBlendWidth = 2.0f,
            .ladybug = {.frequency = 5.0f, .radius = 0.30f, .jitter = 0.08f, .speed = 0.0f, .seed = 54}
        });

        MatMapID cobalt_carbon = app.createMatMap({
            .type = MatMapType::Cow,
            .baseMaterial = cobalt,
            .patchMaterial = graphite,
            .boundaryBlendWidth = 2.0f,
            .cow = {.frequency = 4.0f, .threshold = 0.5f, .irregularity = 0.15f, .speed = 0.0f, .seed = 71}
        });

        MatMapID foil = app.createMatMap({
            .type = MatMapType::Marble,
            .baseMaterial = paper_plain,
            .patchMaterial = lacqueredGold,
            .boundaryBlendWidth = 1.0f,
            .emboss = {.enabled = true, .e_f = 0.08f, .e_o = 0.0f, .bevelWidth = 0.32f},
            .marble = {.frequency = 6.0f, .veinWidth = 0.16f, .turbulence = 3.4f, .speed = 0.0f, .seed = 42}
        });

        MatMapID lawn = app.createMatMap({
            .type = MatMapType::Marble,
            .baseMaterial = grass,
            .patchMaterial = dirt,
            .boundaryBlendWidth = 1.0f,
            .emboss = {.enabled = true, .e_f = 0.08f, .e_o = 0.0f, .bevelWidth = 0.32f},
            .marble = {.frequency = 6.0f, .veinWidth = 0.26f, .turbulence = 3.4f, .speed = 0.0f, .seed = 42}
        });

        // ELEMENT GENERATION

        auto makeTile = [&](const char* name, int column, int row) {
            float x = -0.72f + 0.48f * column;
            float y = -0.72f + 0.48f * row;

            Element e(name, x - 0.175f, y - 0.16f, x + 0.175f, y + 0.16f, 1.0f, 1.0f, 1.0f, {1.0f, 1.0f});

            e.setGeometry({
                .thickness = 55.0f,
                .heightExponent = 2.0f,
                .edgeSharpness = 2.0f,
                .curvature = 1.0f
            });

            e.setRipple({
                .amplitude = 0.47f,
                .c_f = 0.74f
            });

            return e;
        };

        auto addMaterial = [&](const char* name, int column, int row, MaterialID id) {
            Element e = makeTile(name, column, row);
            e.setMaterial(id);
            EM.addElement(e);
        };

        auto addMap = [&](const char* name, int column, int row, MatMapID id) {
            Element e = makeTile(name, column, row);
            e.setMatMap(id);
            EM.addElement(e);
        };

        // BACKDROP-DEPENDENT ELEMENTS

        addMaterial("Crystal",         0, 0, glass);
        addMap("Emerald Cow",          1, 0, cow_green);
        addMap("Rose Marble",          2, 0, marble_pink);
        addMap("Amber Cow",            3, 0, cow_gold);

        addMap("Obsidian Silver",      0, 1, obsidian);
        addMaterial("Pearl",           1, 1, pearl);
        addMaterial("Coated Crystal",  2, 1, coatedGlass);
        addMap("Cherry Ivory",         3, 1, candy);

        addMap("Cobalt Carbon",        0, 2, cobalt_carbon);

        // OPAQUE ELEMENTS

        addMaterial("Crimson Velvet",  1, 2, paper);
        addMap("Gold Foil",            2, 2, foil);
        addMap("Forest",               3, 2, lawn);

        addMap("Black Marble",         0, 3, marble_black);
        addMaterial("Bare Gold",       1, 3, bareGold);
        addMaterial("Clear Gold",      2, 3, clearGold);
        addMaterial("Thin Film Gold",  3, 3, filmGold);

        try {
            app.run();
        }
        catch (const std::exception& e) {
            std::cerr << e.what() << std::endl;
            return EXIT_FAILURE;
        }

        return EXIT_SUCCESS;
    }


    // ===================================================
    // ELEMENTS
    // ===================================================

    Element viewport("Viewport", -0.6, -0.5, 1.0, 1.0, 0.929411, 0.631372, 0.941176, {1.0, 1.0});
    Element navigation("Navigation", -1.2, -0.5, -0.5, 1.0, 0.560784, 0.721568, 0.941176, {1.3, 1.0});
    Element titlebar("Titlebar", -1.0, -1.0, 1.0, -0.7, 0.541176, 0.729411, 0.698039, {1.0, 1.3});
    Element bar("Bar", -1.0, -0.7, 1.0, -0.5, 0.541176, 0.729411, 0.698039, {1.0, 1.3});

    // Element viewport("Viewport", -0.9, -0.8, 0.2, 0.5, 1.0, 1.0, 1.0, {1.0, 1.0});
    // Element navigation("Navigation", -0.6, -0.5, 0.5, 0.8, 1.0, 1.0, 1.0, {1.0, 1.0});
    // Element titlebar("Titlebar", -0.3, -0.8, 0.8, 0.5, 1.0, 1.0, 1.0, {1.0, 1.0});
    // Element bar("Bar", 0.0, -0.3, 0.9, 0.9, 1.0, 1.0, 1.0, {1.0, 1.0});

    viewport.setGeometry({
        .thickness = 55.0f,
        .heightExponent = 2.0f,
        .edgeSharpness = 1.5f,
        .curvature = 1.0f
    });

    navigation.setGeometry({
        .thickness = 60.0f,
        .heightExponent = 2.0f,
        .edgeSharpness = 1.5f,
        .curvature = 1.0f
    });

    titlebar.setGeometry({
        .thickness = 60.0f,
        .heightExponent = 2.0f,
        .edgeSharpness = 1.0f,
        .curvature = 1.0f
    });

    bar.setGeometry({
        .thickness = 60.0f,
        .heightExponent = 2.0f,
        .edgeSharpness = 1.0f,
        .curvature = 1.0f
    });

    // viewport.setMaterial(pearl);
    // viewport.setMatMap(pmap);
    // navigation.setMatMap(marble_pink);
    // titlebar.setMatMap(cow_green);
    // bar.setMatMap(cow_gold);
    // viewport.setMatMap(marble_black);

    viewport.setMaterial(glass);
    navigation.setMaterial(glass_gold);
    titlebar.setMaterial(glass_green);
    bar.setMaterial(glass_pink);

    // MatMap Benchmark
    const char* matMapBenchEnv = std::getenv("UNIFY_MATMAP_BENCHMARK");
    if (matMapBenchEnv && std::strcmp(matMapBenchEnv, "1") == 0) {
    viewport.setMatMap(miraculous);
    navigation.setMatMap(marble_pink);
    titlebar.setMatMap(cow_green);
    bar.setMatMap(cow_gold);
    }

    // Metal Benchmark
    const char* metalBenchEnv = std::getenv("UNIFY_METAL_BENCHMARK");
    if (metalBenchEnv && std::strcmp(metalBenchEnv, "1") == 0) {
        viewport.setMaterial(gold);
        navigation.setMaterial(silver);
        titlebar.setMaterial(green_metal);
        bar.setMaterial(pink_metal);
    }

    // Film Benchmark
    const char* filmBenchEnv = std::getenv("UNIFY_FILM_BENCHMARK");
    if (filmBenchEnv && std::strcmp(filmBenchEnv, "1") == 0) {
        viewport.setMaterial(pearl);
        navigation.setMaterial(pearl);
        titlebar.setMaterial(pearl);
        bar.setMaterial(pearl);
    }

    // Paper showcase
    const char* paperDemo = std::getenv("UNIFY_PAPER");
    const char* velvetDemo = std::getenv("UNIFY_VELVET");

    if (paperDemo && (std::strcmp(paperDemo, "1") == 0 || std::strcmp(paperDemo, "2") == 0)) {
        MaterialID paper = app.createMaterial({
            .type = MaterialType::Paper,
            .paper = {
                .startColour = {0.34f, 0.018f, 0.038f},
                .endColour = {0.055f, 0.003f, 0.009f},
                .grain = 0.035f,
                .environmentStrength = 4.0f,
                .fibres = 1.0f,
                .sheen = (velvetDemo && velvetDemo[0] == '1') ? 2.85f : 0.0f
            },
            .roughness = 0.9f
        });

        MaterialID grass = app.createMaterial({
            .type = MaterialType::Paper,
            .paper = {
                .startColour = {0.018f, 0.14f, 0.038f},
                .endColour = {0.003f, 0.055f, 0.009f},
                .grain = 0.035f,
                .environmentStrength = 4.0f,
                .fibres = 1.0f,
                .sheen = (velvetDemo && velvetDemo[0] == '1') ? 2.85f : 0.0f
            },
            .roughness = 0.9f
        });

        MaterialID dirt = app.createMaterial({
            .type = MaterialType::Paper,
            .paper = {
                .startColour = {0.102f, 0.051f, 0.027f},
                .endColour = {0.033f, 0.017f, 0.009f},
                .grain = 0.035f,
                .environmentStrength = 4.0f,
                .fibres = 0.0f,
                .sheen = (velvetDemo && velvetDemo[0] == '1') ? 0.0f : 0.0f
            },
            .roughness = 1.9f
        });

        viewport.setGeometry({
            .thickness = 93.0f,
            .heightExponent = 2.0f,
            .edgeSharpness = 3.0f,
            .curvature = 1.0f
        });

        titlebar.setGeometry({
            .thickness = 60.0f,
            .heightExponent = 2.0f,
            .edgeSharpness = 2.0f,
            .curvature = 0.75f
        });

        viewport.setMaterial(paper);
        navigation.setMaterial(glass_gold);
        titlebar.setMaterial(paper);
        bar.setMaterial(gold);

        if (paperDemo[0] == '2') {
            MatMapID foil = app.createMatMap({
                .type = MatMapType::Marble,
                .baseMaterial = paper,
                .patchMaterial = gold,
                .boundaryBlendWidth = 1.0f,
                .emboss = {
                    .enabled = true,
                    .e_f = 0.08f,
                    .e_o = 0.0f,
                    .bevelWidth = 0.32f
                },
                .marble = {
                    .frequency = 8.5f,
                    .veinWidth = 0.08f,
                    .turbulence = 3.4f,
                    .speed = 0.035f,
                    .seed = 42
                }
            });

            MatMapID lawn = app.createMatMap({
                .type = MatMapType::Marble,
                .baseMaterial = grass,
                .patchMaterial = dirt,
                .boundaryBlendWidth = 1.0f,
                .emboss = {
                    .enabled = true,
                    .e_f = 0.08f,
                    .e_o = 0.0f,
                    .bevelWidth = 0.32f
                },
                .marble = {
                    .frequency = 8.5f,
                    .veinWidth = 0.08f,
                    .turbulence = 3.4f,
                    .speed = 0.035f,
                    .seed = 42
                }
            });

            viewport.setMatMap(foil);
        }
    }

    // ===================================================
    // PLASTIC SHOWCASE
    // ===================================================

    const char* plasticDemo = std::getenv("UNIFY_PLASTIC");

    if (plasticDemo && std::strcmp(plasticDemo, "1") == 0) {
        auto createPlastic = [&](std::array<float, 3> colour, float roughness, float strength, float falloff, float translucency, float blur, float power = 3.0f) {
            return app.createMaterial({
                .type = MaterialType::Plastic,
                .plastic = {
                    .colour = colour,
                    .refractiveIndex = 1.49f,
                    .reflectionStrength = 2.0f,
                    .environmentStrength = 4.0f,
                    .scatteringStrength = strength,
                    .scatteringFalloff = falloff,
                    .translucency = translucency,
                    .blurLevel = blur,
                    .blurPower = power
                },
                .roughness = roughness
            });
        };

        MaterialID lacqueredGold = app.createMaterial({
            .type = MaterialType::Metal,
            .metal = {
                .reflectance = {1.0f, 0.71f, 0.29f},
                .reflectionStrength = 1.0f
            },
            .roughness = 0.0f,
            .coating = {
                .type = CoatingType::ThinFilm,
                .coverage = 1.0f,
                .refractiveIndex = 2.0f,
                .roughness = 0.02f,
                .reflectionStrength = 0.7f,
                .substrateMu = 1.3f,
                .spectralSamples = 64,
                .film = {
                    .baseThickness = 350.0f,
                    .amplitude = 180.0f,
                    .frequency = 4.0f,
                    .speed = 0.0f,
                    .phase = 7.43f,
                    .seed = 314159265
                }
            }
        });

        MaterialID coatedGlass = app.createMaterial({
            .type = MaterialType::Glass,
            .glass = {
                .refractiveIndex = 1.3f,
                .dispersion = 0.0f,
                .backgroundGap = 50.0f,
                .spectralSamples = 6,
                .blurStrength = 4.0f,
                .blurPower = 3.0f,
                .tint = {1.0f, 1.0f, 1.0f},
                .absorptionStrength = 0.0f,
                .reflectionStrength = 0.0f
            },
            .roughness = 0.0f,
            .coating = {
                .type = CoatingType::ThinFilm,
                .coverage = 1.0f,
                .refractiveIndex = 1.8f,
                .roughness = 0.4f,
                .reflectionStrength = 5.8f,
                .substrateMu = 1.3f,
                .spectralSamples = 64,
                .film = {
                    .baseThickness = 262.5f,
                    .amplitude = 50.0f,
                    .frequency = 4.0f,
                    .speed = 0.55f,
                    .seed = 42
                }
            }
        });

        MaterialID cherry = createPlastic({0.65f, 0.012f, 0.035f}, 0.55f, 7.5f, 4.8f, 0.95f, 3.3f, 3.2f);
        MaterialID ivory = createPlastic({0.85f, 0.77f, 0.62f}, 0.25f, 1.5f, 3.0f, 0.65f, 4.0f);
        MaterialID cobalt = createPlastic({0.012f, 0.065f, 0.65f}, 0.50f, 3.0f, 2.8f, 0.90f, 1.0f);
        MaterialID graphite = createPlastic({0.018f, 0.021f, 0.028f}, 0.85f, 0.0f, 3.4f, 0.0f, 0.0f);

        // viewport.setGeometry({.thickness = 40});

        // viewport.setMaterial(cherry);
        // viewport.setMaterial(lacqueredGold);
        viewport.setMaterial(coatedGlass);
        navigation.setMaterial(ivory);
        titlebar.setMaterial(cobalt);
        bar.setMaterial(graphite);
    }

    // ===================================================
    // COATING SHOWCASE
    // ===================================================

    const char* coatingTest = std::getenv("UNIFY_COATING_TEST");

    if (coatingTest && std::strcmp(coatingTest, "1") == 0) {
        MaterialProperties base{};
        base.type = MaterialType::Metal;
        base.metal.reflectance = {1.0f, 0.71f, 0.29f};
        base.metal.reflectionStrength = 1.0f;
        base.roughness = 0.32f;

        MaterialID bareGold = app.createMaterial(base);

        base.coating = {
            .type = CoatingType::Clear,
            .coverage = 1.0f,
            .refractiveIndex = 1.52f,
            .roughness = 0.02f,
            .reflectionStrength = 5.0f
        };

        MaterialID clearGold = app.createMaterial(base);

        base.coating = {
            .type = CoatingType::ThinFilm,
            .coverage = 1.0f,
            .refractiveIndex = 2.0f,
            .roughness = 0.02f,
            .reflectionStrength = 0.7f,
            .substrateMu = 1.3f,
            .spectralSamples = 64,
            .film = {
                .baseThickness = 350.0f,
                .amplitude = 180.0f,
                .frequency = 4.0f,
                .speed = 0.0f,
                .phase = 7.43f,
                .seed = 314159265
            }
        };

        MaterialID filmGold = app.createMaterial(base);

        MatMapID coatedMarble = app.createMatMap({
            .type = MatMapType::Marble,
            .baseMaterial = clearGold,
            .patchMaterial = filmGold,
            .boundaryBlendWidth = 2.0f,
            .marble = {
                .frequency = 5.0f,
                .veinWidth = 0.26f,
                .turbulence = 3.5f,
                .speed = 0.0f,
                .seed = 42
            }
        });

        bar.setMaterial(bareGold);
        titlebar.setMaterial(clearGold);
        navigation.setMaterial(filmGold);
        viewport.setMatMap(coatedMarble);
    }

    viewport.setRipple({
        .amplitude = 0.65f,
        .c_f = 0.9f
    });

    navigation.setRipple({
        .amp_d = 15.0,
        .c_d = 0.0003
    });

    titlebar.setRipple({
        .amplitude = 0.65f,
        .v_wave = 160.0f,
        .timeScale = 2.0f
    });

    if (elementDisturbanceEnabled) {
        viewport.setDisturbance({
            .type = DisturbanceType::Marble,
            .d_f = 0.15f,
            .d_o = 0.0f,
            .frequency = 5.0f,
            .turbulence = 2.5f,
            .speed = 0.15f,
            .seed = 71
        });

        navigation.setDisturbance({
            .type = DisturbanceType::GradientNoise,
            .d_f = 0.05f,
            .d_o = 0.1f,
            .frequency = 4.0f,
            .speed = 0.2f
        });
    }
    
    EM.addElement(bar);
    // EM.addElement(navigation);
    // EM.addElement(titlebar);
    // EM.addElement(navigation);
    EM.addElement(titlebar);
    EM.addElement(navigation);
    EM.addElement(viewport);


    try {
        app.run();
    }
    catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

// int main() {
//     Application app;

//     MaterialID glass = app.createMaterial({
//         .type = MaterialType::Glass,
//         .glass = {
//             .refractiveIndex = 2.5f,
//             .dispersion = 0.07f,
//             .backgroundGap = 8.0f,
//             .spectralSamples = 6,
//             .tint = {1.0f, 1.0f, 1.0f},
//             .absorptionStrength = 0.0000000005f,
//             .reflectionStrength = 0.0f
//         }
//     });

//     MaterialID metal = app.createMaterial({
//         .type = MaterialType::Metal,
//         .metal = {
//             .reflectance = {0.95f, 0.85f, 0.65f}
//         }
//     });

//     auto addElement = [&](const char* name, float x1, float y1, float x2, float y2, MaterialID material) {
//         Element element(name, x1, y1, x2, y2, 1.0f, 1.0f, 1.0f, {1.2f, 1.2f});

//         element.setGeometry({
//             .thickness = 40.0f,
//             .heightExponent = 2.0f,
//             .edgeSharpness = 3
//         });

//         element.setRipple({
//             .enabled = true
//         });

//         element.setMaterial(material);
//         EM.addElement(element);
//     };

//     addElement("A", -0.80f, -0.40f, -0.50f, 0.00f, metal);
//     addElement("B", -0.48f, -0.40f, -0.18f, 0.00f, glass);
//     addElement("C",  0.35f, -0.40f,  0.65f, 0.00f, glass);
//     addElement("D", -0.30f, -0.25f, -0.10f, 0.15f, metal);

//     try {
//         app.run();
//     }
//     catch (const std::exception& e) {
//         std::cerr << e.what() << std::endl;
//         return EXIT_FAILURE;
//     }

//     return EXIT_SUCCESS;
// }
