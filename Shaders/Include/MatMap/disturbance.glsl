DisturbanceContribution resolveMaterialDisturbance(vec2 point, MatMapSample M) {
    DisturbanceGPU A = loadMaterialDisturbance(M.baseMaterial);

    if (M.baseMaterial == M.patchMaterial) return evaluateDisturbance(point, A);

    DisturbanceGPU B = loadMaterialDisturbance(M.patchMaterial);

    if (!disturbanceActive(A) && !disturbanceActive(B)) return evaluateDisturbance(point, A);

    Function P = M.field;

    if (embossActive(M.emboss)) P.value += 0.5 * (M.emboss.w + embossCutoffWidth(M));

    if (testEnabled(TEST_HARD_DISTURBANCE)) {
        if (P.value > 0.0) return evaluateDisturbance(point, B);
        return evaluateDisturbance(point, A);
    }
    Function W = quinticTransition(P, M.disturbanceBlendWidth);

    if (W.value <= 0.0) return evaluateDisturbance(point, A);
    if (W.value >= 1.0) return evaluateDisturbance(point, B);

    DisturbanceContribution D1 = evaluateDisturbance(point, A);
    DisturbanceContribution D2 = evaluateDisturbance(point, B);

    return blendDisturbances(D1, D2, W);
}