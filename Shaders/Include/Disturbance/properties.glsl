const uint DISTURBANCE_NONE = 0u;
const uint DISTURBANCE_VALUE_NOISE = 1u;
const uint DISTURBANCE_GRADIENT_NOISE = 2u;
const uint DISTURBANCE_MARBLE = 3u;

struct DisturbanceGPU {
    vec4 params;
    float speed;
    uint type;
    uint seed;
};

bool disturbanceActive(DisturbanceGPU D) {
    return D.type != DISTURBANCE_NONE && (D.params.x != 0.0 || D.params.y != 0.0);
}