vec3 heatmapColour(float t) {
    t = clamp(t, 0.0, 1.0);

    return clamp(2.0 - abs(4.0 * t - vec3(4.0, 2.0, 0.0)), 0.0, 1.0);
}

const vec3 budgetColours[7] = vec3[7](
    vec3(0.0, 0.0, 1.0),
    vec3(0.0, 1.0, 1.0),
    vec3(0.0, 1.0, 0.0),
    vec3(1.0, 1.0, 0.0),
    vec3(1.0, 0.5, 0.0),
    vec3(1.0, 0.0, 0.0),
    vec3(1.0, 0.0, 1.0)
);

uint spectralTier(float spread) {
    uint offset;
    uint samples = adaptiveSpectralSamples(spread, 64u, offset);

    if (samples == 1u) return 0u;
    if (samples == 3u) return 1u;
    if (samples == 6u) return 2u;
    if (samples == 12u) return 3u;
    if (samples == 18u) return 4u;
    if (samples == 32u) return 5u;

    return 6u;
}

void recordSpectralBudget(uint stage, uint count) {
    #ifdef UNIFY_SHADER_PROFILE
        if (gl_HelperInvocation) return;

        uvec2 pixel = uvec2(gl_FragCoord.xy);
        uint slot = (pixel.y & 31u) * 32u + (pixel.x & 31u);
        uint offset = (fragElementID * 1024u + slot) * 24u;

        atomicAdd(profileBuffer.samples[offset + stage * 2u + 1u], count);
    #endif
}

float materialSpectralSpread(uint materialID, SurfaceData S) {
    MaterialGPU material = loadMaterial(materialID);

    if (material.info.x != MATERIAL_GLASS) return -1.0;

    float cosTheta = clamp(S.normal.z, 0.0, 1.0);
    vec3 lookup = prepareRefractionLookup(cosTheta);
    vec4 response = opticalResponse(lookup, materialID);
    float spread = spectralSpread(S, material, response);
    if (SPECTRAL_BUDGET == 0u) return spread;
    loadGlassProperties(material);
    float path = spectralReferencePath(S.normal, -b - S.position.z, lookup, response);
    float blur = blurFromPath(path, invBlurLength);

    if (SPECTRAL_MODE != 0u) {
        spread = effectiveSpectralSpread(spread, blur);
    }

    #ifdef UNIFY_SHADER_PROFILE
        uint tier = spectralTier(spread);

        uint offset;
        uint maximum = SPECTRAL_MODE == 1u ? SPECTRAL_MAXIMUM : material.info.z;
        uint original = GLASS_SPECTRAL_SAMPLES != 0u ? GLASS_SPECTRAL_SAMPLES : material.info.y;

        uint selected = SPECTRAL_MODE == 0u ? original : adaptiveSpectralSamples(spread, maximum, offset);

        if (SPECTRAL_MODE != 0u) {
            selected = spectralReferenceCount(selected, material.opticalB);
        }

        uint lookups = fract(blur) == 0.0 ? 1u : 2u;

        recordSpectralBudget(tier, 1u);
        recordSpectralBudget(7u, selected);
        recordSpectralBudget(8u, original * lookups);
        recordSpectralBudget(9u, selected * lookups);
    #endif

    return spread;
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

    if (SPECTRAL_BUDGET != 0u) {
        return budgetColours[spectralTier(spread)];
    }

    return heatmapColour(spread / max(float(SPECTRAL_HEATMAP_PX), 1.0));
}
