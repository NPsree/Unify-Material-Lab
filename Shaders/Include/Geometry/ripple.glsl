struct RadialFunction {
    float value;
    float gradient;
};

RadialFunction drop(float r2, float factor) {
    float coefficient    = c_d;
    // JELLY
    // float coefficient = 0.1 * c_d;
    float value          = factor * exp(-coefficient * r2);
    float gradient       = -2.0 * coefficient * value;
    return RadialFunction(value, gradient);
}

RadialFunction wave(float r2, float radius, float factor) {
    if (factor    == 0.0) return RadialFunction(0.0, 0.0);
    float r        = sqrt(r2);
    float q        = r - radius;
    float value    = factor * exp(-c_w * q * q);
    float gradient = -2.0 * c_w * value * q / max(r, 0.0001);
    return RadialFunction(value, gradient);
}

Function rippleEvent(vec2 point, vec4 eventData, vec2 factors) {
    vec2 delta           = point - eventData.xy;
    float r2             = dot(delta, delta);
    RadialFunction D     = drop(r2, factors.x);
    RadialFunction W     = wave(r2, eventData.z, factors.y);
    float super          = W.value + D.value;
    float radialGradient = W.gradient + D.gradient;
    float factor         = eventData.w;
    if (n_r == 1.0) {
        return Function(factor * super, factor * radialGradient * delta);
    }
    float super_exp1     = powInt(super, uint(n_r - 1));
    float value          = factor * super_exp1 * super;
    vec2 gradient        = factor * n_r * super_exp1 * radialGradient * delta;
    return Function(value, gradient);
}

Function ripple(vec2 point) {
    float value        = 0.0;
    vec2 gradient      = vec2(0.0);
    uint offset        = fragRippleRange.x;
    uint count         = fragRippleRange.y;
    if (offset < 512u) {
        for (uint i = 0u; i < count; i++) {
            uint index = offset + i;
            Function R = rippleEvent(point, ripplePool.events[index].parameters, ripplePool.events[index].factors.xy);
            value     += R.value;
            gradient  += R.gradient;
        }
    }
    else {
        uint base = offset - 512u;
        for (uint i = 0u; i < count; i++) {
            uint index = base + i;
            Function R = rippleEvent(point, rippleOverflow.events[index].parameters, rippleOverflow.events[index].factors.xy);
            value += R.value;
            gradient += R.gradient;
        }
    }
    return Function(value, gradient);
}
