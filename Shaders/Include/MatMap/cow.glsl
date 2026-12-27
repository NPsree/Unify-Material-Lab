Function cowField(vec2 uv, MatMapGPU map, bool calculateGradient) {
    NOISE_BEGIN(6);
    float frequency = map.pattern.x;
    float irregularity = map.pattern.z;
    float speed = map.pattern.w;
    uint seed = map.info.w;

    float scale = frequency * invPanelLength;
    vec2 position = (uv - 0.5) * panelSize;

    vec3 point = vec3(position * scale, frame.time * speed);

#ifdef UNIFY_ANIMATION_LATTICE
    Function3D primary = valueNoise3D(point, seed, calculateGradient, false, 0);
#else
    Function3D primary = valueNoise3D(point, seed, calculateGradient);
#endif

    float value = primary.value;
    vec2 gradient = vec2(0.0);

    if (calculateGradient) gradient = primary.gradient.xy * scale;

    if (irregularity > 0.0) {
    #ifdef UNIFY_ANIMATION_LATTICE
        Function3D detail = valueNoise3D(point * vec3(2.0, 2.0, 1.3), seed ^ 0x9e3779b9u, calculateGradient, false, 1);
    #else
        Function3D detail = valueNoise3D(point * vec3(2.0, 2.0, 1.3), seed ^ 0x9e3779b9u, calculateGradient);
    #endif

        value = mix(value, detail.value, irregularity);

        if (calculateGradient) gradient = mix(gradient, detail.gradient.xy * 2.0 * scale, irregularity);
    }
    NOISE_END(6);
    return Function(value, gradient);
}
