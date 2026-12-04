void render_abs() {
    vec2 pixel = qt_TexCoord0 * panelSize;

    vec2 p = pixel - panelSize * 0.5;

    Function R_data = ripple(p);
    Function F = field(p, R_data);
    Function H = height(F, R_data);
    Function R = ripple(p / a);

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
    vec3 N = normalize(vec3(-H.gradient, 1.0));

    // ============================================================
    // CHROMATIC ABERRATION
    // ============================================================

    int samples = max(colours, 2);

    float step_size = (750.0 - 380.0) / float(samples - 1);

    vec3 rgbSum = vec3(0.0);
    vec3 weightSum = vec3(0.0);
    float alphaSum = 0.0;

    // Background plane
    float bgZ = -b - backgroundGap;

    // Lower glass plane
    float exitZ = -b;

    for (int i = 0; i < samples; i++) {

        float lambda = 380.0 + float(i) * step_size;

        // Spectral weighting
        vec3 spectralMask = wavelengthToRGB(lambda);

        // Refractive index for this wavelength
        float mu_a = mu_lambda(lambda);

        // Refraction
        vec3 T = refract(I, N, 1.0 / mu_a);

        // ========================================================
        // GLASS EXIT INTERSECTION
        // ========================================================

        // A non-downward ray cannot reach the lower plane
        if (T.z >= -0.00001) {
            continue;
        }

        float sExit = (exitZ - P0.z) / T.z;

        vec3 PExit = P0 + sExit * T;

        // Approximate distance inside the glass
        float pathLength = sExit > 0.0
                         ? length(PExit - P0)
                         : 0.0;

        // ========================================================
        // BACKGROUND INTERSECTION
        // ========================================================

        float sBg = (bgZ - P0.z) / T.z;

        vec3 Pbg = P0 + sBg * T;

        vec2 samplePoint = Pbg.xy + panelSize * 0.5;

        vec4 tex = p2c(samplePoint);

        // ========================================================
        // BEER-LAMBERT ABSORPTION
        // ========================================================

        float trans = transmission(
            pathLength,
            spectralMask
        );

        // ========================================================
        // COLOUR SUMMATION
        // ========================================================

        rgbSum += tex.rgb * spectralMask * trans;
        weightSum += spectralMask;
        alphaSum += tex.a;
    }

    vec3 rgb = rgbSum / max(weightSum, vec3(0.00001));
    float alpha = alphaSum / float(samples);

    fragColor = vec4(rgb, alpha) * mask * qt_Opacity;
}
