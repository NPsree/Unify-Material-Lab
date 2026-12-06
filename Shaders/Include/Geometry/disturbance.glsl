// Function disturbance(vec2 point) {
//     float scale = disturbanceFrequency / sqrt(panelSize.x * panelSize.y);

//     vec3 p = vec3(point * scale, frame.time * disturbanceSpeed);

//     Function3D N = gradientNoise3D(p, disturbanceSeed, true);

//     return Function(N.value, N.gradient.xy * scale);
// }

Function disturbance(vec2 point) {
    MatMapGPU map;

    map.info = uvec4(MATMAP_MARBLE, 0u, 0u, disturbanceSeed);
    map.pattern = vec4(disturbanceFrequency, 0.5, disturbanceTurbulence, disturbanceSpeed);
    map.boundary = vec4(0.0);
    map.emboss = vec4(0.0);

    vec2 uv = point / panelSize + 0.5;

    return marbleField(uv, map, true);
}