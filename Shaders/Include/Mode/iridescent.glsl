vec3 thinFilmFresnel(float cosI, float filmMu, float substrateMu, float thicknessNm, int samples) {
    samples = max(samples, 2);

    float step_size = (750.0 - 380.0) / float(samples - 1);

    vec3 rgbSum = vec3(0.0);
    vec3 weightSum = vec3(0.0);

    for (int i = 0; i < samples; i++) {
        float lambda = 380.0 + float(i) * step_size;

        vec3 spectralMask = wavelengthToRGB(lambda);
        float F = thinFilmReflectance(cosI, lambda, filmMu, substrateMu, thicknessNm);

        rgbSum += spectralMask * F;
        weightSum += spectralMask;
    }

    return rgbSum / max(weightSum, vec3(0.00001));
}

vec3 shadeIridescent(SurfaceData S) {
    float filmMu = 1.5;
    float substrateMu = 1.0;
    float thicknessNm = 350.0;
    int samples = 32;

    float cosI = clamp(S.normal.z, 0.0, 1.0);

    vec3 F_C = thinFilmFresnel(cosI, filmMu, substrateMu, thicknessNm, samples);

    return F_C * 4.0;
}