Function embossField(MatMapSample M) {
    if (!embossActive(M.emboss)) return Function(0.0, vec2(0.0));
    return cubicTransition(M.field, M.emboss.w);
}