vec3 shadeMetal(SurfaceData S, MaterialGPU material) {
    float cosI = clamp(S.normal.z, 0.0, 1.0);
    vec3 reflection = environmentStrength * sampleEnvironment(S.envUV, S.envDx, S.envDy);
    vec3 F_C = metal_fresnel(cosI, material.metalFresnelA.rgb, material.metalFresnelB.rgb);
    return reflection * F_C;
}