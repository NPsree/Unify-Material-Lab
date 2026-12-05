float materialCoverage(MatMapSample M, float footprint) {
    float width = M.boundaryBlendWidth * footprint;
    return cubicTransition(M.field.value, width);
}