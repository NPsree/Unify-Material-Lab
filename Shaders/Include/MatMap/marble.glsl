Function marbleField(vec2 uv, MatMapGPU map, bool calculateGradient) {
    float frequency = map.pattern.x;
    float veinWidth = map.pattern.y;
    float turbulence = map.pattern.z;
    float speed = map.pattern.w;
    uint seed = map.info.w;

    const float PI = 3.14159265359;
    const float TAU = 6.28318530718;

    float scale = frequency / sqrt(panelSize.x * panelSize.y);

    vec2 position = (uv - 0.5) * panelSize * scale;
    vec2 direction = vec2(0.8, 0.6);

    float phase = dot(position, direction);
    vec2 phaseGradient = direction * scale;

    if (turbulence > 0.0) {
        vec3 point = vec3(position * 0.5, frame.time * speed);

        Function3D primary = valueNoise3D(point, seed, calculateGradient);
        Function3D detail = valueNoise3D(point * vec3(2.1, 2.1, 1.3) + vec3(13.0), seed, calculateGradient);

        float noise = mix(primary.value, detail.value, 0.25);

        phase += turbulence * (noise - 0.5);

        if (calculateGradient) {
            vec2 noiseGradient = mix(primary.gradient.xy * 0.5, detail.gradient.xy * 1.05, 0.25) * scale;
            phaseGradient += turbulence * noiseGradient;
        }
    }

    phase *= TAU;

    float value = cos(phase) - cos(PI * veinWidth);

    vec2 gradient = vec2(0.0);

    if (calculateGradient) gradient = -sin(phase) * TAU * phaseGradient;

    return Function(value, gradient);
}