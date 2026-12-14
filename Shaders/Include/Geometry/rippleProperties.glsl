#include "rippleCoefficients.glsl"

void loadElementRippleProperties(uint id) {
    if (id < ELEMENT_POOL_CAPACITY) {
        loadRippleProperties(elementPool.elements[id].rippleSpatial, elementPool.elements[id].rippleDerived);
    }
    else {
        uint index = id - ELEMENT_POOL_CAPACITY;

        loadRippleProperties(elementOverflow[index].rippleSpatial, elementOverflow[index].rippleDerived);
    }
}