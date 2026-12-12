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

    const bool sharedOpticalPath = true;

    float absorptionPath = 0.0;
    int blurLower = 0;
    float blurFraction = 0.0;

    if (sharedOpticalPath) {
        vec3 T_ref = refract(I, N, 1.0 / mu_lambda(565.0));
        float referencePath = max(exitDelta / T_ref.z, 0.0);

        float blurLevel = blurFromPath(referencePath, invBlurLength);

        blurLower = int(floor(blurLevel));
        blurFraction = blurLevel - float(blurLower);

        absorptionPath = pow(referencePath * invAbsorptionLength, t_power);
    }

    for (uint i = 0u; i < samples; i++) {
        SpectralSampleGPU sampleData = loadSpectralSample(offset + i);

        vec3 spectralWeight = sampleData.weight.rgb;
        float eta = sampleData.optics.x;
        float absorption = sampleData.optics.y;

        vec3 T = refract(I, N, eta);

        float invTz = 1.0 / T.z;
        float sBg = backgroundDelta * invTz;

        vec2 samplePoint = panelPoint + sBg * T.xy;

        vec3 tex;
        float trans;

        if (sharedOpticalPath) {
            tex = sampleBlurred(samplePoint, blurLower, blurFraction).rgb;
            trans = exp(-absorption * absorptionPath);
        } else {
            float pathLength = max(exitDelta * invTz, 0.0);
            float blurLevel = blurFromPath(pathLength, invBlurLength);

            tex = sampleBlurred(samplePoint, blurLevel).rgb;
            trans = transmission(pathLength, absorption, invAbsorptionLength);
        }

        rgbSum += tex * spectralWeight * trans;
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