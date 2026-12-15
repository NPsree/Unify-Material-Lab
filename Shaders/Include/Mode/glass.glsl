#include "../Material/refraction.glsl"
#include "../Material/refractionSampling.glsl"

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
    const bool interpolatedRefraction = false;

    vec3 anchorEta = material.opticalA.yzw;

    bool validAnchors = all(greaterThan(anchorEta, vec3(0.0))) && all(lessThan(anchorEta, vec3(1.0 / 1.0001)));
    bool useInterpolation = interpolatedRefraction && sharedOpticalPath && validAnchors;

    float cosTheta = clamp(N.z, 0.0, 1.0);
    float sin2 = max(1.0 - cosTheta * cosTheta, 0.0);
    vec3 refractionLookup = prepareRefractionLookup(cosTheta);

    vec2 commonDirection = backgroundDelta * N.xy;

    float referenceQ = 0.0;
    float deltaQ0 = 0.0;
    float deltaQ2 = 0.0;

    float absorptionPath = 0.0;
    int blurLower = 0;
    float blurFraction = 0.0;

    if (sharedOpticalPath) {
        float referencePath;

        PROFILE_BEGIN(8);
        if (useInterpolation) {
            vec2 R0 = glassRayFactors(cosTheta, sin2, anchorEta.x);
            vec2 Rr = glassRayFactors(cosTheta, sin2, anchorEta.y);
            vec2 R2 = glassRayFactors(cosTheta, sin2, anchorEta.z);

            referenceQ = Rr.x;
            deltaQ0 = R0.x - referenceQ;
            deltaQ2 = R2.x - referenceQ;

            referencePath = max(-exitDelta * Rr.y, 0.0);
        }
        else {
            float eta = 1.0 / mu_lambda(565.0);

            if (canSampleRefraction(eta)) {
                vec2 R = sampleRefractionFactors(eta, refractionLookup);
                referencePath = max(-exitDelta * R.y, 0.0);
            }
            else {
                vec3 T_ref = refract(I, N, eta);
                referencePath = max(exitDelta / T_ref.z, 0.0);
            }
        }
        PROFILE_END(8);

        float blurLevel = blurFromPath(referencePath, invBlurLength);

        blurLower = int(floor(blurLevel));
        blurFraction = blurLevel - float(blurLower);

        absorptionPath = pow(referencePath * invAbsorptionLength, t_power);
    }

    for (uint i = 0u; i < samples; i++) {
        SpectralSampleGPU sampleData = loadSpectralSample(offset + i);
        vec3 spectralWeight = sampleData.weight.rgb;
        float absorption = sampleData.optics.y;

        vec2 samplePoint;
        float pathLength = 0.0;

        PROFILE_BEGIN(9);
        if (useInterpolation) {
            float Q = fma(sampleData.optics.w, deltaQ2, fma(sampleData.optics.z, deltaQ0, referenceQ));

            samplePoint = panelPoint + commonDirection * Q;
        }
        else if (canSampleRefraction(sampleData.optics.x)) {
            vec2 R = sampleRefractionFactors(sampleData.optics.x, refractionLookup);

            samplePoint = panelPoint + commonDirection * R.x;

            if (!sharedOpticalPath) pathLength = max(-exitDelta * R.y, 0.0);
        }
        else {
            vec3 T = refract(I, N, sampleData.optics.x);

            float invTz = 1.0 / T.z;
            float sBg = backgroundDelta * invTz;

            samplePoint = panelPoint + sBg * T.xy;

            if (!sharedOpticalPath) pathLength = max(exitDelta * invTz, 0.0);
        }
        PROFILE_END(9);

        vec3 tex;
        float trans;

        if (sharedOpticalPath) {
            PROFILE_BEGIN(11);
            tex = sampleBlurred(samplePoint, blurLower, blurFraction).rgb;
            PROFILE_END(11);
            // tex = sampleBlurLevel(0, sourceRect.xy + (samplePoint / panelSize) * sourceRect.zw).rgb;
            // tex = sampleBackdrop(samplePoint).rgb;
            // tex = vec3(1.0);
            trans = exp(-absorption * absorptionPath);
            // trans = 1.0;
        }
        else {
            float blurLevel = blurFromPath(pathLength, invBlurLength);
            PROFILE_BEGIN(11);
            tex = sampleBlurred(samplePoint, blurLevel).rgb;
            PROFILE_END(11);
            trans = transmission(pathLength, absorption, invAbsorptionLength);
        }

        rgbSum += tex * spectralWeight * trans;
    }

    vec3 reflection = environmentStrength * sampleEnvironment(S.envUV, S.envDx, S.envDy);

    float F0 = material.opticalA.x;

    float q = 1.0 - cosTheta;
    float q2 = q * q;
    float q5 = q2 * q2 * q;

    float F_C = F0 + (1.0 - F0) * q5;

    return mix(rgbSum, reflection, F_C);
}
