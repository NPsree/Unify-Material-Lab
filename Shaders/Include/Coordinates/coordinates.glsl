#ifndef UNIFY_COORDINATES_GLSL
#define UNIFY_COORDINATES_GLSL

struct Coordinates {
    vec2 position;
    mat2 jacobian;
};

Coordinates identityCoordinates(vec2 p) {
    return Coordinates(p, mat2(1.0));
}

Coordinates composeCoordinates(Coordinates outer, Coordinates inner) {
    return Coordinates(outer.position, outer.jacobian * inner.jacobian);
}

Function transformFunction(Function F, Coordinates C) {
    return Function(F.value, transpose(C.jacobian) * F.gradient);
}

#endif