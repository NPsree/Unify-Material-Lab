vec3 shadeMetal(SurfaceData S) {
    vec3 I = vec3(0.0, 0.0, -1.0);

    float cosI = clamp(dot(-I, S.normal), 0.0, 1.0);

    vec3 reflection = environmentStrength * sampleEnvironment(S.envUV, S.envDx, S.envDy);

    vec3 F_C = metal_fresnel(cosI);

    return reflection * F_C;
}