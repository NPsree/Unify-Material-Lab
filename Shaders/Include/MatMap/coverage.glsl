float materialCoverage(MatMapSample M, float footprint) {
    float width = testEnabled(TEST_HARD_COVERAGE) ? 0.0 : M.boundaryBlendWidth * footprint;
    float value = M.field.value;
    if (embossActive(M.emboss)) value += 0.5 * (M.emboss.w + embossCutoffWidth(M) + width);
    if (testEnabled(TEST_HARD_COVERAGE)) return value > 0.0 ? 1.0 : 0.0;
    return cubicTransition(value, width);
}