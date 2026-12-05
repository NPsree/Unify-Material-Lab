vec3 shadeGlass(SurfaceData S) {
    vec3 P0 = S.position;
    vec3 I = vec3(0.0, 0.0, -1.0);
    vec3 N = S.normal;

    int samples = max(colours, 2);
    float step_size = (750.0 - 380.0) / float(samples - 1);

    vec3 rgbSum = vec3(0.0);
    vec3 weightSum = vec3(0.0);

    float bgZ = -b - backgroundGap;
    float exitZ = -b;

    for (int i = 0; i < samples; i++) {
        float lambda = 380.0 + float(i) * step_size;

        vec3 spectralMask = wavelengthToRGB(lambda);

        float mu_a = mu_lambda(lambda);
        float eta = 1.0 / mu_a;
        vec3 T = refract(I, N, eta);

        float sExit = (exitZ - P0.z) / T.z;
        vec3 PExit = P0 + sExit * T;

        float pathLength = sExit > 0.0 ? length(PExit - P0) : 0.0;

        float sBg = (bgZ - P0.z) / T.z;
        vec3 Pbg = P0 + sBg * T;

        vec2 samplePoint = Pbg.xy + panelSize * 0.5;

        float blurLevel = blurFromPath(pathLength);

        vec2 sampleDx = vec2(0.0);
        vec2 sampleDy = vec2(0.0);

        if (blurLevel < 1.0) refractedBackgroundGradients(S, I, T, eta, sBg, sampleDx, sampleDy);

        vec4 tex = sampleBlurred(samplePoint, blurLevel, sampleDx, sampleDy);

        float trans = transmission(pathLength, spectralMask);

        rgbSum += tex.rgb * spectralMask * trans;
        weightSum += spectralMask;
    }

    vec3 rgb = rgbSum / max(weightSum, vec3(0.00001));

    vec3 reflection = environmentStrength * sampleEnvironment(S.envUV, S.envDx, S.envDy);

    float F0 = (mu - 1.0) / (mu + 1.0);
    F0 *= F0;

    float cosTheta = clamp(dot(-I, N), 0.0, 1.0);
    float F_C = F0 + (1.0 - F0) * pow(1.0 - cosTheta, 5.0);

    return mix(rgb, reflection, F_C);
}