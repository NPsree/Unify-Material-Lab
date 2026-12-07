MatMapSample resolveSurface(uint elementID, vec2 uv) {
    uint surfaceID = elements[elementID].surfaceID;
    uint surfaceType = elements[elementID].surfaceType;

    if (surfaceType == SURFACE_MATERIAL) return MatMapSample(surfaceID, surfaceID, Function(0.0, vec2(0.0)), 0.0, 0.0, vec4(0.0));

    MatMapGPU map = matMaps[surfaceID];

    bool disturbed = map.info.y != map.info.z && (disturbanceActive(materials[map.info.y].disturbance) || disturbanceActive(materials[map.info.z].disturbance));
    bool calculateGradient = embossActive(map.emboss) || disturbed;

    Function P;

    switch (map.info.x) {
        case MATMAP_COW:
            P = cowField(uv, map, calculateGradient);
            P.value -= map.pattern.y;
            break;

        case MATMAP_LADYBUG:
            P = ladybugField(uv, map, calculateGradient);
            break;

        case MATMAP_MARBLE:
            P = marbleField(uv, map, calculateGradient);
            break;

        default:
            P = Function(-1.0, vec2(0.0));
            break;
    }

    return MatMapSample(map.info.y, map.info.z, P, map.boundary.x, map.boundary.y, map.emboss);
}