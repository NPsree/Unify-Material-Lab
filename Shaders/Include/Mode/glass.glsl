vec3 shadeGlass(SurfaceData S, MaterialGPU material) {
    vec3 P0 = S.position;
    vec3 I = vec3(0.0, 0.0, -1.0);
    vec3 N = S.normal;

    uint samples = GLASS_SPECTRAL_SAMPLES != 0u ? GLASS_SPECTRAL_SAMPLES : material.info.y;
    uint offset = material.info.w;

    vec3 rgbSum = vec3(0.0);

    float exitDelta = -b - P0.z;
    float backgroundDelta = exitDelta - backgroundGap;

    float invAbsorptionLength = geometryInverse.w;

    vec2 panelPoint = P0.xy + panelSize * 0.5;

    for (uint i = 0u; i < samples; i++) {
        SpectralSampleGPU sampleData = loadSpectralSample(offset + i);

        vec3 spectralWeight = sampleData.weight.rgb;
        float eta = sampleData.optics.x;
        float absorption = sampleData.optics.y;

        vec3 T = refract(I, N, eta);

        float invTz = 1.0 / T.z;

        float pathLength = max(exitDelta * invTz, 0.0);

        float sBg = backgroundDelta * invTz;

        vec2 samplePoint = panelPoint + sBg * T.xy;

        float blurLevel = blurFromPath(pathLength, invBlurLength);
        vec4 tex = sampleBlurred(samplePoint, blurLevel);

        float trans = transmission(pathLength, absorption, invAbsorptionLength);

        rgbSum += tex.rgb * spectralWeight * trans;
    }

    vec3 reflection = environmentStrength * sampleEnvironment(S.envUV, S.envDx, S.envDy);

    float F0 = material.opticalA.x;

    float cosTheta = clamp(N.z, 0.0, 1.0);

    float q = 1.0 - cosTheta;
    float q2 = q * q;
    float q5 = q2 * q2 * q;

    float F_C = F0 + (1.0 - F0) * q5;

    return mix(rgbSum, reflection, F_C);
}