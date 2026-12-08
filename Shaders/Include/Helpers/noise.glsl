Function3D valueNoise3D(vec3 point, uint seed, bool calculateGradient, bool quintic) {
    
    NOISE_BEGIN(0);
    ivec3 cell = ivec3(floor(point));
    vec3 local = fract(point);
    vec3 u = quintic ? quinticSmooth(local) : cubicSmooth(local);

    NOISE_BEGIN(1);
    float n000 = hash3D(cell + ivec3(0, 0, 0), seed);
    float n100 = hash3D(cell + ivec3(1, 0, 0), seed);
    float n010 = hash3D(cell + ivec3(0, 1, 0), seed);
    float n110 = hash3D(cell + ivec3(1, 1, 0), seed);

    float n001 = hash3D(cell + ivec3(0, 0, 1), seed);
    float n101 = hash3D(cell + ivec3(1, 0, 1), seed);
    float n011 = hash3D(cell + ivec3(0, 1, 1), seed);
    float n111 = hash3D(cell + ivec3(1, 1, 1), seed);
    NOISE_END(1);

    NOISE_BEGIN(2);
    Function3D result = trilinear(n000, n100, n010, n110, n001, n101, n011, n111, u, calculateGradient);
    if (calculateGradient) result.gradient *= quintic ? quinticDerivative(local) : cubicDerivative(local);
    NOISE_END(2);
    NOISE_END(0);
    return result;
}

Function3D valueNoise3D(vec3 point, uint seed, bool calculateGradient) {
    return valueNoise3D(point, seed, calculateGradient, false);
}

Function3D gradientNoise3D(vec3 point, uint seed, bool calculateGradient) {
    NOISE_BEGIN(3);
    ivec3 cell = ivec3(floor(point));
    vec3 local = fract(point);

    vec3 u = quinticSmooth(local);
    vec3 du = quinticDerivative(local);

    float value = 0.0;
    vec3 gradient = vec3(0.0);

    for (int i = 0; i < 8; i++) {
        ivec3 corner = ivec3(i & 1, (i >> 1) & 1, (i >> 2) & 1);
        vec3 offset = vec3(corner);

        vec3 G = hashGradient3D(cell + corner, seed);

        float contribution = dot(G, local - offset);

        vec3 W = mix(1.0 - u, u, offset);
        float weight = W.x * W.y * W.z;

        value += weight * contribution;

        if (calculateGradient) {
            vec3 dW = (2.0 * offset - 1.0) * du;
            vec3 weightGradient = dW * vec3(W.y * W.z, W.x * W.z, W.x * W.y);

            gradient += contribution * weightGradient + weight * G;
        }
    }

    Function3D result = Function3D(value * 0.70710678118, gradient * 0.70710678118);
    NOISE_END(3);
    return result;
}
