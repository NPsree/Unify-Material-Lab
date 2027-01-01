#include "../sceneSampling.glsl"
// DisturbanceContribution resolveMaterialDisturbance(vec2 point, MatMapSample M) {
//     DisturbanceGPU A = loadMaterialDisturbance(M.baseMaterial);

//     if (M.baseMaterial == M.patchMaterial) return evaluateDisturbance(point, A);

//     DisturbanceGPU B = loadMaterialDisturbance(M.patchMaterial);

//     bool activeA = disturbanceActive(A);
//     bool activeB = disturbanceActive(B);
//     Function zero = Function(0.0, vec2(0.0));
//     if (!activeA && !activeB) return DisturbanceContribution(zero, zero);

//     Function P = M.field;

//     if (embossActive(M.emboss)) P.value += 0.5 * (M.emboss.w + embossCutoffWidth(M));

//     if (testEnabled(TEST_HARD_DISTURBANCE)) {
//         if (P.value > 0.0) return evaluateDisturbance(point, B);
//         return evaluateDisturbance(point, A);
//     }
//     Function W = quinticTransition(P, M.disturbanceBlendWidth);
//     if (W.value <= 0.0) return evaluateDisturbance(point, A);
//     if (W.value >= 1.0) return evaluateDisturbance(point, B);

//     if (activeA != activeB) {
//         DisturbanceGPU properties = activeB ? B : A;

//         float weight = activeB ? W.value : 1.0 - W.value;
//         vec2 weightGradient = activeB ? W.gradient : -W.gradient;

//         if (weight <= 0.0) return DisturbanceContribution(zero, zero);

//         Function D = disturbance(point, properties);

//         float value = D.value * weight;
//         vec2 gradient = D.gradient * weight + D.value * weightGradient;

//         Function F = Function(value * properties.params.x, gradient * properties.params.x);
//         Function O = Function(value * properties.params.y, gradient * properties.params.y);

//         return DisturbanceContribution(F, O);
//     }

//     DisturbanceContribution D1 = evaluateDisturbance(point, A);
//     DisturbanceContribution D2 = evaluateDisturbance(point, B);

//     return blendDisturbances(D1, D2, W);
// }

// DisturbanceContribution resolveMaterialDisturbance(vec2 point, MatMapSample M) {
//     uint materialID = M.field.value > 0.0 ? M.patchMaterial : M.baseMaterial;

//     return evaluateDisturbance(point, loadMaterialDisturbance(materialID));
// }

// DisturbanceContribution resolveMaterialDisturbance(vec2 point, MatMapSample M) {
//     Function zero = Function(0.0, vec2(0.0));
//     DisturbanceContribution result = DisturbanceContribution(zero, zero);

//     DisturbanceGPU A = loadMaterialDisturbance(M.baseMaterial);
//     DisturbanceGPU B = A;

//     bool activeA = disturbanceActive(A);
//     bool activeB = false;

//     Function W = zero;

//     if (M.baseMaterial != M.patchMaterial) {
//         B = loadMaterialDisturbance(M.patchMaterial);
//         activeB = disturbanceActive(B);

//         if (!activeA && !activeB) return result;

//         Function P = M.field;

//         if (embossActive(M.emboss)) P.value += 0.5 * (M.emboss.w + embossCutoffWidth(M));

//         if (testEnabled(TEST_HARD_DISTURBANCE)) {
//             W.value = P.value > 0.0 ? 1.0 : 0.0;
//         } else {
//             W = quinticTransition(P, M.disturbanceBlendWidth);
//         }

//         if (W.value <= 0.0) {
//             activeB = false;
//             W = zero;
//         } else if (W.value >= 1.0) {
//             activeA = false;
//             W = Function(1.0, vec2(0.0));
//         }
//     }

//     int count = int(activeA) + int(activeB);

//     for (int i = 0; i < count; i++) {
//         bool useB = !activeA || i == 1;

//         DisturbanceGPU properties = useB ? B : A;

//         float weight = useB ? W.value : 1.0 - W.value;
//         vec2 weightGradient = useB ? W.gradient : -W.gradient;

//         Function D = disturbance(point, properties);

//         float value = D.value * weight;
//         vec2 gradient = D.gradient * weight + D.value * weightGradient;

