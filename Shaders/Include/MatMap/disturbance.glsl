DisturbanceContribution resolveMaterialDisturbance(vec2 point, MatMapSample M) {
    DisturbanceGPU A = loadMaterialDisturbance(M.baseMaterial);

    if (M.baseMaterial == M.patchMaterial) return evaluateDisturbance(point, A);

    DisturbanceGPU B = loadMaterialDisturbance(M.patchMaterial);

    bool activeA = disturbanceActive(A);
    bool activeB = disturbanceActive(B);
    Function zero = Function(0.0, vec2(0.0));
    if (!activeA && !activeB) return DisturbanceContribution(zero, zero);

    Function P = M.field;

    if (embossActive(M.emboss)) P.value += 0.5 * (M.emboss.w + embossCutoffWidth(M));

    if (testEnabled(TEST_HARD_DISTURBANCE)) {
        if (P.value > 0.0) return evaluateDisturbance(point, B);
        return evaluateDisturbance(point, A);
    }
    Function W = quinticTransition(P, M.disturbanceBlendWidth);
    if (W.value <= 0.0) return evaluateDisturbance(point, A);
    if (W.value >= 1.0) return evaluateDisturbance(point, B);

    if (activeA != activeB) {
        DisturbanceGPU properties = activeB ? B : A;

        float weight = activeB ? W.value : 1.0 - W.value;
        vec2 weightGradient = activeB ? W.gradient : -W.gradient;

        if (weight <= 0.0) return DisturbanceContribution(zero, zero);

        Function D = disturbance(point, properties);

        float value = D.value * weight;
        vec2 gradient = D.gradient * weight + D.value * weightGradient;

        Function F = Function(value * properties.params.x, gradient * properties.params.x);
        Function O = Function(value * properties.params.y, gradient * properties.params.y);

        return DisturbanceContribution(F, O);
    }

    DisturbanceContribution D1 = evaluateDisturbance(point, A);
    DisturbanceContribution D2 = evaluateDisturbance(point, B);

    return blendDisturbances(D1, D2, W);
}

// DisturbanceContribution resolveMaterialDisturbance(vec2 point, MatMapSample M) {
//     uint materialID = M.field.value > 0.0 ? M.patchMaterial : M.baseMaterial;

//     return evaluateDisturbance(point, loadMaterialDisturbance(materialID));
// }
