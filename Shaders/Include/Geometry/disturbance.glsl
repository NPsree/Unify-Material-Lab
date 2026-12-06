Function disturbance(vec2 point) {
    float scale = disturbanceFrequency / sqrt(panelSize.x * panelSize.y);

    vec3 p = vec3(point * scale, frame.time * disturbanceSpeed);

    Function3D N = valueNoise3D(p, disturbanceSeed, true, true);

    float value = 2.0 * N.value - 1.0;
    vec2 gradient = 2.0 * N.gradient.xy * scale;

    return Function(value, gradient);
}