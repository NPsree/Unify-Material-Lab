vec3 heatmapColour(float t) {
    t = clamp(t, 0.0, 1.0);

    return clamp(2.0 - abs(4.0 * t - vec3(4.0, 2.0, 0.0)), 0.0, 1.0);
}

float spectralSpread(SurfaceData S, MaterialGPU material) {
    float cosTheta = clamp(S.normal.z, 0.0, 1.0);
    float sin2 = max(1.0 - cosTheta * cosTheta, 0.0);

    float eta380 = material.opticalA.y;
    float eta750 = material.opticalA.w;

    float Q380 = glassRayFactors(cosTheta, sin2, eta380).x;
    float Q750 = glassRayFactors(cosTheta, sin2, eta750).x;

    float backgroundDelta = -b - S.position.z - material.glassRefraction.z;

    vec2 separation = backgroundDelta * S.normal.xy * (Q380 - Q750);

    return length(separation);
}

float materialSpectralSpread(uint materialID, SurfaceData S) {
    MaterialGPU material = loadMaterial(materialID);

    if (material.info.x != MATERIAL_GLASS) return -1.0;

    return spectralSpread(S, material);
}

vec3 spectralHeatmap(MatMapSample M, SurfaceData S, float coverage) {
    float spread = -1.0;

    if (M.baseMaterial == M.patchMaterial || coverage <= 0.0) {
        spread = materialSpectralSpread(M.baseMaterial, S);
    }
    else if (coverage >= 1.0) {
        spread = materialSpectralSpread(M.patchMaterial, S);
    }
    else {
        float A = materialSpectralSpread(M.baseMaterial, S);
        float B = materialSpectralSpread(M.patchMaterial, S);

        spread = max(A, B);
    }

    if (spread < 0.0) return vec3(0.0);

    return heatmapColour(spread / max(float(SPECTRAL_HEATMAP_PX), 1.0));
}