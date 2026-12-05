uint resolveMaterial(uint elementID, vec2 uv) {
    uint surfaceID = elements[elementID].surfaceID;
    uint surfaceType = elements[elementID].surfaceType;

    if (surfaceType == SURFACE_MATERIAL) return surfaceID;

    MatMapGPU map = matMaps[surfaceID];

    return uv.x < 0.5 ? map.info.y : map.info.z;
}