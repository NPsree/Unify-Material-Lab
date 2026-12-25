float dielectricFresnel(float cosI, float F0) {
    float q = 1.0 - clamp(cosI, 0.0, 1.0);
    float q2 = q * q;
    float q5 = q2 * q2 * q;

    return F0 + (1.0 - F0) * q5;
}

vec3 shadePlastic(SurfaceData S, MaterialGPU material) {
    vec3 pigmentation = material.opticalA.rgb;
    float F0 = material.opticalA.w;
    float diffuseStrength = material.surface.z;

    vec3 N = S.normal;

    // Diffuse environment illumination
    vec2 lightUV = environmentUVUnit(N);
    float margin = 1.0 / float(textureSize(irradianceMap, 0).y);
    lightUV.y = 0.5 * clamp(lightUV.y, margin, 1.0 - margin);

    vec3 irradiance = textureLod(irradianceMap, lightUV, 0.0).rgb;
    vec3 diffuse = pigmentation * irradiance * diffuseStrength;

    // Dielectric surface reflection
    float F = dielectricFresnel(N.z, F0);

    vec3 reflection = environmentStrength * sampleEnvironment(S.envUV, S.envDx, S.envDy);

    // Combine surface and body contributions
    return mix(diffuse, reflection, F);
}