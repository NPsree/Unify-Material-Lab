#pragma once

using MaterialID = uint32_t;

enum class MaterialType : uint32_t {
    Glass = 0,
    Metal = 1,
    Iridescent = 2
};

struct GlassProperties {
    float refractiveIndex     = 1.5f;
    float dispersion          = 0.007f;
    float backgroundGap       = 50.0f;
    int spectralSamples       = 6;
    int maxSpectralSamples    = 64;

    float blurStrength        = 2.0f;
    float blurPower           = 3.0f;

    std::array<float, 3> tint = {1.0f, 0.0f, 0.7f};
    float absorptionStrength  = 0.000007f;
    float absorptionPower     = 2.5f;

    float reflectionStrength  = 5.0f;
};

struct MetalProperties {
    float refractiveIndex            = 1.0f;
    float dispersion                 = 0.0f;
    std::array<float, 3> reflectance = {0.8f, 0.1f, 0.5f};
    float reflectionStrength         = 1.0f;
};

struct FilmThicknessProperties {
    float baseThickness = 262.5f;
    float amplitude = 80.0f;
    float frequency = 2.0f;
    float speed = 0.55f;
    uint32_t seed = 42;
};

struct IridescentProperties {
    float filmMu = 2.0f;
    float substrateMu = 1.3f;
    float reflectionStrength = 3.8f;
    float transmissionStrength = 0.68f;
    float backgroundGap = 50.0f;
    float blurLevel = 4.0f;
    int spectralSamples = 64;

    FilmThicknessProperties film;
};

struct MaterialProperties {
    MaterialType type = MaterialType::Metal;
    GlassProperties glass;
    MetalProperties metal;
    IridescentProperties iridescent;
    DisturbanceProperties disturbance;
    float roughness   = 0.0f;
};