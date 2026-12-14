Function evaluateMatMapField(vec2 uv, MatMapGPU map, bool calculateGradient, bool useCache) {
    Function P;

    switch (map.info.x) {
        case MATMAP_COW:
            if (testEnabled(TEST_CHEAP_PATTERN)) {
                vec2 p = (uv - 0.5) * panelSize;
                vec2 q = p * (map.pattern.x * invPanelLength);

                float value = 0.5 + 0.5 * cos(q.x * 6.28318530718) * cos(q.y * 6.28318530718);

                P = Function(value, vec2(0.0));
            } else {
                P = cowField(uv, map, calculateGradient);
            }

            P.value -= map.pattern.y;
            break;

        case MATMAP_LADYBUG:
            P = ladybugField(uv, map, calculateGradient);
            break;

        case MATMAP_MARBLE:
            if (testEnabled(TEST_CHEAP_PATTERN)) map.pattern.z = 0.0;
            P = marbleField(uv, map, calculateGradient, useCache);
            break;

        default:
            P = Function(-1.0, vec2(0.0));
            break;
    }

    return P;
}
