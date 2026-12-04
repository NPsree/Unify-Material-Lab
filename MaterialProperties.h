#pragma once

using MaterialID = uint32_t;

enum class MaterialType : uint32_t {
    Glass = 0,
    Metal = 1
};

struct MaterialProperties {
    MaterialType type = MaterialType::Metal;
};