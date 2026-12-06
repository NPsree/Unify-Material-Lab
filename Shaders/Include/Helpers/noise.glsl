Function3D valueNoise3D(vec3 point, uint seed, bool calculateGradient, bool quintic) {    ivec3 cell = ivec3(floor(point));
    vec3 local = fract(point);
    vec3 u = quintic ? quinticSmooth(local) : cubicSmooth(local);

    float n000 = hash3D(cell + ivec3(0, 0, 0), seed);
    float n100 = hash3D(cell + ivec3(1, 0, 0), seed);
    float n010 = hash3D(cell + ivec3(0, 1, 0), seed);
    float n110 = hash3D(cell + ivec3(1, 1, 0), seed);

    float n001 = hash3D(cell + ivec3(0, 0, 1), seed);
    float n101 = hash3D(cell + ivec3(1, 0, 1), seed);
    float n011 = hash3D(cell + ivec3(0, 1, 1), seed);
    float n111 = hash3D(cell + ivec3(1, 1, 1), seed);

    Function3D result = trilinear(n000, n100, n010, n110, n001, n101, n011, n111, u, calculateGradient);

    if (calculateGradient) result.gradient *= quintic ? quinticDerivative(local) : cubicDerivative(local);

    return result;
}

Function3D valueNoise3D(vec3 point, uint seed, bool calculateGradient) {
    return valueNoise3D(point, seed, calculateGradient, false);
}