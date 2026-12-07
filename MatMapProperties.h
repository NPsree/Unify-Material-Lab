#pragma once

struct MatMapID {
    uint32_t value;
};

enum class SurfaceType : uint32_t {
    Material = 0,
    MatMap = 1
};

enum class MatMapType : uint32_t {
    Cow = 0,
    Ladybug = 1,
    Marble = 2
};

struct CowProperties {
    float frequency = 5.0f;
    float threshold = 0.6f;
    float irregularity = 0.25f;
    float speed = 0.25f;
    uint32_t seed = 42;
};

struct LadybugProperties {
    float frequency = 7.0f;
    float radius = 0.27f;
    float jitter = 0.08f;
    float speed = 0.0f;
    uint32_t seed = 42;
};

struct MarbleProperties {
    float frequency = 5.0f;
    float veinWidth = 0.16f;
    float turbulence = 2.5f;
    float speed = 0.1f;
    uint32_t seed = 42;
};

struct EmbossProperties {
    bool enabled = false;
    float e_f = 0.2f;
    float e_o = 0.1f;
    float bevelWidth = 0.05f;
};

struct MatMapProperties {
    MatMapType type = MatMapType::Cow;
    MaterialID baseMaterial = 0;
    MaterialID patchMaterial = 0;
    float boundaryBlendWidth = 1.0f;
    float disturbanceBlendWidth = 0.15f;
    EmbossProperties emboss;
    CowProperties cow;
    LadybugProperties ladybug;
    MarbleProperties marble;
};