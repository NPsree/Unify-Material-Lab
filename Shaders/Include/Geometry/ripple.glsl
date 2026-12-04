Function drop(vec2 point, vec2 origin, float tw) {
    vec2 delta  = point - origin;
    // JELLY
    // float value = 1.0 * amp_d * sin(6 * t_t * t_t) * exp(-(c_d * 0.1 * ((dx * dx) + (dy * dy)) + 0.1 * d_d * t_t * t_t));
    float value = 1.0 * amp_d * exp(-(c_d * dot(delta, delta) + d_d * tw * tw));
    vec2 gradient = -2.0 * c_d * value * delta;
    return Function(value, gradient);
}

Function wave(vec2 point, vec2 origin, float tw) {
    if (tw <= 0.0)
        return Function(0.0, vec2(0.0));
    vec2 delta     = point - origin;
    float dl       = length(delta);
    float exp_part = dl - v_wave * pow(tw, rate_exp);
    float onset    = 1.0 - exp(-onsetRate * tw);
    float value    = amp_w * onset * exp(-(c_w * (exp_part * exp_part) + d_w * tw));
    vec2 gradient  = -2.0 * c_w * value * exp_part * delta / max(dl, 0.0001);
    return Function(value, gradient);
}

Function rippleEvent(vec2 point, vec4 eventData) {
    float td          = eventData.z;
    float tw          = eventData.w;
    vec2 origin       = eventData.xy;
    Function W        = wave(point, origin, tw);
    Function D        = drop(point, origin, tw);
    float super       = W.value + D.value;
    float super_exp1  = powInt(super, uint(n_r - 1));
    float super_exp   = super_exp1 * super;
    float time_factor = 1 - exp(-chargeRate * td);
    float value       = amplitude * time_factor * super_exp;
    vec2 gradient     = amplitude * time_factor * n_r * super_exp1 * (W.gradient + D.gradient);
    return Function(value, gradient);
}

Function ripple(vec2 point) {
    float value    = 0.0;
    vec2 gradient  = vec2(0.0);
    for (int i = 0; i < fragRippleCount; i++) {
        Function R = rippleEvent(point, fragRipples[i]);
        value     += R.value;
        gradient  += R.gradient;
    }
    return Function(value, gradient);
}
