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

const uint sampleBudget[5] = uint[5](1u, 3u, 6u, 12u, 18u);

const vec3 budgetColours[5] = vec3[5](
    vec3(0.0, 0.0, 1.0),
    vec3(0.0, 1.0, 1.0),
    vec3(0.0, 1.0, 0.0),
    vec3(1.0, 1.0, 0.0),
    vec3(1.0, 0.0, 0.0)
);

uint spectralTier(float spread) {
    if (spread < 0.5) return 0u;
    if (spread < 2.0) return 1u;
    if (spread < 5.0) return 2u;
    if (spread < 10.0) return 3u;

    return 4u;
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

    float spread = spectralSpread(S, material);

    #ifdef UNIFY_SHADER_PROFILE
        if (SPECTRAL_BUDGET != 0u) {
            loadGlassProperties(material);

            uint tier = spectralTier(spread);
            uint original = GLASS_SPECTRAL_SAMPLES != 0u ? GLASS_SPECTRAL_SAMPLES : material.info.y;
            uint proposed = min(sampleBudget[tier], original);

            vec3 T = refract(vec3(0.0, 0.0, -1.0), S.normal, 1.0 / mu_lambda(565.0));
            float path = max((-b - S.position.z) / T.z, 0.0);
            float blur = blurFromPath(path, invBlurLength);

            uint lookups = fract(blur) == 0.0 ? 1u : 2u;

            recordSpectralBudget(5u, original * lookups);
            recordSpectralBudget(6u, proposed * lookups);
        }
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
        uint tier = spectralTier(spread);
        recordSpectralBudget(tier, 1u);
        return budgetColours[tier];
    }

    return heatmapColour(spread / max(float(SPECTRAL_HEATMAP_PX), 1.0));
}
