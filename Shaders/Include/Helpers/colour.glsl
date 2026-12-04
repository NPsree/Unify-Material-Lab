vec3 srgbToLinear(vec3 c) {
    return mix(
        c / 12.92,
        pow((c + 0.055) / 1.055, vec3(2.4)),
        step(vec3(0.04045), c)
    );
}

vec3 linearToSrgb(vec3 c) {
    c = max(c, vec3(0.0));

    return mix(
        12.92 * c,
        1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055,
        step(vec3(0.0031308), c)
    );
}

vec3 wavelengthToRGB(float nm) {
    if (nm < 380.0 || nm > 750.0)
        return vec3(0.0);

    if (nm < 440.0)
        return vec3((440.0 - nm) / 60.0, 0.0, 1.0);

    if (nm < 490.0)
        return vec3(0.0, (nm - 440.0) / 50.0, 1.0);

    if (nm < 510.0)
        return vec3(0.0, 1.0, (510.0 - nm) / 20.0);

    if (nm < 580.0)
        return vec3((nm - 510.0) / 70.0, 1.0, 0.0);

    if (nm < 645.0)
        return vec3(1.0, (645.0 - nm) / 65.0, 0.0);

    return vec3(1.0, 0.0, 0.0);
}
