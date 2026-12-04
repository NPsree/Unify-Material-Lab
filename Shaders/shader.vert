#version 450

#extension GL_GOOGLE_include_directive : require

#include "Include/uniforms.glsl"
#include "Include/parameters.glsl"
#include "Include/Geometry/bounds.glsl"

struct ElementGPU {
    vec2 position;
    vec2 size;

    vec4 colour;

    vec2 scale;
    uint hovered;
    uint opened;
    vec4 ripples[10];
    vec4 geometryLens;
    vec4 geometryProfile;
};



const float timeScale = 1.5;
const float t_i = 0.0;
const float t_m = 0.2;
const float t_e = 6.0;

layout(std430, set = 0, binding = 1)
readonly buffer ElementBuffer {
    ElementGPU elements[];
};

layout(location = 0) flat out vec4 fragLens;
layout(location = 1) flat out vec4 fragProfile;
layout(location = 2) out vec2 uv;
layout(location = 3) flat out uint fragBackground;
layout(location = 4) flat out vec4 fragRect;
layout(location = 5) flat out vec4 fragRipples[10];
layout(location = 15) flat out int fragRippleCount;

void main() {
    vec2 corner = vec2(float(gl_VertexIndex & 1), float((gl_VertexIndex >> 1) & 1));
    uv = corner;
    if (gl_InstanceIndex == 0) {
        gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);

        fragLens = vec4(0.0);
        fragProfile = vec4(0.0);
        fragBackground = 1u;

        fragRect = vec4(0.0, 0.0, 1.0, 1.0);
        for (int i = 0; i < 10; i++)
            fragRipples[i] = vec4(0.0, 0.0, -1.0, -1.0);
        fragRippleCount = 0;
        return;
    }

    ElementGPU E = elements[gl_InstanceIndex - 1];

    vec2 size = E.opened != 0u ? E.size * E.scale : E.size;
    fragRect = vec4(E.position * 0.5 + 0.5, size * 0.5);

    panelSize = fragRect.zw * frame.resolution;
    lensScale = sqrt((panelSize.x * panelSize.y) / 150000.0);

    vec2 exponents = profileExponents(panelSize, E.geometryProfile);
    vec2 halfExtent = profileHalfExtent(panelSize, E.geometryLens.z);
    vec2 axes = halfExtent / pow(vec2(f), 1.0 / exponents);

    fragLens = vec4(axes, E.geometryLens.x * lensScale, E.geometryLens.y);
    fragProfile = vec4(exponents, E.geometryLens.w, lensScale);

    fragLens = vec4(0.0);
    fragProfile = vec4(0.0);
    fragBackground = 0u;
    int count = 0;
    float rippleBound = 0.0;

    for (int i = 0; i < 10; i++) {
        vec4 eventData = E.ripples[i];

        if (eventData.z < 0.0) continue;

        float age = max(frame.time - eventData.z, 0.0);
        float td = clamp(t_i + age * timeScale, t_i, t_m);

        float peakAt = eventData.z + (t_m - t_i) / timeScale;
        float waveStart = max(peakAt, eventData.w);

        float tw = eventData.w >= 0.0 ? max((frame.time - waveStart) * timeScale, 0.0) : 0.0;

        if (tw >= t_e) continue;
        rippleBound += rippleUpperBound(td, tw);

        vec2 origin = (eventData.xy - 0.5) * size * frame.resolution * 0.5;

        fragRipples[count++] = vec4(origin, td, tw);
    }

    fragRippleCount = count;

    for (int i = count; i < 10; i++)
        fragRipples[i] = vec4(0.0);


    float drawPadding = count > 0 ? requiredDrawPadding(panelSize, exponents, halfExtent, E.geometryLens.y, rippleBound) : 0.0;
    vec2 padding = vec2(drawPadding) * 2.0 / frame.resolution;

    vec2 drawPosition = E.position - padding;
    vec2 drawSize = size + 2.0 * padding;

    vec2 p = drawPosition + corner * drawSize;

    gl_Position = vec4(p, 0.0, 1.0);

    uv = (p - E.position) / size;

}
