#ifndef UNIFY_SHAPE_PROFILE_GLSL
#define UNIFY_SHAPE_PROFILE_GLSL

Function evaluateShapeProfile(float u, float v, float u_nx1, float v_ny1, uint elementID) {
    float ct = cos(t);
    float st = sin(t);
    
    float u2 = u * u;
    float v2 = v * v;

    vec2 shapeGradientScale = -(shapeExponent + 1.0) * geometryInverse.xy;

    float k = shapeCurvature;

    float radial = u_nx1 * u + v_ny1 * v;
    float Q = radial / f;

    if (k != 1.0) {
        float factor = Q > 0.0 ? pow(Q, k - 1.0) : 0.0;
        radial *= factor;
        u_nx1 *= k * factor;
        v_ny1 *= k * factor;
    }

    const bool enableBezier = false;

    if (enableBezier && elementID == 3u && radial < f) {
        const float p1 = 1.5/3.0;
        const float a = 3.0 * p1 - 1.0;

        float q = radial / f;
        float r = 1.0 - q;

        float slope = 1.0 + a * r * (1.0 - 3.0 * q);

        radial *= 1.0 + a * r * r;

        u_nx1 *= slope;
        v_ny1 *= slope;
    }

    float value = d * radial + l * (ct * u2 * u + st * v2 * v) + c * (ct * u + st * v) + f;

    // float value = d * (u_nx1 * u + v_ny1 * v) + l * (ct * u2 * u + st * v2 * v) + c * (ct * u + st * v) + f;

    float delx = shapeGradientScale.x * u_nx1 + (3.0 * l * ct * u2 + c * ct) * geometryInverse.x;
    float dely = shapeGradientScale.y * v_ny1 + (3.0 * l * st * v2 + c * st) * geometryInverse.y;

    return Function(value, vec2(delx, dely));
}

#endif