Function ladybugField(vec2 uv, MatMapGPU map, bool calculateGradient) {
    float frequency = map.pattern.x;
    float radius = map.pattern.y;
    float jitter = map.pattern.z;
    float speed = map.pattern.w;
    uint seed = map.info.w;

    float scale = frequency / sqrt(panelSize.x * panelSize.y);

    vec2 position = (uv - 0.5) * panelSize * scale;
    position.x += frame.time * speed;

    ivec2 cell = ivec2(floor(position));
    vec2 cellUV = fract(position);

    vec2 centre = vec2(0.5);

    if (jitter > 0.0) {
        float hx = hash3D(ivec3(cell, 0), seed);
        float hy = hash3D(ivec3(cell, 1), seed);

        centre += (vec2(hx, hy) * 2.0 - 1.0) * jitter;
    }

    vec2 delta = cellUV - centre;

    const float supportRadius = 0.4;
    const float supportSquared = supportRadius * supportRadius;

    float u = max(1.0 - dot(delta, delta) / supportSquared, 0.0);

    float threshold = 1.0 - radius * radius / supportSquared;
    threshold *= threshold;

    float value = u * u - threshold;

    vec2 gradient = vec2(0.0);

    if (calculateGradient && u > 0.0) gradient = -4.0 * u * delta * scale / supportSquared;

    return Function(value, gradient);
}