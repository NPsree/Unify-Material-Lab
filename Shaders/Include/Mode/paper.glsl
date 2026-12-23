layout(set = 0, binding = 35) uniform sampler2D irradianceMap;
layout(set = 0, binding = 36) uniform sampler2D fibreMap;

float napNoise(vec2 p) {
    vec2 cell = floor(p);
    vec2 fraction = fract(p);
    fraction = fraction * fraction * (3.0 - 2.0 * fraction);
    vec2 uv = (cell + fraction + 0.5) / vec2(textureSize(fibreMap, 0));
    return textureLod(fibreMap, uv, 0.0).w;
}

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
        float pile = smoothstep(0.0, 0.85, sheen);

        float fibreScale = mix(1.6, 1.0, pile);
        float fibreRelief = mix(0.55, 0.075, pile);
        float fibrePigment = mix(0.25, 0.015, pile);
        float grainStrength = mix(1.0, 0.35, pile);

        vec4 f = textureLod(fibreMap, p / (vec2(textureSize(fibreMap, 0)) * fibreScale), 0.0);
        N = normalize(N - vec3(f.xy, 0.0) * (N.z * fibreRelief * roughness * fibres));
        dye *= max(0.0, 1.0 + grainStrength * grain * f.w + fibrePigment * fibres * f.z);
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
        vec2 p = S.position.xy + 0.5 * panelSize;

        // Fibre orientation field
        vec2 bend = sin(mat2(0.011, -0.026, 0.023, 0.009) * p);
        vec2 q = p + 22.0 * bend;
        vec2 u = mat2(0.8, 0.6, -0.6, 0.8) * q;
        vec2 v = mat2(0.94, -0.342, 0.342, 0.94) * q;
        float a = napNoise(u / vec2(105.0, 58.0));
        float b = napNoise(v / vec2(48.0, 82.0) + vec2(137.0, 251.0));
        vec2 nap = vec2(0.42 + 0.30 * (a + b), 0.25 * (a - b));

        // Directional sheen
        vec3 pileNormal = normalize(N + vec3(nap * N.z * N.z, 0.0));
        vec2 sheenUV = environmentUVUnit(pileNormal);
        sheenUV.y = 0.5 + 0.5 * clamp(sheenUV.y, margin, 1.0 - margin);
        vec4 velvet = textureLod(irradianceMap, sheenUV, 0.0);
        vec3 tint = sheen * sqrt(clamp(dye, 0.0, 1.0));
        colour *= 1.0 - clamp(tint * velvet.a, 0.0, 1.0);
        colour += tint * velvet.rgb;
    }

    return colour * material.opticalB.w;
}