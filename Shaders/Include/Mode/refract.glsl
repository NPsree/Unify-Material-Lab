void render_col() {
    vec2 pixel = qt_TexCoord0 * panelSize;

    vec2 p = pixel - panelSize * 0.5;

    Function R_data = ripple(p);
    Function F = field(p, R_data);
    Function H = height(F, R_data);
    float z0 = H.value;
    float q = F.value;

    float aa = max(fwidth(q), 0.000001);
    float mask = smoothstep(-aa, aa, q);

    // if (q <= 0.0) {
    //     fragColor = vec4(0.0);
    //     return;
    // }

    if (q <= 0.0) {
        discard;
    }

    // Entry point on upper surface
    vec3 P0 = vec3(p, z0);

    // First refraction
    vec3 I = vec3(0.0, 0.0, -1.0);
    vec3 N = normalize(vec3(-1.0 * H.gradient, 1.0));
    vec3 T = refract(I, N, 1.0 / mu);

    // Background plane
    float bgZ = -b - backgroundGap;

    // Distance along refracted ray
    float s = (bgZ - P0.z) / T.z;

    // Intersection with background plane
    vec3 Pbg = P0 + s * T;

    // Convert back to panel coordinates
    vec2 samplePoint = Pbg.xy + panelSize * 0.5;

    // Sample background
    vec4 colour = p2c(samplePoint);

    fragColor = colour * mask * qt_Opacity;
}
