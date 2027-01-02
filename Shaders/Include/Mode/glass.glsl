#include "../Material/refraction.glsl"
#include "../Material/refractionSampling.glsl"

layout(constant_id = 19) const uint SPECTRAL_BLUR_ENABLED = 0u;

vec4 opticalResponse(vec3 lookup, uint materialID) {
    if (REFRACTION_CACHE_ENABLED != 2u) return vec4(0.0);
    return textureLod(U_CACHE(refractionTexture), vec3(lookup.x, 0.5, float(materialID)), 0.0);
}

float spectralSpread(SurfaceData S, MaterialGPU material, vec4 response) {
    float backgroundDelta = -b - S.position.z - material.glassRefraction.z;

    if (REFRACTION_CACHE_ENABLED == 2u) {
        return length(backgroundDelta * S.normal.xy * response.y);
    }

    float cosTheta = clamp(S.normal.z, 0.0, 1.0);
    float sin2 = max(1.0 - cosTheta * cosTheta, 0.0);

    float eta380 = material.opticalA.y;
    float eta750 = material.opticalA.w;

    float Q380 = glassRayFactors(cosTheta, sin2, eta380).x;
    float Q750 = glassRayFactors(cosTheta, sin2, eta750).x;

    vec2 separation = backgroundDelta * S.normal.xy * (Q380 - Q750);
    return length(separation);
}

float effectiveSpectralSpread(float spread, float blurLevel) {
    if (SPECTRAL_BLUR_ENABLED == 0u) return spread;
    float reduction = min(blurLevel * 0.25, 0.5);
    return spread - max(spread - 5.0, 0.0) * reduction;
}

float spectralReferencePath(vec3 N, float exitDelta, vec3 lookup, vec4 response) {
    if (REFRACTION_CACHE_ENABLED == 2u) {
        return max(-exitDelta * (1.0 + response.x), 0.0);
    }

    float eta = 1.0 / mu_lambda(565.0);

    if (canSampleRefraction(eta)) {
        vec2 R = sampleRefractionFactors(eta, lookup);
        return max(-exitDelta * R.y, 0.0);
    }

    vec3 T = refract(vec3(0.0, 0.0, -1.0), N, eta);
    return max(exitDelta / T.z, 0.0);
}

uint adaptiveSpectralSamples(float spread, uint maximum, out uint offset) {
    if (spread < 5.0 || maximum <= 1u) {
        offset = 0u;
        return 1u;
    }

    if (spread < 15.0 || maximum <= 3u) {
        offset = 1u;
        return min(3u, maximum);
    }

    if (spread < 24.0 || maximum <= 6u) {
        offset = 4u;
        return min(6u, maximum);
    }

    if (spread < 36.0 || maximum <= 12u) {
        offset = 10u;
        return min(12u, maximum);
    }

    if (spread < 52.0 || maximum <= 18u) {
        offset = 22u;
        return min(18u, maximum);
    }

    if (spread < 96.0 || maximum <= 32u) {
        offset = 40u;
        return min(32u, maximum);
    }

    // Looser spread
    // if (spread < 10.0 || maximum <= 1u) {
    //     offset = 0u;
    //     return 1u;
    // }

    // if (spread < 20.0 || maximum <= 3u) {
    //     offset = 1u;
    //     return min(3u, maximum);
    // }

    // if (spread < 42.0 || maximum <= 6u) {
    //     offset = 4u;
    //     return min(6u, maximum);
    // }

    // if (spread < 72.0 || maximum <= 12u) {
    //     offset = 10u;
    //     return min(12u, maximum);
    // }

    // if (spread < 90.0 || maximum <= 18u) {
    //     offset = 22u;
    //     return min(18u, maximum);
    // }

    // if (spread < 128.0 || maximum <= 32u) {
    //     offset = 40u;
    //     return min(32u, maximum);
    // }


    // // Tighter spread

    // if (spread < 2.0 || maximum <= 1u) {
    //     offset = 0u;
    //     return 1u;
    // }

    // if (spread < 6.0 || maximum <= 3u) {
    //     offset = 1u;
    //     return min(3u, maximum);
    // }

    // if (spread < 12.0 || maximum <= 6u) {
    //     offset = 4u;
    //     return min(6u, maximum);
    // }

    // if (spread < 24.0 || maximum <= 12u) {
    //     offset = 10u;
    //     return min(12u, maximum);
    // }

    // if (spread < 36.0 || maximum <= 18u) {
    //     offset = 22u;
    //     return min(18u, maximum);
    // }

    // if (spread < 64.0 || maximum <= 32u) {
    //     offset = 40u;
    //     return min(32u, maximum);
    // }


    offset = 72u;
    return min(64u, maximum);
}

uint spectralReferenceCount(uint samples, vec4 counts) {
    if (all(equal(counts, vec4(2.0)))) return min(samples, 2u);
    if (samples == 12u && counts.x > 0.0) return uint(counts.x);
    if (samples == 18u && counts.y > 0.0) return uint(counts.y);
    if (samples == 32u && counts.z > 0.0) return uint(counts.z);
    if (samples == 64u && counts.w > 0.0) return uint(counts.w);
    return samples;
}

