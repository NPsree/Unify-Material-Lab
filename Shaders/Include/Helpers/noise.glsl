Function3D valueNoise3D(vec3 point, uint seed, bool calculateGradient, bool quintic, int cacheSlot) {
    
    NOISE_BEGIN(0);
    ivec3 cell = ivec3(floor(point));
    vec3 local = fract(point);
    vec3 u = quintic ? quinticSmooth(local) : cubicSmooth(local);

    NOISE_BEGIN(1);
    vec4 lower;
    vec4 upper;

    #ifdef UNIFY_NOISE_CACHE
        if (!loadCachedCorners(cell, seed, cacheSlot, lower, upper))
    #endif
    {hashCorners3D(cell, seed, lower, upper);}
    NOISE_END(1);

    NOISE_BEGIN(2);
    Function3D result = trilinear(lower.x, lower.y, lower.z, lower.w, upper.x, upper.y, upper.z, upper.w, u, calculateGradient);
    if (calculateGradient) result.gradient *= quintic ? quinticDerivative(local) : cubicDerivative(local);
    NOISE_END(2);
    NOISE_END(0);
    return result;
}

Function3D valueNoise3D(vec3 point, uint seed, bool calculateGradient, bool quintic) {
    return valueNoise3D(point, seed, calculateGradient, quintic, -1);
}

Function3D valueNoise3D(vec3 point, uint seed, bool calculateGradient) {
    return valueNoise3D(point, seed, calculateGradient, false, -1);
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
