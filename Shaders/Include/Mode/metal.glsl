#include "../sceneSampling.glsl"
vec3 resolveMetalFresnel(float cosI, MaterialGPU material) {
    if (METAL_CACHE_ENABLED == 0u) return metal_fresnel(cosI, material.opticalA.rgb, material.opticalB.rgb);

    vec2 extent = vec2(textureSize(U_CACHE(metalTexture), 0).xy);

    float u = (cosI * (extent.x - 1.0) + 0.5) / extent.x;
    float v = (fragFieldUV.y * (extent.y - 1.0) + 0.5) / extent.y;

    return textureLod(U_CACHE(metalTexture), vec3(u, v, float(material.info.z)), 0.0).rgb;
}

vec3 shadeMetal(SurfaceData S, MaterialGPU material) {
    float cosI = clamp(S.normal.z, 0.0, 1.0);

    vec3 reflection = environmentStrength * sampleEnvironment(S.envUV, S.envDx, S.envDy);
    vec3 F_C = resolveMetalFresnel(cosI, material);

    return reflection * F_C;
}