vec3 shadeGlass(SurfaceData S, MaterialGPU material, uint materialID) {
    vec3 P0 = S.position;
    vec3 I = vec3(0.0, 0.0, -1.0);
    vec3 N = S.normal;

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
    vec4 response = opticalResponse(refractionLookup, materialID);

    vec2 commonDirection = backgroundDelta * N.xy;

    float referenceQ = 0.0;
    float deltaQ0 = 0.0;
    float deltaQ2 = 0.0;

    float absorptionPath = 0.0;
    int blurLower = 0;
    float blurFraction = 0.0;
    float blurLevel = 0.0;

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
            referencePath = spectralReferencePath(N, exitDelta, refractionLookup, response);
        }
        PROFILE_END(8);

        blurLevel = blurFromPath(referencePath, invBlurLength);

        blurLower = int(floor(blurLevel));
        blurFraction = blurLevel - float(blurLower);

        absorptionPath = pow(referencePath * invAbsorptionLength, t_power);
    }

    const bool splitSpectralLoop = false;
    const int spectralTest = 0;
    uint samples;
    uint offset = material.info.w;
    if (SPECTRAL_MODE == 0u) {
        samples = GLASS_SPECTRAL_SAMPLES != 0u ? GLASS_SPECTRAL_SAMPLES : material.info.y;
    }
    else {
        uint maximum = SPECTRAL_MODE == 1u ? SPECTRAL_MAXIMUM : material.info.z;
        float spread = spectralSpread(S, material, response);
        spread = effectiveSpectralSpread(spread, blurLevel);
        uint tierOffset;
        samples = adaptiveSpectralSamples(spread, maximum, tierOffset);
        offset += tierOffset;
        samples = spectralReferenceCount(samples, material.opticalB);
    }
    if (spectralTest == 4) {
        rgbSum = vec3(float(samples) / 64.0, float(offset & 255u) / 255.0, fract(absorptionPath));
    }
    else if (splitSpectralLoop && SPECTRAL_MODE != 0u && samples == 64u && sharedOpticalPath && !useInterpolation) {
        for (uint i = 0u; i < 64u; i++) {
            SpectralSampleGPU sampleData = loadSpectralSample(offset + i);

            vec2 samplePoint;

            PROFILE_BEGIN(9);

            if (canSampleRefraction(sampleData.optics.x)) {
                vec2 R = sampleRefractionFactors(sampleData.optics.x, refractionLookup);
                samplePoint = panelPoint + commonDirection * R.x;
            }
            else {
                vec3 T = refract(I, N, sampleData.optics.x);
                float invTz = 1.0 / T.z;

                samplePoint = panelPoint + backgroundDelta * invTz * T.xy;
            }

            PROFILE_END(9);

            PROFILE_BEGIN(11);
            vec3 tex = sampleBlurred(samplePoint, blurLower, blurFraction).rgb;
            PROFILE_END(11);

            float trans = exp(-sampleData.optics.y * absorptionPath);

            rgbSum += tex * sampleData.weight.rgb * trans;
        }
    }
    else {
        for (uint i = 0u; i < samples; i++) {
            SpectralSampleGPU sampleData = loadSpectralSample(offset + i);
            vec3 spectralWeight = sampleData.weight.rgb;
            vec3 absorption = SPECTRAL_MODE == 0u ? vec3(sampleData.optics.y) : sampleData.optics.yzw;
            vec2 samplePoint;
            float pathLength = 0.0;

            PROFILE_BEGIN(9);
            if (REFRACTION_CACHE_ENABLED == 2u && samples == 1u && offset == material.info.w) {
                samplePoint = panelPoint + commonDirection * response.w;
            }
            else if (useInterpolation) {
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
            vec3 trans;

            if (sharedOpticalPath) {
                PROFILE_BEGIN(11);
                if (spectralTest == 0) {
                    tex = sampleBlurred(samplePoint, blurLower, blurFraction).rgb;
                }
                else if (spectralTest == 1) {
                    vec2 uv = sourceRect.xy + (samplePoint / panelSize) * sourceRect.zw;
                    tex = sampleBlurLevel(blurLower, uv).rgb;
                }
                else if (spectralTest == 2) {
                    vec2 uv = sourceRect.xy + (samplePoint / panelSize) * sourceRect.zw;
                    tex = vec3(fract(uv), blurFraction);
                }
                else {
                    tex = vec3(sampleData.optics.x);
                }
                PROFILE_END(11);
                // tex = sampleBlurLevel(0, sourceRect.xy + (samplePoint / panelSize) * sourceRect.zw).rgb;
                // tex = sampleBackdrop(samplePoint).rgb;
                // tex = vec3(1.0);
                vec3 opticalDepth = absorption * absorptionPath;
                if (spectralTest == 5) {
                    trans = max(vec3(1.0) - opticalDepth, vec3(0.0));
                }
                else {
                    trans = exp(-opticalDepth);
                }
                // trans = 1.0;
            }
            else {
                float blurLevel = blurFromPath(pathLength, invBlurLength);
                PROFILE_BEGIN(11);
                tex = sampleBlurred(samplePoint, blurLevel).rgb;
                PROFILE_END(11);
                trans = exp(-absorption * pow(pathLength * invAbsorptionLength, t_power));
            }

            rgbSum += tex * spectralWeight * trans;
        }
    }

    vec3 reflection = environmentStrength * sampleEnvironment(S.envUV, S.envDx, S.envDy);

    float F0 = material.opticalA.x;

    float q = 1.0 - cosTheta;
    float q2 = q * q;
    float q5 = q2 * q2 * q;

    float F_C = REFRACTION_CACHE_ENABLED == 2u ? response.z : F0 + (1.0 - F0) * q5;

    return mix(rgbSum, reflection, F_C);
}
