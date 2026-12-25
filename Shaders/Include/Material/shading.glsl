layout(constant_id = 21) const uint MATERIAL_MASK = 0xffffffffu;

vec3 shadeMaterial(uint materialID, SurfaceData S, uint materialSlot) {
    MaterialGPU material = loadMaterial(materialID);

    loadSurfaceProperties(material);

    uint type = material.info.x;

    if (MATERIAL_MASK == 1u) type = MATERIAL_GLASS;
    if (MATERIAL_MASK == 2u) type = MATERIAL_METAL;
    if (MATERIAL_MASK == 4u) type = MATERIAL_IRIDESCENT;
    if (MATERIAL_MASK == 8u) type = MATERIAL_PAPER;
    if (MATERIAL_MASK == 16u) type = MATERIAL_PLASTIC;

    switch (type) {
        case MATERIAL_GLASS:
            loadGlassProperties(material);
            return shadeGlass(S, material);

        case MATERIAL_METAL:
            return shadeMetal(S, material);

        case MATERIAL_IRIDESCENT:
            return shadeIridescent(S, material, materialSlot);

        case MATERIAL_PAPER:
            return shadePaper(S, material);

        case MATERIAL_PLASTIC:
            return shadePlastic(S, material);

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