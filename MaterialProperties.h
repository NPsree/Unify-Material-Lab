#pragma once

using MaterialID = uint32_t;

enum class MaterialType : uint32_t {
    Glass = 0,
    Metal = 1
};

struct GlassProperties {
    float refractiveIndex     = 1.5f;
    float dispersion          = 0.007f;
    float backgroundGap       = 50.0f;
    int spectralSamples       = 6;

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

struct MaterialProperties {
    MaterialType type = MaterialType::Metal;
    GlassProperties glass;
    MetalProperties metal;
    float roughness   = 0.0f;
};