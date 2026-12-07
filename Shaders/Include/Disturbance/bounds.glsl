float disturbanceUpperBound(DisturbanceGPU D) {
    if (!disturbanceActive(D)) return 0.0;

    return abs(D.params.x);
}