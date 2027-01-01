#include "../sceneSampling.glsl"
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

    float scatteringStrength = material.opticalB.x;
    float scatteringFalloff = material.opticalB.y;
    float translucency = material.opticalB.z;
    float blurLevel = material.opticalB.w;

    float thickness = max(S.position.z, 0.0) / max(b, 0.001);
    float opticalDepth = scatteringFalloff * thickness;
    float attenuation = exp(-opticalDepth);
    float diffusion = 1.0 - attenuation;
    vec3 N = S.normal;

    // Diffuse environment illumination
    vec2 lightUV = environmentUVUnit(N);
    float margin = 1.0 / float(textureSize(U_ENV(irradianceMap), 0).y);
    lightUV.y = 0.5 * clamp(lightUV.y, margin, 1.0 - margin);

    vec3 irradiance = textureLod(U_ENV(irradianceMap), lightUV, 0.0).rgb;
    vec3 diffuse = pigmentation * irradiance * diffuseStrength;

    // Approximate subsurface scattering
    if (scatteringStrength > 0.0) {
        vec2 backUV = environmentUVUnit(-N);
        backUV.y = 0.5 * clamp(backUV.y, margin, 1.0 - margin);

        vec3 backLight = textureLod(U_ENV(irradianceMap), backUV, 0.0).rgb;

        vec3 scatterColour = sqrt(max(pigmentation, vec3(0.0)));
        vec3 scattering = scatterColour * backLight * attenuation;

        diffuse += scattering * diffuseStrength * scatteringStrength;
    }

    // Thickness-dependent translucency
    if (translucency > 0.0) {
        vec2 samplePoint = S.position.xy + 0.5 * panelSize;

        float plasticBlurPower = material.surface.w;
        float effectiveBlur = plasticBlurPower == 0.0 ? blurLevel : blurLevel * pow(diffusion, plasticBlurPower);
        float transmission = translucency * pow(attenuation, 0.5);

        vec3 background = sampleBlurred(samplePoint, effectiveBlur).rgb;

        vec3 pigment = clamp(pigmentation, vec3(0.001), vec3(1.0));
        vec3 tint = pow(pigment, vec3(0.35 * thickness));
        vec3 transmitted = background * tint;

        diffuse = mix(diffuse, transmitted, transmission);
    }

    // Dielectric surface reflection
    float F = dielectricFresnel(N.z, F0);
    vec3 reflection = environmentStrength * sampleEnvironment(S.envUV, S.envDx, S.envDy);
    return mix(diffuse, reflection, F);
}