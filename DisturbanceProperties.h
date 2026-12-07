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

inline void validateDisturbance(const DisturbanceProperties& properties) {
    if (static_cast<uint32_t>(properties.type) > static_cast<uint32_t>(DisturbanceType::Marble)) throw std::runtime_error("Invalid disturbance type!");
    if (!std::isfinite(properties.d_f) || !std::isfinite(properties.d_o)) throw std::runtime_error("Invalid disturbance coefficients!");
    if (!std::isfinite(properties.frequency) || properties.frequency <= 0.0f) throw std::runtime_error("Invalid disturbance frequency!");
    if (!std::isfinite(properties.turbulence) || properties.turbulence < 0.0f) throw std::runtime_error("Invalid disturbance turbulence!");
    if (!std::isfinite(properties.speed)) throw std::runtime_error("Invalid disturbance speed!");
}