void loadRippleProperties(vec4 spatial, vec4 derived) {
    c_w = spatial.x;
    c_d = spatial.y;

    c_wGradient = spatial.z;
    c_dGradient = spatial.w;

    n_r = derived.x;
    rippleExponent = uint(derived.y);

    c_o = derived.z;
    c_f = derived.w;
}

void loadElementRippleProperties(uint id) {
    if (id < ELEMENT_POOL_CAPACITY) {
        loadRippleProperties(elementPool.elements[id].rippleSpatial, elementPool.elements[id].rippleDerived);
    }
    else {
        uint index = id - ELEMENT_POOL_CAPACITY;

        loadRippleProperties(elementOverflow[index].rippleSpatial, elementOverflow[index].rippleDerived);
    }
}