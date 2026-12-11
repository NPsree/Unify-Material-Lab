MatMapSample resolveSurface(uint elementID, vec2 uv) {
    uvec2 surface = loadElementSurface(elementID);
    uint surfaceID = surface.x;
    uint surfaceType = surface.y;

    if (surfaceType == SURFACE_MATERIAL) return MatMapSample(surfaceID, surfaceID, Function(0.0, vec2(0.0)), 0.0, 0.0, vec4(0.0));

    MatMapGPU map = loadMatMap(surfaceID);

    bool disturbed = !testEnabled(TEST_NO_MATERIAL_DISTURBANCE) && !testEnabled(TEST_HARD_DISTURBANCE) && map.info.y != map.info.z && (disturbanceActive(loadMaterialDisturbance(map.info.y)) || disturbanceActive(loadMaterialDisturbance(map.info.z)));
    bool embossed = !testEnabled(TEST_NO_EMBOSS) && !testEnabled(TEST_HARD_EMBOSS) && embossActive(map.emboss);
    bool calculateGradient = embossed || disturbed || testEnabled(TEST_FORCE_GRADIENT);
    
    Function P;

    switch (map.info.x) {
        case MATMAP_COW:
            if (testEnabled(TEST_CHEAP_PATTERN)) {
                vec2 p = (uv - 0.5) * panelSize;
                vec2 q = p * map.pattern.x / sqrt(panelSize.x * panelSize.y);

                float value = 0.5 + 0.5 * cos(q.x * 6.28318530718) * cos(q.y * 6.28318530718);

                P = Function(value, vec2(0.0));
            }
            else {
                P = cowField(uv, map, calculateGradient);
            }
            P.value -= map.pattern.y;
            break;

        case MATMAP_LADYBUG:
            P = ladybugField(uv, map, calculateGradient);
            break;

        case MATMAP_MARBLE:
            if (testEnabled(TEST_CHEAP_PATTERN)) map.pattern.z = 0.0;
            P = marbleField(uv, map, calculateGradient);
            break;

        default:
            P = Function(-1.0, vec2(0.0));
            break;
    }

    return MatMapSample(map.info.y, map.info.z, P, map.boundary.x, map.boundary.y, map.emboss);
}