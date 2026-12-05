Function cowField(vec2 uv, MatMapGPU map, bool calculateGradient) {
    float frequency = map.cow.x;
    float irregularity = map.cow.z;
    float speed = map.cow.w;
    uint seed = map.info.w;

    float scale = frequency / sqrt(panelSize.x * panelSize.y);
    vec2 position = (uv - 0.5) * panelSize;

    vec3 point = vec3(position * scale, frame.time * speed);

    Function3D primary = valueNoise3D(point, seed, calculateGradient);

    float value = primary.value;
    vec2 gradient = vec2(0.0);

    if (calculateGradient) gradient = primary.gradient.xy * scale;

    if (irregularity > 0.0) {
        Function3D detail = valueNoise3D(point * vec3(2.0, 2.0, 1.3), seed ^ 0x9e3779b9u, calculateGradient);

        value = mix(value, detail.value, irregularity);

        if (calculateGradient) gradient = mix(gradient, detail.gradient.xy * 2.0 * scale, irregularity);
    }

    return Function(value, gradient);
}

uint resolveCow(vec2 uv, MatMapGPU map) {
    Function P = cowField(uv, map, false);
    return P.value > map.cow.y ? map.info.z : map.info.y;
}