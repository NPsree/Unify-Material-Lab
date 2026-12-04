void render_blur() {
    vec2 pixel = qt_TexCoord0 * panelSize;

    vec2 p = pixel - panelSize * 0.5;

    Function R_data = ripple(p);
    Function F = field(p, R_data);
    float q = F.value;

    // if (q <= 0.0) {
    //     fragColor = vec4(0.0);
    //     return;
    // }

    Function H = height(F, R_data);

    float z0 = H.value;

    // Approximate signed distance to the boundary, in pixels
    float edgeDistance = q / max(length(F.gradient), 0.00001);

    // Blend refraction into the background over edgeBlend pixels
    float edgeBlend = smoothstep(0.0, edgeBlendWidth, edgeDistance);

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

        float blurLevel = blurFromPath(pathLength);
        vec4 tex = sampleBlurred(samplePoint, blurLevel);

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

    // ============================================================
    // Environment Rflection
    // ============================================================

    vec3 R = reflect(I, N);
    vec3 reflection = environmentStrength * sampleEnvironment(R);
    float F0 = (mu - 1.0) / (mu + 1.0);

    // Fresnel Calculation
    F0 *= F0;
    float cosTheta = clamp(dot(-I, N), 0.0, 1.0);
    float F_C = F0 + (1.0 - F0) * pow(1.0 - cosTheta, 5.0);
    vec3 colour = mix(rgb, reflection, F_C);


    // Original background at this pixel, without refraction
    vec3 background = p2c(pixel).rgb;

    if (q <= 0.0)
        discard;

    float opacity = edgeBlend * qt_Opacity;

    fragColor = vec4(colour * opacity, opacity);

    // // Gradually introduce the glass effect
    // vec3 finalColor = mix(background, colour, edgeBlend);

    // if (q <= 0.0) {
    //     discard;
    // }

    // fragColor = vec4(finalColor, 1.0) * qt_Opacity;
}
