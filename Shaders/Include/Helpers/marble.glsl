Function marbleWave(vec2 point, float frequency, float turbulence, float speed, uint seed, bool calculateGradient, bool useCache) {
    const float TAU = 6.28318530718;

    float scale = frequency / sqrt(panelSize.x * panelSize.y);

    vec2 position = point * scale;
    vec2 direction = vec2(0.8, 0.6);

    float phase = dot(position, direction);
    vec2 phaseGradient = direction * scale;

    if (turbulence > 0.0) {
        vec3 p = vec3(position * 0.5, frame.time * speed);

        Function3D primary = valueNoise3D(p, seed, calculateGradient, false, useCache ? 0 : -1);
        Function3D detail = valueNoise3D(p * vec3(2.1, 2.1, 1.3) + vec3(13.0), seed, calculateGradient, false, useCache ? 1 : -1);

        float noise = mix(primary.value, detail.value, 0.25);

        phase += turbulence * (noise - 0.5);

        if (calculateGradient) {
            vec2 noiseGradient = mix(primary.gradient.xy * 0.5, detail.gradient.xy * 1.05, 0.25) * scale;
            phaseGradient += turbulence * noiseGradient;
        }
    }

    phase *= TAU;

    float value = cos(phase);
    vec2 gradient = vec2(0.0);

    if (calculateGradient) gradient = -sin(phase) * TAU * phaseGradient;

    return Function(value, gradient);
}

Function marbleWave(vec2 point, float frequency, float turbulence, float speed, uint seed, bool calculateGradient) {
    return marbleWave(point, frequency, turbulence, speed, seed, calculateGradient, false);
}