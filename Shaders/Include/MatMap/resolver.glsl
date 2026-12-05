MatMapSample resolveSurface(uint elementID, vec2 uv, bool calculateGradient) {
    uint surfaceID = elements[elementID].surfaceID;
    uint surfaceType = elements[elementID].surfaceType;

    if (surfaceType == SURFACE_MATERIAL) return MatMapSample(surfaceID, surfaceID, Function(0.0, vec2(0.0)), 0.0);

    MatMapGPU map = matMaps[surfaceID];

    Function P;

    switch (map.info.x) {
        case MATMAP_COW:
            P = cowField(uv, map, calculateGradient);
            P.value -= map.cow.y;
            break;

        default:
            P = Function(-1.0, vec2(0.0));
            break;
    }

    return MatMapSample(map.info.y, map.info.z, P, map.boundary.x);
}