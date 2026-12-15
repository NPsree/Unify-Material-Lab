vec3 shadeMaterial(uint materialID, SurfaceData S, uint materialSlot) {
    MaterialGPU material = loadMaterial(materialID);

    loadSurfaceProperties(material);

    switch (material.info.x) {
        case MATERIAL_GLASS:
            loadGlassProperties(material);
            return shadeGlass(S, material);

        case MATERIAL_METAL:
            return shadeMetal(S, material);

        case MATERIAL_IRIDESCENT:
            return shadeIridescent(S, material, materialSlot);

        default:
            return vec3(0.0);
    }
}

vec3 shadeSurface(MatMapSample M, SurfaceData S, float coverage) {
    if (M.baseMaterial == M.patchMaterial) return shadeMaterial(M.baseMaterial, S, 0u);

    if (coverage <= 0.0) return shadeMaterial(M.baseMaterial, S, 0u);

    if (coverage >= 1.0) return shadeMaterial(M.patchMaterial, S, 1u);

    vec3 baseColour = shadeMaterial(M.baseMaterial, S, 0u);
    vec3 patchColour = shadeMaterial(M.patchMaterial, S, 1u);

    return mix(baseColour, patchColour, coverage);
}