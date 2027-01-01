#include "../sceneSampling.glsl"
float cubicSmooth(float u) {
    return u * u * (3.0 - 2.0 * u);
}

vec3 cubicSmooth(vec3 u) {
    return u * u * (3.0 - 2.0 * u);
}

float cubicDerivative(float u) {
    return 6.0 * u * (1.0 - u);
}

float cubicIntegral(float u) {
    if (u <= 0.0) return 0.0;
    if (u >= 1.0) return u - 0.5;

    return u * u * u * (1.0 - 0.5 * u);
}

vec3 cubicDerivative(vec3 u) {
    return 6.0 * u * (1.0 - u);
}

float quinticSmooth(float u) {
    return u * u * u * (u * (6.0 * u - 15.0) + 10.0);
}

float quinticIntegral(float u) {
    if (u <= 0.0) return 0.0;
    if (u >= 1.0) return u - 0.5;

    return powInt(u, 4) * (u * u - 3 * u + 2.5);
}

float quinticDerivative(float u) {
    return 30.0 * u * u * (1.0 - u) * (1.0 - u);
}

vec3 quinticSmooth(vec3 u) {
    return u * u * u * (u * (6.0 * u - 15.0) + 10.0);
}

vec3 quinticDerivative(vec3 u) {
    return 30.0 * u * u * (1.0 - u) * (1.0 - u);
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

Function filteredCubicTransition(Function P, float width, float filterWidth) {
    if (filterWidth <= width * 0.001) return cubicTransition(P, width);

    float u = 0.5 + P.value / width;
    float r = 0.5 * filterWidth / width;

    float lower = u - r;
    float upper = u + r;

    if (upper <= 0.0) return Function(0.0, vec2(0.0));
    if (lower >= 1.0) return Function(1.0, vec2(0.0));

    float value = (cubicIntegral(upper) - cubicIntegral(lower)) / (2.0 * r);

    float slope = (cubicSmooth(clamp(upper, 0.0, 1.0)) - cubicSmooth(clamp(lower, 0.0, 1.0))) / filterWidth;

    return Function(value, slope * P.gradient);
}

Function quinticTransition(Function P, float width) {
    float u = clamp(0.5 + P.value / width, 0.0, 1.0);

    float value = quinticSmooth(u);
    vec2 gradient = vec2(0.0);

    if (u > 0.0 && u < 1.0) gradient = quinticDerivative(u) * P.gradient / width;

    return Function(value, gradient);
}

Function filteredQuinticTransition(Function P, float width, float filterWidth) {
    float u = 0.5 + P.value / width;
    float r = 0.5 * filterWidth / width;

    float lower = u - r;
    float upper = u + r;

    if (upper <= 0.0) return Function(0.0, vec2(0.0));
    if (lower >= 1.0) return Function(1.0, vec2(0.0));

    float value = (quinticIntegral(upper) - quinticIntegral(lower)) / (2.0 * r);

    float slope = (quinticSmooth(clamp(upper, 0.0, 1.0)) - quinticSmooth(clamp(lower, 0.0, 1.0))) / filterWidth;

    return Function(value, slope * P.gradient);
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

Function blendFunctions(Function A, Function B, Function W) {
    float value = mix(A.value, B.value, W.value);

    vec2 gradient = mix(A.gradient, B.gradient, W.value) + (B.value - A.value) * W.gradient;

    return Function(value, gradient);
}

Function filteredEmbossTransition(Function P, float width) {
    if (width <= 0.0) return cubicTransition(P, width);

    float invWidth = 1.0 / width;
    float u = 0.5 + P.value * invWidth;

    if (u <= -0.1) return Function(0.0, vec2(0.0));
    if (u >= 1.1) return Function(1.0, vec2(0.0));

    float value;
    float slope;

    if (u >= 0.1 && u <= 0.9) {
        value = cubicSmooth(u) + 0.01 * (1.0 - 2.0 * u);
        slope = cubicDerivative(u) - 0.02;
    }
    else {
        float v = min(u, 1.0 - u) + 0.1;
        float v2 = v * v;

        value = 5.0 * v2 * v * (1.0 - 0.5 * v);
        slope = 5.0 * v2 * (3.0 - 2.0 * v);

        if (u > 0.5) value = 1.0 - value;
    }

    return Function(value, slope * invWidth * P.gradient);
}

vec4 sampleBicubic(U_ARRAY src, vec2 uv, uint layer) {
    vec2 size = vec2(textureSize(U_CACHE(src), 0).xy);
    vec2 p = uv * size - 0.5;

    vec2 cell = floor(p);
    vec2 u = fract(p);
    vec2 v = 1.0 - u;

    // Cubic B-spline weights
    vec2 w0 = v * v * v / 6.0;
    vec2 w1 = (4.0 - 6.0 * u * u + 3.0 * u * u * u) / 6.0;
    vec2 w2 = (4.0 - 6.0 * v * v + 3.0 * v * v * v) / 6.0;
    vec2 w3 = u * u * u / 6.0;

    // Combined bilinear weights
    vec2 g0 = w0 + w1;
    vec2 g1 = w2 + w3;

    // Hardware interpolation coordinates
    vec2 lo = (cell + 0.5 - w0 / g0) / size;
    vec2 hi = (cell + 1.5 + w3 / g1) / size;

    float z = float(layer);

    vec4 A = textureLod(U_CACHE(src), vec3(lo.x, lo.y, z), 0.0);
    vec4 B = textureLod(U_CACHE(src), vec3(hi.x, lo.y, z), 0.0);
    vec4 C = textureLod(U_CACHE(src), vec3(lo.x, hi.y, z), 0.0);
    vec4 D = textureLod(U_CACHE(src), vec3(hi.x, hi.y, z), 0.0);

    return mix(mix(A, B, g1.x), mix(C, D, g1.x), g1.y);
}

vec3 sampleBiquadratic(U_ARRAY tex, vec2 uv, uint layer) {
    vec2 size = vec2(textureSize(U_CACHE(tex), 0).xy);
    vec2 f = fract(uv * size) - 0.5;
    vec2 offset = (f * f + 0.25) / size;

    vec3 p = vec3(uv, float(layer));

    vec3 a = textureLod(U_CACHE(tex), p + vec3(-offset.x, -offset.y, 0.0), 0.0).rgb;
    vec3 b = textureLod(U_CACHE(tex), p + vec3( offset.x, -offset.y, 0.0), 0.0).rgb;
    vec3 c = textureLod(U_CACHE(tex), p + vec3(-offset.x,  offset.y, 0.0), 0.0).rgb;
    vec3 d = textureLod(U_CACHE(tex), p + vec3( offset.x,  offset.y, 0.0), 0.0).rgb;

    return (a + b + c + d) * 0.25;
}
