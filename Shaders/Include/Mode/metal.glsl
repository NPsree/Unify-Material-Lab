void render_metal() {

    vec2 pixel = qt_TexCoord0 * panelSize;
    vec2 p = pixel - panelSize * 0.5;

    Function R_data = ripple(p);
    Function F = field(p, R_data);

    float q = F.value;

    // if (q <= 0) {
    //     fragColor = vec4(0.0);
    //     return;
    // }

    // Approximate signed distance to the boundary, in pixels
    float edgeDistance = q / max(length(F.gradient), 0.00001);

    // Blend refraction into the background over edgeBlend pixels
    float edgeBlend = smoothstep(0.0, edgeBlendWidth, edgeDistance);


    // Surface geometry
    Function H = height(F, R_data);

    vec3 I = vec3(0.0, 0.0, -1.0);
    vec3 N = normalize(vec3(-H.gradient, 1.0));

    // Reflection direction
    vec3 R = reflect(I, N);

    // Angle of incidence
    float cosI = clamp(dot(-I, N), 0.0, 1.0);

    // Environment reflection
    // vec3 reflection = srgbToLinear(sampleEnvironment(R));
    vec3 reflection = environmentStrength * sampleEnvironment(R);

    vec3 F_C = metal_fresnel(cosI);

    vec3 colour = reflection * F_C;

    // colour = linearToSrgb(colour);

    // Original background at this pixel, without refraction
    vec3 background = p2c(pixel).rgb;

    if (q <= 0.0) {
        discard;
    }

    float opacity = edgeBlend * qt_Opacity;

    fragColor = vec4(colour * opacity, opacity);

    // Gradually introduce the glass effect
    // vec3 finalColor = mix(background, colour, edgeBlend);

    // fragColor = vec4(finalColor, 1.0) * qt_Opacity;
}
