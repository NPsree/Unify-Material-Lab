Function disturbance(vec2 point, uint type, float frequency, float turbulence, float speed, uint seed) {
    if (type == DISTURBANCE_NONE) return Function(0.0, vec2(0.0));

    if (type == DISTURBANCE_MARBLE) return marbleWave(point, frequency, turbulence, speed, seed, true);
    // if (type == DISTURBANCE_MARBLE) return marbleWave(point, frequency, 0.0, speed, seed, true);

    float scale = frequency * invPanelLength;
    vec3 p = vec3(point * scale, frame.time * speed);

    switch (type) {
        case DISTURBANCE_VALUE_NOISE: {
            Function3D N = valueNoise3D(p, seed, true, true);

            return Function(2.0 * N.value - 1.0, 2.0 * N.gradient.xy * scale);
        }

        case DISTURBANCE_GRADIENT_NOISE: {
            Function3D N = gradientNoise3D(p, seed, true);

            return Function(N.value, N.gradient.xy * scale);
        }

        default:
            return Function(0.0, vec2(0.0));
    }
}

Function disturbance(vec2 point, DisturbanceGPU D) {
    if (!disturbanceActive(D)) return Function(0.0, vec2(0.0));

    return disturbance(point, D.type, D.params.z, D.params.w, D.speed, D.seed);
}

struct DisturbanceContribution {
    Function field;
    Function offset;
};

DisturbanceContribution evaluateDisturbance(Function D, DisturbanceGPU properties) {
    Function F = Function(D.value * properties.params.x, D.gradient * properties.params.x);
    Function O = Function(D.value * properties.params.y, D.gradient * properties.params.y);

    return DisturbanceContribution(F, O);
}

DisturbanceContribution evaluateDisturbance(vec2 point, DisturbanceGPU properties) {
    return evaluateDisturbance(disturbance(point, properties), properties);
}

DisturbanceContribution addDisturbances(DisturbanceContribution A, DisturbanceContribution B) {
    Function F = Function(A.field.value + B.field.value, A.field.gradient + B.field.gradient);
    Function O = Function(A.offset.value + B.offset.value, A.offset.gradient + B.offset.gradient);

    return DisturbanceContribution(F, O);
}

DisturbanceContribution blendDisturbances(DisturbanceContribution A, DisturbanceContribution B, Function W) {
    Function F = blendFunctions(A.field, B.field, W);
    Function O = blendFunctions(A.offset, B.offset, W);

    return DisturbanceContribution(F, O);
}
