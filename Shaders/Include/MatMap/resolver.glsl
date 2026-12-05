uint resolveMaterial(uint elementID, vec2 uv) {
    uint surfaceID   = elements[elementID].surfaceID;
    uint surfaceType = elements[elementID].surfaceType;
    if (surfaceType == SURFACE_MATERIAL) return surfaceID;
    MatMapGPU map    = matMaps[surfaceID];
    switch (map.info.x) {
        case MATMAP_COW:
            return resolveCow(uv, map);

        default:
            return map.info.y;
    }
}