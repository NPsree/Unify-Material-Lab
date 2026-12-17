float embossCutoffWidth(MatMapSample M) {
    return M.emboss.w * 0.2;
}

Function materialDisturbanceWeight(MatMapSample M, bool hardTransition) {
    Function P = M.field;
    if (embossActive(M.emboss)) P.value += 0.5 * (M.emboss.w + embossCutoffWidth(M));
    if (hardTransition) return Function(P.value > 0.0 ? 1.0 : 0.0, vec2(0.0));
    return quinticTransition(P, M.disturbanceBlendWidth);
}

