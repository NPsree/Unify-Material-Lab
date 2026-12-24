#ifndef UNIFY_COORDINATE_DEFORMATION_GLSL
#define UNIFY_COORDINATE_DEFORMATION_GLSL

#include "coordinates.glsl"

Coordinates restCoordinates(vec2 p, Function R, vec2 power, float fieldFactor) {
    const float minLevel = 0.05;

    float level = 1.0 + fieldFactor * R.value;

    vec2 scale = pow(vec2(max(level, minLevel)), -power);
    vec2 position = p * scale;

    mat2 J = mat2(scale.x, 0.0, 0.0, scale.y);

    if (level > minLevel) {
        vec2 logGradient = fieldFactor * R.gradient / level;

        J -= outerProduct(power * position, logGradient);
    }

    return Coordinates(position, J);
}

#endif