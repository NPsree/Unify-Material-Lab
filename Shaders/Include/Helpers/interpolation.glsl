float cubicSmooth(float u) {
    return u * u * (3.0 - 2.0 * u);
}

vec3 cubicSmooth(vec3 u) {
    return u * u * (3.0 - 2.0 * u);
}

float cubicDerivative(float u) {
    return 6.0 * u * (1.0 - u);
}

vec3 cubicDerivative(vec3 u) {
    return 6.0 * u * (1.0 - u);
}

float cubicTransition(float value, float width) {
    if (width <= 0.0) return value > 0.0 ? 1.0 : 0.0;
    float u = clamp(0.5 + value / width, 0.0, 1.0);
    return cubicSmooth(u);
}

Function cubicTransition(Function P, float width) {
    if (width <= 0.0) return Function(P.value > 0.0 ? 1.0 : 0.0, vec2(0.0));

    float u = clamp(0.5 + P.value / width, 0.0, 1.0);

    float value = cubicSmooth(u);
    vec2 gradient = vec2(0.0);

    if (u > 0.0 && u < 1.0) gradient = cubicDerivative(u) * P.gradient / width;

    return Function(value, gradient);
}

Function3D trilinear(float n000, float n100, float n010, float n110, float n001, float n101, float n011, float n111, vec3 u, bool calculateGradient) {
    float x00 = mix(n000, n100, u.x);
    float x10 = mix(n010, n110, u.x);
    float x01 = mix(n001, n101, u.x);
    float x11 = mix(n011, n111, u.x);

    float y0 = mix(x00, x10, u.y);
    float y1 = mix(x01, x11, u.y);

    float value = mix(y0, y1, u.z);
    vec3 gradient = vec3(0.0);

    if (calculateGradient) {
        float dx0 = mix(n100 - n000, n110 - n010, u.y);
        float dx1 = mix(n101 - n001, n111 - n011, u.y);

        gradient.x = mix(dx0, dx1, u.z);
        gradient.y = mix(x10 - x00, x11 - x01, u.z);
        gradient.z = y1 - y0;
    }

    return Function3D(value, gradient);
}