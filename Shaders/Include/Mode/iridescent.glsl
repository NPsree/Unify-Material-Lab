vec3 thinFilmFresnel(float cosI, float filmMu, float substrateMu, float thicknessNm, int samples) {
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

float filmThickness(vec2 point) {
    float baseThickness = 350.0;
    float amplitude = 300.0;
    float frequency = 2.5;
    float speed = 0.55;

    float scale = frequency / sqrt(panelSize.x * panelSize.y);
    vec3 p = vec3(point * scale, frame.time * speed);

    float N = valueNoise3D(p, 42u, false).value;

    return baseThickness + amplitude * (2.0 * N - 1.0);
}

// vec3 shadeIridescent(SurfaceData S) {
//     float filmMu = 1.5;
//     float substrateMu = 1.0;
//     float thicknessNm = filmThickness(S.position.xy);
//     int samples = 64;

//     float cosI = clamp(S.normal.z, 0.0, 1.0);

//     vec3 F_C = thinFilmFresnel(cosI, filmMu, substrateMu, thicknessNm, samples);

//     roughness = 0.0;

//     vec3 reflection = sampleEnvironment(S.envUV, S.envDx, S.envDy);

//     return max(reflection * F_C * 4.0, vec3(0.0));

// }

// vec3 shadeIridescent(SurfaceData S) {
//     float filmMu = 1.1;
//     float substrateMu = 1.5;
//     float bulkMu = 1.5;
//     float thicknessNm = 150.0;
//     float reflectionStrength = 14.0;
//     float transmissionStrength = 0.0;
//     float gap = 50.0;
//     float blurLevel = 0.0;
//     int samples = 32;

//     roughness = 0.0;

//     vec3 I = vec3(0.0, 0.0, -1.0);
//     float cosI = clamp(S.normal.z, 0.0, 1.0);

//     vec3 F_C = thinFilmFresnel(cosI, filmMu, substrateMu, thicknessNm, samples);

//     vec3 reflection = sampleEnvironment(S.envUV, S.envDx, S.envDy);

//     float eta = 1.0 / bulkMu;
//     vec3 T = refract(I, S.normal, eta);

//     float bgZ = -b - gap;
//     float sBg = (bgZ - S.position.z) / T.z;

//     vec2 samplePoint = S.position.xy + sBg * T.xy + panelSize * 0.5;

//     vec2 sampleDx;
//     vec2 sampleDy;

//     refractedBackgroundGradients(S, I, T, eta, sBg, sampleDx, sampleDy);

//     vec3 background = sampleBlurred(samplePoint, blurLevel, sampleDx, sampleDy).rgb;

//     vec3 reflected = reflection * F_C * reflectionStrength;
//     vec3 transmitted = background * (1.0 - F_C) * transmissionStrength;

//     return reflected + transmitted;
// }

vec3 shadeIridescent(SurfaceData S) {
    float filmMu = 2.0;
    float substrateMu = 1.33;
    float thicknessNm =  filmThickness(S.position.xy);

    float reflectionStrength = 2.8;
    float transmissionStrength = 0.68;
    float gap = 50.0;
    float blurLevel = 4.7;
    int samples = 64;

    roughness = 0.4;

    vec3 I = vec3(0.0, 0.0, -1.0);
    float cosI = clamp(S.normal.z, 0.0, 1.0);

    vec3 F_C = thinFilmFresnel(cosI, filmMu, substrateMu, thicknessNm, samples);

    vec3 reflection = sampleEnvironment(S.envUV, S.envDx, S.envDy);

    float eta = 1.0 / substrateMu;
    vec3 T = refract(I, S.normal, eta);

    float bgZ = -b - gap;
    float sBg = (bgZ - S.position.z) / T.z;

    vec2 samplePoint = S.position.xy + sBg * T.xy + panelSize * 0.5;

    vec2 sampleDx;
    vec2 sampleDy;

    refractedBackgroundGradients(S, I, T, eta, sBg, sampleDx, sampleDy);

    vec3 background = sampleBlurred(samplePoint, blurLevel, sampleDx, sampleDy).rgb;

    vec3 reflected = reflection * F_C * reflectionStrength;
    vec3 transmitted = background * (1.0 - F_C) * transmissionStrength;

    return max(reflected + transmitted, vec3(0.0));
}
