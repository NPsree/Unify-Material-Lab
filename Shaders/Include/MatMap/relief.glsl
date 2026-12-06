float embossCutoffWidth(MatMapSample M) {
    return M.emboss.w * 0.2;
}

Function embossField(MatMapSample M) {
    if (!embossActive(M.emboss)) return Function(0.0, vec2(0.0));

    return filteredCubicTransition(M.field, M.emboss.w, embossCutoffWidth(M));
}