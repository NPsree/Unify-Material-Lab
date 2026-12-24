#ifndef UNIFY_SURFACE_COORDINATES_GLSL
#define UNIFY_SURFACE_COORDINATES_GLSL

const int SURFACE_COORDINATE_SAMPLES = 32;

float baseSurfaceHeight(vec2 p) {
    Function Q = shape(p);

    return b * pow(max(Q.value, 0.0), geometryInverse.z);
}

vec2 radialSurfacePosition(vec2 p) {
    float radius = length(p);

    if (radius < 0.0001) return p;

    float previousHeight = baseSurfaceHeight(vec2(0.0));
    float previousT = 0.0;
    float arcLength = 0.0;

    for (int i = 1; i <= SURFACE_COORDINATE_SAMPLES; ++i) {
        float s = float(i) / float(SURFACE_COORDINATE_SAMPLES);

        float q = 1.0 - s;
        float t = 1.0 - q * q * q;

        float currentHeight = baseSurfaceHeight(p * t);

        float dr = radius * (t - previousT);
        float dz = currentHeight - previousHeight;

        arcLength += length(vec2(dr, dz));

        previousHeight = currentHeight;
        previousT = t;
    }

    return p * (arcLength / radius);
}

#endif