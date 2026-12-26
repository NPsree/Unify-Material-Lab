layout(constant_id = 21) const uint MATERIAL_MASK = 0xffffffffu;

vec3 applyCoating(vec3 baseColour, SurfaceData S, MaterialGPU material) {
    // Temporary legacy iridescent support
    if (material.info.x == MATERIAL_IRIDESCENT) return baseColour;
    vec4 coat = material.coatingOptics;
    if (coat.x <= 0.0 || coat.y <= 0.0) return baseColour;
    float F = dielectricFresnel(S.normal.z, coat.y);
    vec3 reflection = textureGrad(environmentMap, S.envUV, S.envDx * coat.z, S.envDy * coat.z).rgb;
    // return mix(baseColour, reflection * coat.w, F * coat.x);
    float coverage = coat.x * smoothstep(-2.0, 2.0, S.position.x);
    return mix(baseColour, reflection * coat.w, F * coverage);
}

vec3 applyClearCoat(SurfaceData S, vec3 baseColour, float muCoat, float roughness, float strength) {
    float ratio = (muCoat - 1.0) / (muCoat + 1.0);
    float F0 = ratio * ratio;
    float F = dielectricFresnel(S.normal.z, F0);
    float spread = exp2(roughness * 6.0);
    vec3 reflection = textureGrad(environmentMap, S.envUV, S.envDx * spread, S.envDy * spread).rgb;

    return mix(baseColour, reflection * strength, F);
}

vec3 shadeBaseMaterial(MaterialGPU material, SurfaceData S, uint materialSlot) {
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

        case MATERIAL_PLASTIC: {
            vec3 baseColour = shadePlastic(S, material);

            // Temporary coating test
            float coatMu = 1.52;
            float coatRoughness = 0.02;
            float coatStrength = 4.0;
            vec3 coated = applyClearCoat(S, baseColour, coatMu, coatRoughness, coatStrength);
            float coverage = smoothstep(-2.0, 2.0, S.position.x);
            return mix(baseColour, coated, coverage);
        }

        default:
            return vec3(0.0);
    }
}

vec3 shadeMaterial(uint materialID, SurfaceData S, uint materialSlot) {
    MaterialGPU material = loadMaterial(materialID);
    vec3 baseColour = shadeBaseMaterial(material, S, materialSlot);
    return applyCoating(baseColour, S, material);
}

vec3 shadeSurface(MatMapSample M, SurfaceData S, float coverage) {
    if (M.baseMaterial == M.patchMaterial) return shadeMaterial(M.baseMaterial, S, 0u);

    if (coverage <= 0.0) return shadeMaterial(M.baseMaterial, S, 0u);

    if (coverage >= 1.0) return shadeMaterial(M.patchMaterial, S, 1u);

    vec3 baseColour = shadeMaterial(M.baseMaterial, S, 0u);
    vec3 patchColour = shadeMaterial(M.patchMaterial, S, 1u);

    return mix(baseColour, patchColour, coverage);
}