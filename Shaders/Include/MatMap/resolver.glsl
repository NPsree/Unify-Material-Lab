MatMapSample resolveSurface(uint elementID, vec2 uv) {
    uvec2 surface = loadElementSurface(elementID);
    uint surfaceID = surface.x;
    uint surfaceType = surface.y;

    if (surfaceType == SURFACE_MATERIAL) return MatMapSample(surfaceID, surfaceID, Function(0.0, vec2(0.0)), 0.0, 0.0, vec4(0.0));

    MatMapGPU map = loadMatMap(surfaceID);

    bool disturbed = !testEnabled(TEST_NO_MATERIAL_DISTURBANCE) && !testEnabled(TEST_HARD_DISTURBANCE) && map.info.y != map.info.z && (disturbanceActive(loadMaterialDisturbance(map.info.y)) || disturbanceActive(loadMaterialDisturbance(map.info.z)));
    bool embossed = !testEnabled(TEST_NO_EMBOSS) && !testEnabled(TEST_HARD_EMBOSS) && embossActive(map.emboss);
    bool calculateGradient = embossed || disturbed || testEnabled(TEST_FORCE_GRADIENT);
    
    vec3 cached = textureLod(fieldTexture, vec3(fragFieldUV, float(elementID)), 0.0).rgb;
    Function P = Function(cached.x, calculateGradient ? cached.yz : vec2(0.0));

    return MatMapSample(map.info.y, map.info.z, P, map.boundary.x, map.boundary.y, map.emboss);
}