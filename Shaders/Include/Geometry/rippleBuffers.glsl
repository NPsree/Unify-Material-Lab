struct PreparedRippleEvent {
    vec4 parameters;
    vec4 factors;
};

layout(std140, set = 0, binding = 15) uniform RipplePool {
    PreparedRippleEvent events[512];
} ripplePool;

layout(std430, set = 0, binding = 20) readonly buffer RippleOverflowBuffer {
    PreparedRippleEvent events[];
} rippleOverflow;