#ifndef UNIFY_SURFACE_COORDINATES_GLSL
#define UNIFY_SURFACE_COORDINATES_GLSL

#include "coordinates.glsl"

const int SURFACE_COORDINATE_SAMPLES = 32;

Function baseSurfaceHeight(vec2 p) {
    Function Q = shape(p);

    if (Q.value <= 0.0) return Function(0.0, vec2(0.0));

    float height = b * pow(Q.value, geometryInverse.z);

    vec2 gradient = height * geometryInverse.z * Q.gradient / max(Q.value, 0.0000001);

    return Function(height, gradient);
}

Coordinates surfaceCoordinates(vec2 p) {
    float radius = length(p);

    if (radius < 0.0001) return identityCoordinates(p);

    Function previous = baseSurfaceHeight(vec2(0.0));

    float previousT = 0.0;

    float arcLength = 0.0;
    vec2 arcGradient = vec2(0.0);

    for (int i = 1; i <= SURFACE_COORDINATE_SAMPLES; ++i) {
        float s = float(i) / float(SURFACE_COORDINATE_SAMPLES);

        float q = 1.0 - s;
        float t = 1.0 - q * q * q;

        Function current = baseSurfaceHeight(p * t);

        float dt = t - previousT;
        float dz = current.value - previous.value;

        float ds = length(vec2(radius * dt, dz));

        vec2 dzGradient = t * current.gradient - previousT * previous.gradient;

        arcLength += ds;

        arcGradient += (dt * dt * p + dz * dzGradient) / max(ds, 0.000001);

        previous = current;
        previousT = t;
    }

    vec2 direction = p / radius;

    float scale = arcLength / radius;

    vec2 position = p * scale;

    mat2 J = mat2(scale) + outerProduct(direction, arcGradient - scale * direction);

    return Coordinates(position, J);
}

mat2 separableSurfaceJacobian(vec2 p) {
    Function X = baseSurfaceHeight(vec2(p.x, 0.0));
    Function Y = baseSurfaceHeight(vec2(0.0, p.y));

    float sx = sqrt(1.0 + X.gradient.x * X.gradient.x);
    float sy = sqrt(1.0 + Y.gradient.y * Y.gradient.y);

    return mat2(sx, 0.0, 0.0, sy);
}

vec2 surfaceStretchDirection(vec2 gradient, float strength) {
    float g2 = dot(gradient, gradient);

    if (g2 < 0.00000001) return vec2(0.0);

    vec2 direction = gradient * inversesqrt(g2);

    float x = direction.x;
    float y = direction.y;

    float xy = x * y;

    float correction = 4.0 * strength * xy * xy * xy * (x * x - y * y);

    vec2 tangent = vec2(-direction.y, direction.x);

    vec2 adjusted = direction + correction * tangent;

    adjusted *= inversesqrt(1.0 + correction * correction);

    float magnitude = sqrt(g2) / (1.0 + sqrt(1.0 + g2));

    return adjusted * magnitude;
}

vec2 metricSurfacePosition(vec2 p) {
    vec2 position = p;
    float strength = 0.0; // p.x < 0.0 ? 0.0 : 0.65;
    Function previous = baseSurfaceHeight(vec2(0.0));

    vec2 previousDirection = surfaceStretchDirection(previous.gradient, strength);

    for (int i = 1; i <= SURFACE_COORDINATE_SAMPLES; ++i) {
        float s = float(i) / float(SURFACE_COORDINATE_SAMPLES);

        float q = 1.0 - s;
        float t = 1.0 - q * q * q;

        Function current = baseSurfaceHeight(p * t);

        vec2 currentDirection = surfaceStretchDirection(current.gradient, strength);

        float dz = current.value - previous.value;

        position += 0.5 * (previousDirection + currentDirection) * dz;

        previous = current;
        previousDirection = currentDirection;
    }

    return position;
}

vec2 projectRestSurface(vec2 p) {
    for (int i = 0; i < 3; ++i) {
        Function Q = shape(p);
        if (Q.value >= 0.0) break;
        p -= Q.gradient * Q.value / max(dot(Q.gradient, Q.gradient), 1e-12);
    }
    return p;
}

vec2 generateSurfaceDisplacement(vec2 p) {
    return metricSurfacePosition(p) - p;
}

vec2 separableSurfacePosition(vec2 p) {
    Coordinates X = surfaceCoordinates(vec2(p.x, 0.0));
    Coordinates Y = surfaceCoordinates(vec2(0.0, p.y));

    return vec2(X.position.x, Y.position.y);
}

vec2 directionalStretch(Coordinates C, vec2 p) {
    Function H = baseSurfaceHeight(p);

    vec2 g = H.gradient;

    float slope = length(g);

    vec2 normal = slope > 0.000001 ? g / slope : vec2(1.0, 0.0);
    vec2 tangent = vec2(-normal.y, normal.x);

    float normalStretch = length(C.jacobian * normal) / sqrt(1.0 + slope * slope);

    float tangentStretch = length(C.jacobian * tangent);

    return vec2(normalStretch, tangentStretch);
}

vec2 surfaceStretch(Coordinates C, vec2 p) {
    Function H = baseSurfaceHeight(p);

    vec2 g = H.gradient;

    float slope = length(g);

    vec2 normal = slope > 0.000001 ? g / slope : vec2(1.0, 0.0);
    vec2 tangent = vec2(-normal.y, normal.x);

    // Physically unit-length surface directions
    vec2 A = C.jacobian * normal / sqrt(1.0 + slope * slope);
    vec2 B = C.jacobian * tangent;

    // Singular values of the relative transformation
    float u = length(vec2(A.x + B.y, A.y - B.x));
    float v = length(vec2(A.x - B.y, A.y + B.x));

    float maximum = 0.5 * (u + v);
    float minimum = 0.5 * abs(u - v);

    return vec2(maximum, minimum);
}

#endif