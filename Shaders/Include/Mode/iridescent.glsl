#include "../Material/thinFilm.glsl"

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

float filmThickness(vec2 point, MaterialGPU material, uint materialSlot) {
    float baseThickness = material.iridescentFilm.x;
    float amplitude = material.iridescentFilm.y;

    if (amplitude == 0.0 || testEnabled(TEST_NO_FILM_NOISE)) return baseThickness;

    vec2 restPoint = point;
    vec2 fieldUV = fragFieldUV;

    if (fragRippleRange.y != 0u && c_f != 0.0 && shapeCurvature > 0.0) {
        Function R = ripple(point);
        vec2 power = vec2(1.0) / ((shapeExponent + vec2(1.0)) * shapeCurvature);
        restPoint = materialRestPosition(point, R, power, c_f / f, c_d);
        if (FILM_THICKNESS_CACHE_ENABLED != 0u) {
            vec2 drawSize = 0.5 * frame.resolution * loadElement(fragElementID).drawRect.zw;
            fieldUV += (restPoint - point) / drawSize;
        }
    }

    float N;
    if (FILM_THICKNESS_CACHE_ENABLED != 0u) {
        uint planes = FILM_THICKNESS_CACHE_ENABLED;
        uint field = fragElementID * 2u + materialSlot;
        uint baseLayer = field * planes;
        if (planes > 1u && material.iridescentFilm.w != 0.0) {
            float speed = material.iridescentFilm.w;
            float phase = fract(material.opticalB.w) + frame.time * speed;
            float t = mod(phase, float(planes));
            float layer = float(baseLayer) + floor(t);
            vec2 samples = textureLod(filmThicknessTexture, vec3(fieldUV, layer), 0.0).rg;
            N = mix(samples.x, samples.y, cubicSmooth(fract(t)));
        }
        else {
            N = textureLod(filmThicknessTexture, vec3(fieldUV, float(baseLayer)), 0.0).r;
        }
    }
    else {
        float scale = material.iridescentFilm.z * invPanelLength;
        vec3 p = vec3(restPoint * scale, material.opticalB.w + frame.time * material.iridescentFilm.w);
        N = valueNoise3D(p, material.info.z, false).value;
    }
    return baseThickness + amplitude * (2.0 * N - 1.0);
}

vec3 resolveThinFilmFresnel(float cosI, float thicknessNm, MaterialGPU material) {
    if (THIN_FILM_CACHE_ENABLED != 0u) {
        float minThickness = material.opticalB.y;
        float maxThickness = material.opticalB.z;
        float u = (clamp(cosI, 0.001, 1.0) - 0.001) / 0.999;
        float range = maxThickness - minThickness;
        float v = range > 0.0 ? clamp((thicknessNm - minThickness) / range, 0.0, 1.0) : 0.0;
        vec2 extent = vec2(textureSize(thinFilmTexture, 0).xy);
        vec2 uv = (vec2(u, v) * (extent - 1.0) + 0.5) / extent;
        return textureLod(thinFilmTexture, vec3(uv, material.opticalB.x), 0.0).rgb;
    }
    return thinFilmFresnel(cosI, material.coatingOptics.x, material.coatingOptics.y, thicknessNm, int(material.info.y), material.info.w, material.opticalA);
}

vec3 shadeIridescent(SurfaceData S, MaterialGPU material, uint materialSlot) {
    float gap = material.coatingOptics.z;
    float transmissionStrength = material.coatingOptics.w;

    float thicknessNm = filmThickness(S.position.xy, material, materialSlot);

    float reflectionStrength = environmentStrength;
    float blurLevel = material.surface.z;

    vec3 I = vec3(0.0, 0.0, -1.0);
    float cosI = clamp(S.normal.z, 0.0, 1.0);

    vec3 F_C = resolveThinFilmFresnel(cosI, thicknessNm, material);

    vec3 reflection = sampleEnvironment(S.envUV, S.envDx, S.envDy);

    PROFILE_BEGIN(10);
    float eta = material.opticalA.z;
    float bgZ = -b - gap;

    vec2 samplePoint;

    if (canSampleRefraction(eta)) {
        vec3 lookup = prepareRefractionLookup(cosI);
        vec2 R = sampleRefractionFactors(eta, lookup);

        samplePoint = S.position.xy + (bgZ - S.position.z) * S.normal.xy * R.x + panelSize * 0.5;
    }
    else {
        vec3 T = refract(I, S.normal, eta);
        float sBg = (bgZ - S.position.z) / T.z;

        samplePoint = S.position.xy + sBg * T.xy + panelSize * 0.5;
    }
    PROFILE_END(10);

    PROFILE_BEGIN(11);
    vec3 background = sampleBlurred(samplePoint, blurLevel).rgb;
    PROFILE_END(11);
    vec3 reflected = reflection * F_C * reflectionStrength;
    vec3 transmitted = background * (1.0 - F_C) * transmissionStrength;

    return max(reflected + transmitted, vec3(0.0));
}
