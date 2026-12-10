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

#ifdef UNIFY_FAST_RIPPLES
Function rippleEventFast(vec2 point, vec4 eventData, vec2 factors) {
    vec2 delta           = point - eventData.xy;
    float r2             = dot(delta, delta);
    float D              = factors.x * exp(-c_d * r2);
    float W              = 0.0;
    float radialGradient = -2.0 * c_d * D;
    if (factors.y       != 0.0) {
        float r          = sqrt(r2);
        float q          = r - eventData.z;
        W                = factors.y * exp(-c_w * q * q);
        radialGradient  += -2.0 * c_w * W * q / max(r, 0.0001);
    }
    float super          = W + D;
    float factor         = eventData.w;
    if (n_r == 1.0) {
        return Function(factor * super, factor * radialGradient * delta);
    }
    float super_exp1     = powInt(super, uint(n_r - 1));
    float value          = factor * super_exp1 * super;
    vec2 gradient        = factor * n_r * super_exp1 * radialGradient * delta;
    return Function(value, gradient);
}
#endif

Function ripple(vec2 point) {
    float value = 0.0;
    vec2 gradient = vec2(0.0);

#ifdef UNIFY_COMPACT_RIPPLES
    uint offset = fragRippleRange.x;
    uint count = fragRippleRange.y;

    if (offset < 512u) {
        for (uint i = 0u; i < count; i++) {
            uint index = offset + i;

            Function R = rippleEventFast(point, ripplePool.events[index].parameters, ripplePool.events[index].factors.xy);

            value += R.value;
            gradient += R.gradient;
        }
    }
    else {
        for (uint i = 0u; i < count; i++) {
            Function R = rippleEventFast(point, elements[fragElementID].preparedRipples[i], elements[fragElementID].preparedRippleFactors[i]);

            value += R.value;
            gradient += R.gradient;
        }
    }
#else

#if defined(UNIFY_RIPPLE_UBO)
    int count = int(frame.preparedRipples[fragElementID].info.x);
#elif defined(UNIFY_CPU_RIPPLES)
    int count = int(elements[fragElementID].preparedRippleInfo.x);
#else
    int count = fragRippleCount;
#endif

    for (int i = 0; i < count; i++) {
#if defined(UNIFY_RIPPLE_UBO)
        Function R = rippleEventFast(point, frame.preparedRipples[fragElementID].parameters[i], frame.preparedRipples[fragElementID].factors[i].xy);
#elif defined(UNIFY_CPU_RIPPLES)
        Function R = rippleEventFast(point, elements[fragElementID].preparedRipples[i], elements[fragElementID].preparedRippleFactors[i]);
#elif defined(UNIFY_FAST_RIPPLES)
        Function R = rippleEventFast(point, fragRipples[i], fragRippleFactors[i]);
#else
        Function R = rippleEvent(point, fragRipples[i]);
#endif

        value += R.value;
        gradient += R.gradient;
    }
#endif

    return Function(value, gradient);
}