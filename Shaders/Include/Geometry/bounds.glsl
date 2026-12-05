vec2 profileExponents(vec2 dimensions, vec4 profile) {
    float ar = dimensions.x / dimensions.y;
    vec2 exponents = 2.0 * profile.x * vec2(ar >= 1.0 ? round(ar) : 1.0, ar < 1.0 ? round(1.0 / ar) : 1.0);

    if (profile.y > 0.0) exponents.x = profile.y;
    if (profile.z > 0.0) exponents.y = profile.z;

    return exponents;
}

vec2 profileHalfExtent(vec2 dimensions, float inset) {
    return max(dimensions * 0.5 - vec2(inset), vec2(0.001));
}

float rippleUpperBound(float td, float tw) {
    float dropMax = amp_d * exp(-d_d * tw * tw);
    float waveMax = amp_w * (1.0 - exp(-onsetRate * tw)) * exp(-d_w * tw);
    float timeFactor = 1.0 - exp(-chargeRate * td);

    return amplitude * timeFactor * pow(dropMax + waveMax, n_r);
}

float requiredDrawPadding(vec2 dimensions, vec2 exponents, vec2 halfExtent, float heightExponent, float rippleBound, float embossBound) {
    float expansionFactor = 1.0 + (max(c_f, 0.0) * heightExponent * rippleBound * embossBound)/ f;

    vec2 maxExtent = halfExtent * pow(vec2(expansionFactor), 1.0 / exponents);
    vec2 expansion = maxExtent - dimensions * 0.5;

    return max(0.0, ceil(max(expansion.x, expansion.y)) + 1.0);
}
