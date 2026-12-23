layout(set = 0, binding = 35) uniform sampler2D irradianceMap;
layout(set = 0, binding = 36) uniform sampler2D fibreMap;

vec3 shadePaper(SurfaceData S, MaterialGPU material) {
    // Pigmentation
    vec2 uv = clamp(qt_TexCoord0, 0.0, 1.0);

    vec3 dye = mix(material.opticalA.rgb, material.opticalB.rgb, dot(uv, vec2(0.4, 0.6)));

    float roughness = clamp(material.surface.x, 0.0, 1.0);
    float fibres = material.surface.z;
    float sheen = material.surface.w;
    float grain = material.opticalA.w;

    vec3 N = S.normal;

    // Microscopic surface
    if (fibres > 0.0 || grain > 0.0) {
        vec2 p = S.position.xy + 0.5 * panelSize;

        vec4 f = textureLod(fibreMap, p / (vec2(textureSize(fibreMap, 0)) * 1.6), 0.0);

        N = normalize(N - vec3(f.xy, 0.0) * (N.z * 0.55 * roughness * fibres));

        dye *= max(0.0, 1.0 + grain * f.w + 0.25 * fibres * f.z);
    }

    // Environmental lighting coordinates
    vec2 lightUV = environmentUVUnit(N);

    float margin = 1.0 / float(textureSize(irradianceMap, 0).y);

    lightUV.y = 0.5 * clamp(lightUV.y, margin, 1.0 - margin);

    // Diffuse lighting
    vec3 diffuse = textureLod(irradianceMap, lightUV, 0.0).rgb;

    vec3 colour = dye * diffuse;

    // Velvet sheen
    if (sheen > 0.0) {
        vec4 velvet = textureLod(irradianceMap, lightUV + vec2(0.0, 0.5), 0.0);

        vec3 tint = sheen * sqrt(clamp(dye, 0.0, 1.0));

        colour *= 1.0 - clamp(tint * velvet.a, 0.0, 1.0);

        colour += tint * velvet.rgb;
    }

    return colour * material.opticalB.w;
}