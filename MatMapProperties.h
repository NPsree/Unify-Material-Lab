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

struct MatMapProperties {
    MatMapType type = MatMapType::Cow;
    MaterialID baseMaterial = 0;
    MaterialID patchMaterial = 0;
};