//         result.field.value += value * properties.params.x;
//         result.field.gradient += gradient * properties.params.x;

//         result.offset.value += value * properties.params.y;
//         result.offset.gradient += gradient * properties.params.y;
//     }

//     return result;
// }

DisturbanceContribution evaluateMaterialDisturbance(vec2 point, DisturbanceGPU properties, uint slot) {
    if (MATERIAL_DISTURBANCE_CACHE_ENABLED == 0u) return evaluateDisturbance(point, properties);

    if (!disturbanceActive(properties)) {
        Function zero = Function(0.0, vec2(0.0));
        return DisturbanceContribution(zero, zero);
    }

    uint layer = fragElementID * 2u + slot;

    vec3 cached = textureLod(U_CACHE(materialDisturbanceTexture), vec3(fragFieldUV, float(layer)), 0.0).rgb;

    return evaluateDisturbance(Function(cached.x, cached.yz), properties);
}

DisturbanceContribution resolveMaterialDisturbance(vec2 point, MatMapSample M) {
    Function zero = Function(0.0, vec2(0.0));
    DisturbanceContribution empty = DisturbanceContribution(zero, zero);

    DisturbanceGPU primary = loadMaterialDisturbance(M.baseMaterial);
    uint primarySlot = 0u;

    Function W = zero;
    bool evaluateSecondary = false;

    if (M.baseMaterial != M.patchMaterial) {
        DisturbanceGPU B = loadMaterialDisturbance(M.patchMaterial);

        bool activeA = disturbanceActive(primary);
        bool activeB = disturbanceActive(B);

        if (!activeA && !activeB) return empty;

        W = materialDisturbanceWeight(M, testEnabled(TEST_HARD_DISTURBANCE));

        if (W.value <= 0.0) {
            W = zero;
        } else if (W.value >= 1.0) {
            primary = B;
            primarySlot = 1u;
            W = zero;
        } else if (!activeA) {
            primary = B;
            primarySlot = 1u;
            W = Function(1.0 - W.value, -W.gradient);
        } else {
            evaluateSecondary = activeB;
        }
    }

    if (!disturbanceActive(primary)) return empty;

    DisturbanceContribution D1 = evaluateMaterialDisturbance(point, primary, primarySlot);

    if (W.value <= 0.0) return D1;

    DisturbanceContribution D2 = empty;

    if (evaluateSecondary) {
        D2 = evaluateMaterialDisturbance(point, loadMaterialDisturbance(M.patchMaterial), 1u);
    }

    return blendDisturbances(D1, D2, W);
}

DisturbanceContribution resolveBlendedDisturbance(vec2 point, MatMapSample M) {
    if (BLENDED_DISTURBANCE_CACHE_ENABLED == 0u || MATERIAL_DISTURBANCE_CACHE_ENABLED == 0u || testEnabled(TEST_HARD_DISTURBANCE)) {
        return resolveMaterialDisturbance(point, M);
    }

    Function zero = Function(0.0, vec2(0.0));
    DisturbanceContribution D = DisturbanceContribution(zero, zero);

    uint layer = fragElementID * 2u;
    float side = -1.0;

    if ((fragSurfaceInfo.w & 4u) != 0u) {
        vec4 cached = textureLod(U_CACHE(blendedDisturbanceTexture), vec3(fragFieldUV, float(layer)), 0.0);

        D.field = Function(cached.x, cached.yz);
        side = cached.w;
    }

    if ((fragSurfaceInfo.w & 8u) != 0u) {
        vec4 cached = textureLod(U_CACHE(blendedDisturbanceTexture), vec3(fragFieldUV, float(layer + 1u)), 0.0);

        D.offset = Function(cached.x, cached.yz);
        side = cached.w;
    }

    if (BLENDED_DISTURBANCE_CACHE_ENABLED == 2u && M.baseMaterial != M.patchMaterial) {
        ivec2 grid = textureSize(U_CACHE(blendedDisturbanceTexture), 0).xy;
        bool aligned = all(equal(grid, ivec2(playback.fieldExtent.xy))) && all(equal(grid, textureSize(U_CACHE(materialDisturbanceTexture), 0).xy));
        if (!aligned || abs(side) < 1.0) return resolveMaterialDisturbance(point, M);
    }

    return D;
}
