vec3 thinFilmFresnel(float cosI, float filmMu, float substrateMu, float thicknessNm, int samples, uint offset, vec4 coefficients) {
    ThinFilmOptics O = prepareThinFilmOptics(cosI, filmMu, substrateMu, thicknessNm, coefficients);

    vec3 rgbSum = vec3(0.0);

    for (int i = 0; i < samples; i++) {
        vec4 weight = loadSpectralSample(offset + uint(i)).weight;

        float F = thinFilmReflectance(O, weight.w);

        rgbSum += F * weight.rgb;
    }

    return rgbSum;
}