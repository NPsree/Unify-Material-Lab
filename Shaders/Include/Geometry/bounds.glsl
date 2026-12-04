vec2 profileExponents(vec2 dimensions) {
    float ar = dimensions.x / dimensions.y;
    return 2.0 * float(edgeSharpness) * vec2(ar >= 1.0 ? round(ar) : 1.0, ar < 1.0 ? round(1.0 / ar) : 1.0);
}

vec2 profileHalfExtent(vec2 dimensions) {
    return max(dimensions * 0.5 - vec2(2.0), vec2(0.001));
}

float rippleUpperBound(float td, float tw) {
    float dropMax = amp_d * exp(-d_d * tw * tw);
    float waveMax = amp_w * (1.0 - exp(-8.0 * tw)) * exp(-d_w * tw);
    float timeFactor = 1.0 - exp(-2.0 * td);

    return amplitude * timeFactor * pow(dropMax + waveMax, n_r);
}

float requiredDrawPadding(vec2 dimensions, float rippleBound) {
    vec2 exponents = profileExponents(dimensions);
    vec2 halfExtent = profileHalfExtent(dimensions);

    float expansionFactor = 1.0 + c_f * n_z * rippleBound / f;

    vec2 maxExtent = halfExtent * pow(vec2(expansionFactor), 1.0 / exponents);
    vec2 expansion = maxExtent - dimensions * 0.5;

    return max(0.0, ceil(max(expansion.x, expansion.y)) + 1.0);
}