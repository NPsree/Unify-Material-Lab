vec3 resolveMetalFresnel(float cosI, MaterialGPU material) {
    if (METAL_CACHE_ENABLED == 0u) return metal_fresnel(cosI, material.opticalA.rgb, material.opticalB.rgb);

    float extent = float(textureSize(metalTexture, 0).x);
    float u = (cosI * (extent - 1.0) + 0.5) / extent;

    return textureLod(metalTexture, vec3(u, 0.5, float(material.info.z)), 0.0).rgb;
}

vec3 shadeMetal(SurfaceData S, MaterialGPU material) {
    float cosI = clamp(S.normal.z, 0.0, 1.0);

    vec3 reflection = environmentStrength * sampleEnvironment(S.envUV, S.envDx, S.envDy);
    vec3 F_C = resolveMetalFresnel(cosI, material);

    return reflection * F_C;
}