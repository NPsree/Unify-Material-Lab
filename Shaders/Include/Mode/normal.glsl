void render_norm() {
    vec2 pixel = qt_TexCoord0 * panelSize;
    vec2 p = pixel - panelSize * 0.5;

    Function R_data = ripple(p);
    Function F = field(p, R_data);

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

    Function H = height(F, R_data);

    // Outward-facing upper surface normal
    vec3 N = normalize(vec3(
        -H.gradient,
        1.0
    ));

    // Convert normal from [-1, 1] to [0, 1]
    vec3 colour = N * 0.5 + 0.5;

    fragColor = vec4(colour, 1.0) * mask * qt_Opacity;
}
