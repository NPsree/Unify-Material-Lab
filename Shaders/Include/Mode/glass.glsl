vec3 shadeGlass(SurfaceData S, MaterialGPU material) {
    vec3 P0 = S.position;
    vec3 I = vec3(0.0, 0.0, -1.0);
    vec3 N = S.normal;

    uint samples = material.info.y;
    uint offset = material.info.w;

    vec3 rgbSum = vec3(0.0);

    float bgZ = -b - backgroundGap;
    float exitZ = -b;

    for (uint i = 0u; i < samples; i++) {
        SpectralSampleGPU sampleData = loadSpectralSample(offset + i);

        vec3 spectralWeight = sampleData.weight.rgb;
        float eta = sampleData.optics.x;
        float absorption = sampleData.optics.y;

        vec3 T = refract(I, N, eta);

        float sExit = (exitZ - P0.z) / T.z;
        vec3 PExit = P0 + sExit * T;

        float pathLength = sExit > 0.0 ? length(PExit - P0) : 0.0;

        float sBg = (bgZ - P0.z) / T.z;
        vec3 Pbg = P0 + sBg * T;

        vec2 samplePoint = Pbg.xy + panelSize * 0.5;

        float blurLevel = blurFromPath(pathLength);
        vec4 tex = sampleBlurred(samplePoint, blurLevel);
        float trans = transmission(pathLength, absorption);

        rgbSum += tex.rgb * spectralWeight * trans;
    }

    vec3 reflection = environmentStrength * sampleEnvironment(S.envUV, S.envDx, S.envDy);

    float F0 = (mu - 1.0) / (mu + 1.0);
    F0 *= F0;

    float cosTheta = clamp(dot(-I, N), 0.0, 1.0);
    float F_C = F0 + (1.0 - F0) * pow(1.0 - cosTheta, 5.0);

    return mix(rgbSum, reflection, F_C);
}