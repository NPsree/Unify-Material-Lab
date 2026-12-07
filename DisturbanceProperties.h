#pragma once

enum class DisturbanceType : uint32_t {
    None = 0,
    ValueNoise = 1,
    GradientNoise = 2,
    Marble = 3
};

struct DisturbanceProperties {
    DisturbanceType type = DisturbanceType::None;

    float d_f = 0.15f;
    float d_o = 0.0f;

    float frequency = 5.0f;
    float turbulence = 2.5f;
    float speed = 0.15f;

    uint32_t seed = 71;
};