#pragma once

using MaterialID = uint32_t;

enum class MaterialType : uint32_t {
    Glass = 0,
    Metal = 1,
    Iridescent = 2,
    Paper = 3,
    Plastic = 4
};

enum class CoatingType : uint32_t {
    None = 0,
    Clear = 1,
    ThinFilm = 2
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
    float phase = 0.0f;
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

struct PaperProperties {
    std::array<float, 3> startColour = {0.96f, 0.88f, 0.72f};
    std::array<float, 3> endColour = {0.66f, 0.37f, 0.28f};

    float grain = 0.025f;
    float environmentStrength = 4.0f;
    float fibres = 0.65f;
    float sheen = 0.0f;
};

struct PlasticProperties {
    std::array<float, 3> colour = {0.72f, 0.025f, 0.055f};

    float refractiveIndex = 1.49f;
    float reflectionStrength = 3.5f;
    float environmentStrength = 4.0f;
    float scatteringStrength = 0.0f;
    float scatteringFalloff = 3.4f;
    float translucency = 0.0f;
    float blurLevel = 3.0f;
    float blurPower = 3.0f;
};

struct CoatingProperties {
    CoatingType type = CoatingType::None;

    float coverage = 1.0f;
    float refractiveIndex = 1.52f;
    float roughness = 0.02f;
    float reflectionStrength = 4.0f;

    float substrateMu = 1.3f;
    int spectralSamples = 64;

    FilmThicknessProperties film = {
        .speed = 0.0f
    };
};

struct MaterialProperties {
    MaterialType type = MaterialType::Metal;
    GlassProperties glass;
    MetalProperties metal;
    IridescentProperties iridescent;
    PaperProperties paper;
    PlasticProperties plastic;
    DisturbanceProperties disturbance;
    float roughness   = 0.0f;
    CoatingProperties coating;
};