float materialCoverage(MatMapSample M, float footprint) {
    float width = M.boundaryBlendWidth * footprint;
    float value = M.field.value;
    if (embossActive(M.emboss)) value += 0.5 * (M.emboss.w + width);
    return cubicTransition(value, width);
}