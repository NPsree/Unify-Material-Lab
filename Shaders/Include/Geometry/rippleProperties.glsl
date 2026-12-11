void loadRippleProperties(vec4 strength, vec4 spatial, vec4 damping) {
    amplitude = strength.x;
    amp_w = strength.y;
    amp_d = strength.z;
    n_r = strength.w;

    v_wave = spatial.x * lensScale;
    rate_exp = spatial.y;

    c_w = spatial.z / (lensScale * lensScale);
    c_d = spatial.w / (lensScale * lensScale);

    d_w = damping.x;
    d_d = damping.y;

    c_o = damping.z;
    c_f = damping.w;
}

void loadElementRippleProperties(uint id) {
    if (id < ELEMENT_POOL_CAPACITY) {
        loadRippleProperties(elementPool.elements[id].rippleStrength, elementPool.elements[id].rippleSpatial, elementPool.elements[id].rippleDamping);
    }
    else {
        uint index = id - ELEMENT_POOL_CAPACITY;
        loadRippleProperties(elementOverflow[index].rippleStrength, elementOverflow[index].rippleSpatial, elementOverflow[index].rippleDamping);
    }
}