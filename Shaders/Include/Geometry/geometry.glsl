#include "shapeSampling.glsl"

Function shape(vec2 point) {
    float u = point.x * geometryInverse.x;
    float v = point.y * geometryInverse.y;

    if (shapeCurvature == 1.0 && SPATIAL_SHAPE_CACHE_ENABLED != 0u && fragSpatialShape.z >= 0.0 && c == 0.0 && l == 0.0) {
        vec2 p = abs(vec2(u, v)) * fragSpatialShape.xy;

        if (all(lessThanEqual(p, vec2(1.0)))) {
            float invResolution = fragSpatialShape.w;
            vec2 uv = p * (1.0 - invResolution) + 0.5 * invResolution;

            // vec3 Q = textureLod(spatialShapeTexture, vec3(uv, fragSpatialShape.z), 0.0).rgb;
            int resolution = int(round(1.0 / invResolution));
            ivec2 pixel = ivec2(round(p * float(resolution - 1)));
            vec3 Q = texelFetch(spatialShapeTexture, ivec3(pixel, int(fragSpatialShape.z)), 0).rgb;

            vec2 gradient = Q.yz * sign(vec2(u, v)) * geometryInverse.xy;

            return Function(Q.x, gradient);
        }
    }

    float ct = cos(t);
    float st = sin(t);

    vec2 extent = vec2(textureSize(shapeTexture, 0).xy);

    float u_nx1 = resolveShapePower(u, shapeExponent.x, extent);
    float v_ny1 = resolveShapePower(v, shapeExponent.y, extent);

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

    if (enableBezier && fragElementID == 3u && radial < f) {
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

// Function shape(vec2 point) {
//     float u     = point.x * geometryInverse.x;
//     float v     = point.y * geometryInverse.y;
//     float u_nx1 = sign(u) * pow(abs(u), float(shapeExponent.x));
//     float v_ny1 = sign(v) * pow(abs(v), float(shapeExponent.y));    float value = d * (u_nx1 * u + v_ny1 * v) + f;
//     float delx  = shapeGradientScale.x * u_nx1;
//     float dely  = shapeGradientScale.y * v_ny1;
//     return Function(value, vec2(delx, dely));
// }

// Function shape(vec2 point) {
//     float u = point.x * geometryInverse.x;
//     float v = point.y * geometryInverse.y;

//     float u2 = u * u;
//     float v2 = v * v;

//     float u4 = u2 * u2;
//     float v4 = v2 * v2;

//     float u8 = u4 * u4;
//     float v8 = v4 * v4;

//     float value = f - u8 - v8;

//     float delx = -8.0 * u4 * u2 * u * geometryInverse.x;
//     float dely = -8.0 * v4 * v2 * v * geometryInverse.y;

//     return Function(value, vec2(delx, dely));
// }

Function field(vec2 point, Function R, Function E, float e_f) {
    Function Q    = shape(point);
    float value   = Q.value + c_f * R.value + e_f * E.value;
    vec2 gradient = Q.gradient + c_f * R.gradient + e_f * E.gradient;
    return Function(value, gradient);
}

Function height(Function F, Function R, Function E, float e_o) {
    float F_value = max(F.value, 0.000001);
    float F_root  = pow(F_value, geometryInverse.z);
    float value   = b * (F_root + e_o * E.value) + c_o * R.value;
    vec2 gradient = b * ((F_root * geometryInverse.z / F_value) * F.gradient + e_o * E.gradient) + c_o * R.gradient;
    return Function(value, gradient);
}

Function field(vec2 point, Function R) {
    return field(point, R, Function(0.0, vec2(0.0)), 0.0);
}

Function height(Function F, Function R) {
    return height(F, R, Function(0.0, vec2(0.0)), 0.0);
}

void cumulativeGeometry(vec2 p, Function R, Function E, float e_f, float e_o, DisturbanceContribution D, out Function F, out Function H) {
    F = field(p, R, E, e_f);

    F.value += D.field.value;
    F.gradient += D.field.gradient;

    H = height(F, R, E, e_o);

    H.value += b * D.offset.value;
    H.gradient += b * D.offset.gradient;
}

float signedEdgeDistance(Function F) {
    return F.value / max(length(F.gradient), 0.00001);
}
