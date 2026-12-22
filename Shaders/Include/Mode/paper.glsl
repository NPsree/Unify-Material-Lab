vec3 shadePaper(SurfaceData S, MaterialGPU material) {
    // Gradient
    vec2 uv = clamp(qt_TexCoord0, 0.0, 1.0);

    float t = dot(uv, vec2(0.4, 0.6));

    vec3 dye = mix(material.opticalA.rgb, material.opticalB.rgb, t);

    // Environmental lighting
    float roughness = clamp(material.surface.x, 0.0, 1.0);

    float lastMip = float(textureQueryLevels(environmentMap) - 1);

    float lod = max(0.0, lastMip - mix(5.0, 2.0, roughness));

    vec3 sky = textureLod(environmentMap, environmentUVUnit(S.normal), lod).rgb;

    // Soft directional lighting
    vec3 light = normalize(vec3(-0.55, -0.75, 0.85));

    float key = max(dot(S.normal, light), 0.0);

    vec3 lighting = vec3(0.52 + 0.55 * key) + material.opticalB.w * sky;

    // Surface grain
    ivec2 pixel = ivec2(floor(uv * panelSize));

    float grain = hash3D(ivec3(pixel, 0), 71u) * 2.0 - 1.0;

    return dye * lighting * (1.0 + grain * material.opticalA.w);
}
