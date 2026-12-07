layout(std430, set = 0, binding = 10) readonly buffer SpectralBuffer {
    vec4 spectralWeights[];
};

vec3 thinFilmFresnel(float cosI, float filmMu, float substrateMu, float thicknessNm, int samples, uint offset) {

    vec3 rgbSum = vec3(0.0);

    for (int i = 0; i < samples; i++) {
        vec4 weight = spectralWeights[offset + uint(i)];

        float F = thinFilmReflectance(cosI, weight.w, filmMu, substrateMu, thicknessNm);

        rgbSum += F * weight.rgb;
    }

    return rgbSum;
}

vec3 thinFilmFresnelReference(float cosI, float filmMu, float substrateMu, float thicknessNm, int samples) {
    samples = max(samples, 2);

    float step_size = (770.0 - 380.0) / float(samples - 1);

    vec3 xyzSum = vec3(0.0);
    vec3 whiteSum = vec3(0.0);

    for (int i = 0; i < samples; i++) {
        float lambda = 380.0 + float(i) * step_size;

        vec3 weight = wavelengthToXYZ(lambda) * illuminantD65(lambda);

        float F = thinFilmReflectance(cosI, lambda, filmMu, substrateMu, thicknessNm);

        float integrationWeight = (i == 0 || i == samples - 1) ? 0.5 : 1.0;

        xyzSum += F * weight * integrationWeight;
        whiteSum += weight * integrationWeight;
    }

    vec3 rgb = xyzToLinearRGB(xyzSum);
    vec3 white = xyzToLinearRGB(whiteSum);

    return rgb / max(white, vec3(0.000001));
}

float filmThickness(vec2 point, MaterialGPU material) {
    float baseThickness = material.iridescentFilm.x;
    float amplitude = material.iridescentFilm.y;
    float frequency = material.iridescentFilm.z;
    float speed = material.iridescentFilm.w;

    uint seed = material.info.z;

    if (amplitude == 0.0) return baseThickness;

    float scale = frequency / sqrt(panelSize.x * panelSize.y);
    vec3 p = vec3(point * scale, frame.time * speed);

    float N = valueNoise3D(p, seed, false).value;

    return baseThickness + amplitude * (2.0 * N - 1.0);
}

vec3 shadeIridescent(SurfaceData S, MaterialGPU material) {
    float filmMu = material.iridescentOptics.x;
    float substrateMu = material.iridescentOptics.y;
    float gap = material.iridescentOptics.z;
    float transmissionStrength = material.iridescentOptics.w;

    float thicknessNm = filmThickness(S.position.xy, material);

    float reflectionStrength = environmentStrength;
    float blurLevel = material.surface.z;
    int samples = int(material.info.y);

    vec3 I = vec3(0.0, 0.0, -1.0);
    float cosI = clamp(S.normal.z, 0.0, 1.0);

    vec3 F_C = thinFilmFresnel(cosI, filmMu, substrateMu, thicknessNm, samples, material.info.w);

    vec3 reflection = sampleEnvironment(S.envUV, S.envDx, S.envDy);

    float eta = 1.0 / substrateMu;
    vec3 T = refract(I, S.normal, eta);

    float bgZ = -b - gap;
    float sBg = (bgZ - S.position.z) / T.z;

    vec2 samplePoint = S.position.xy + sBg * T.xy + panelSize * 0.5;

    vec2 sampleDx = vec2(0.0);
    vec2 sampleDy = vec2(0.0);

    if (blurLevel < 1.0) refractedBackgroundGradients(S, I, T, eta, sBg, sampleDx, sampleDy);

    vec3 background = sampleBlurred(samplePoint, blurLevel, sampleDx, sampleDy).rgb;

    vec3 reflected = reflection * F_C * reflectionStrength;
    vec3 transmitted = background * (1.0 - F_C) * transmissionStrength;

    return max(reflected + transmitted, vec3(0.0));
}
