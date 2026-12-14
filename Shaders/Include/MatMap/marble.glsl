Function marbleField(vec2 uv, MatMapGPU map, bool calculateGradient, bool useCache) {
    vec2 point = (uv - 0.5) * panelSize;

    NOISE_BEGIN(5);
    Function P = marbleWave(point, map.pattern.x, map.pattern.z, map.pattern.w, map.info.w, calculateGradient, useCache);
    NOISE_END(5);

    P.value -= cos(3.14159265359 * map.pattern.y);

    return P;
}