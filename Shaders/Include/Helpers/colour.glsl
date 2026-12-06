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

float asymmetricGaussian(float lambda, float centre, float left, float right) {
    float t = (lambda - centre) * (lambda < centre ? left : right);

    return exp(-0.5 * t * t);
}

vec3 wavelengthToXYZ(float lambda) {
    float X = 0.362 * asymmetricGaussian(lambda, 442.0, 0.0624, 0.0374) + 1.056 * asymmetricGaussian(lambda, 599.8, 0.0264, 0.0323) - 0.065 * asymmetricGaussian(lambda, 501.1, 0.0490, 0.0382);

    float Y = 0.821 * asymmetricGaussian(lambda, 568.8, 0.0213, 0.0247) + 0.286 * asymmetricGaussian(lambda, 530.9, 0.0613, 0.0322);

    float Z = 1.217 * asymmetricGaussian(lambda, 437.0, 0.0845, 0.0278) + 0.681 * asymmetricGaussian(lambda, 459.0, 0.0385, 0.0725);

    return vec3(X, Y, Z);
}

vec3 xyzToLinearRGB(vec3 xyz) {
    return vec3(
        dot(xyz, vec3(3.2406, -1.5372, -0.4986)),
        dot(xyz, vec3(-0.9689, 1.8758, 0.0415)),
        dot(xyz, vec3(0.0557, -0.2040, 1.0570))
    );
}

float illuminantD65(float lambda) {
    const float values[40] = float[40](
        50.0, 54.6, 82.8, 91.5, 93.4, 86.7, 104.9, 117.0,
        117.8, 114.9, 115.9, 108.8, 109.4, 107.8, 104.8, 107.7,
        104.4, 104.0, 100.0, 96.3, 95.8, 88.7, 90.0, 89.6,
        87.7, 83.3, 83.7, 80.0, 80.2, 82.3, 78.3, 69.7,
        71.6, 74.3, 61.6, 69.9, 75.1, 63.6, 46.4, 66.8
    );

    float index = clamp((lambda - 380.0) / 10.0, 0.0, 39.0);

    int lower = int(floor(index));
    int upper = min(lower + 1, 39);

    return mix(values[lower], values[upper], fract(index));
}