Function marbleField(vec2 uv, MatMapGPU map, bool calculateGradient) {
    vec2 point = (uv - 0.5) * panelSize;

    Function P = marbleWave(point, map.pattern.x, map.pattern.z, map.pattern.w, map.info.w, calculateGradient);

    P.value -= cos(3.14159265359 * map.pattern.y);

    return P;
}