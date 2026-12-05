float cowField(vec2 uv, MatMapGPU map) {
    float frequency = map.cow.x;
    float irregularity = map.cow.z;
    float speed = map.cow.w;
    uint seed = map.info.w;

    vec2 position = (uv - 0.5) * panelSize / sqrt(panelSize.x * panelSize.y);

    vec3 point = vec3(position * frequency, frame.time * speed);

    float value = valueNoise3D(point, seed);

    if (irregularity > 0.0) {
        float detail = valueNoise3D(point * vec3(2.0, 2.0, 1.3), seed ^ 0x9e3779b9u);
        value = mix(value, detail, irregularity);
    }

    return value;
}

uint resolveCow(vec2 uv, MatMapGPU map) {
    float value = cowField(uv, map);
    return value > map.cow.y ? map.info.z : map.info.y;
}