vec3 shadeMaterial(uint materialID, SurfaceData S) {
    MaterialGPU material = loadMaterial(materialID);

    loadSurfaceProperties(material);

    switch (material.info.x) {
        case MATERIAL_GLASS:
            loadGlassProperties(material);
            return shadeGlass(S, material);

        case MATERIAL_METAL:
            loadMetalProperties(material);
            return shadeMetal(S);

        case MATERIAL_IRIDESCENT:
            return shadeIridescent(S, material);

        default:
            return vec3(0.0);
    }
}

vec3 shadeSurface(MatMapSample M, SurfaceData S, float coverage) {
    if (M.baseMaterial == M.patchMaterial) return shadeMaterial(M.baseMaterial, S);

    if (coverage <= 0.0) return shadeMaterial(M.baseMaterial, S);

    if (coverage >= 1.0) return shadeMaterial(M.patchMaterial, S);

    vec3 baseColour = shadeMaterial(M.baseMaterial, S);
    vec3 patchColour = shadeMaterial(M.patchMaterial, S);

    return mix(baseColour, patchColour, coverage);
}