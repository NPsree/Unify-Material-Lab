Function shape(vec2 point) {
    float u = point.x * geometryInverse.x;
    float v = point.y * geometryInverse.y;
    float ct    = cos(t);
    float st    = sin(t);
    float u_nx1 = powInt(u, uint(n_x - 1));
    float v_ny1 = powInt(v, uint(n_y - 1));
    float u2    = u * u;
    float v2    = v * v;
    float value = (d * ((u_nx1 * u) + (v_ny1 * v))) + (l * ((ct * u2 * u) + (st * v2 * v))) + (c * ((ct * u) + (st * v))) + f;
    float delx  = ((n_x * d * u_nx1) + (3 * l * ct * u2) + (c * ct)) * geometryInverse.x;
    float dely  = ((n_y * d * v_ny1) + (3 * l * st * v2) + (c * st)) * geometryInverse.y;
    return Function(value, vec2(delx, dely));
}

Function field(vec2 point, Function R, Function E, float e_f) {
    Function Q    = shape(point);
    float value   = Q.value + c_f * n_z * R.value + e_f * E.value;
    vec2 gradient = Q.gradient + c_f * n_z * R.gradient + e_f * E.gradient;
    return Function(value, gradient);
}

Function height(Function F, Function R, Function E, float e_o) {
    float F_value = max(F.value, 0.000001);
    float F_root  = pow(F_value, geometryInverse.z);
    float value   = b * (F_root + c_o * R.value + e_o * E.value);
    vec2 gradient = b * ((F_root * geometryInverse.z / F_value) * F.gradient + c_o * R.gradient + e_o * E.gradient);
    return Function(value, gradient);
}

Function field(vec2 point, Function R) {
    return field(point, R, Function(0.0, vec2(0.0)), 0.0);
}

Function height(Function F, Function R) {
    return height(F, R, Function(0.0, vec2(0.0)), 0.0);
}