#ifndef UNIFY_MATERIAL_COORDINATES_GLSL
#define UNIFY_MATERIAL_COORDINATES_GLSL

#include "deformation.glsl"

vec2 materialRestPosition(vec2 p, Function R, vec2 power, float fieldFactor, float dropDecay) {
    Coordinates boundary = restCoordinates(p, R, power, fieldFactor);

    const float lateralStrength = 0.75;

    float coefficient = lateralStrength * fieldFactor / max(2.0 * dropDecay, 0.000001);

    vec2 localPosition = p + coefficient * R.gradient;

    Function Q = shape(boundary.position);

    float interior = smoothstep(0.0, 0.85, Q.value / f);

    if (interior >= 1.0) return localPosition;

    vec2 normal = Q.gradient / max(length(Q.gradient), 0.000001);

    vec2 difference = localPosition - boundary.position;
    vec2 tangent = difference - normal * dot(difference, normal);

    vec2 correctedPosition = boundary.position + tangent;

    for (int i = 0; i < 2; ++i) {
        Function T = shape(correctedPosition);

        float error = T.value - Q.value;

        correctedPosition -= T.gradient * error / max(dot(T.gradient, T.gradient), 1e-12);
    }

    return mix(correctedPosition, localPosition, interior);
}

#endif