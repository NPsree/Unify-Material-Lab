layout(set = 0, binding = 35) uniform sampler2D irradianceMap;
layout(set = 0, binding = 36) uniform sampler2D fibreMap;

vec3 shadePaper(SurfaceData S, MaterialGPU material) {
    // Pigmentation
    vec2 uv = clamp(qt_TexCoord0, 0.0, 1.0);

    vec3 dye = mix(material.opticalA.rgb, material.opticalB.rgb, dot(uv, vec2(0.4, 0.6)));

    float roughness = clamp(material.surface.x, 0.0, 1.0);
    float fibres = material.surface.z;
    float grain = material.opticalA.w;

    vec3 N = S.normal;

    // Microscopic surface
    if (fibres > 0.0 || grain > 0.0) {
        vec2 p = S.position.xy + 0.5 * panelSize;

        vec4 f = textureLod(fibreMap, p / vec2(textureSize(fibreMap, 0)), 0.0);

        N = normalize(N - vec3(f.xy, 0.0) * (N.z * 0.32 * roughness * fibres));

        dye *= max(0.0, 1.0 + grain * f.w + 0.20 * fibres * f.z);
    }

    // Diffuse environmental lighting
    vec3 light = textureLod(irradianceMap, environmentUVUnit(N), 0.0).rgb;

    return dye * light * material.opticalB.w;
}