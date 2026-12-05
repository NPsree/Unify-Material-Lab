#pragma once

struct MatMapID {
    uint32_t value;
};

enum class SurfaceType : uint32_t {
    Material = 0,
    MatMap = 1
};

enum class MatMapType : uint32_t {
    Cow = 0
};

struct CowProperties {
    float frequency = 5.0f;
    float threshold = 0.6f;
    float irregularity = 0.25f;
    float speed = 0.25f;
    uint32_t seed = 42;
};

struct MatMapProperties {
    MatMapType type = MatMapType::Cow;
    MaterialID baseMaterial = 0;
    MaterialID patchMaterial = 0;
    float boundaryBlendWidth = 1.0f;
    CowProperties cow;
};