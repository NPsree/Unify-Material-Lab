#version 450

#if defined(UNIFY_FAST_RIPPLES) && !defined(UNIFY_CPU_RIPPLES)
layout(location = 16) flat out vec2 fragRippleFactors[10];
#endif

#extension GL_GOOGLE_include_directive : require

#include "Include/uniforms.glsl"
#include "Include/Disturbance/properties.glsl"
#include "Include/Material/materials.glsl"
#include "Include/Disturbance/bounds.glsl"
#include "Include/element.glsl"
#include "Include/parameters.glsl"
#include "Include/types.glsl"
#include "Include/MatMap/matmaps.glsl"
#include "Include/Geometry/rippleProperties.glsl"
#include "Include/Geometry/bounds.glsl"

layout(location = 0) flat out vec4 fragLens;
layout(location = 1) flat out vec4 fragProfile;
layout(location = 2) out vec2 uv;
layout(location = 3) flat out uint fragElementID;
layout(location = 4) flat out vec4 fragRect;
#ifndef UNIFY_CPU_RIPPLES
layout(location = 5) flat out vec4 fragRipples[10];
layout(location = 15) flat out int fragRippleCount;
#endif
#ifdef UNIFY_COMPACT_RIPPLES
layout(location = 5) flat out uvec2 fragRippleRange;
#endif

void main() {
    vec2 corner = vec2(float(gl_VertexIndex & 1), float((gl_VertexIndex >> 1) & 1));
    uv = corner;
    if (gl_InstanceIndex == 0) {
        gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);

        fragLens = vec4(0.0);
        fragProfile = vec4(0.0);
        fragElementID = 0xffffffffu;

        fragRect = vec4(0.0, 0.0, 1.0, 1.0);
        #ifndef UNIFY_CPU_RIPPLES
            for (int i = 0; i < 10; i++) {
                fragRipples[i] = vec4(0.0, 0.0, -1.0, -1.0);
        #ifdef UNIFY_FAST_RIPPLES
                fragRippleFactors[i] = vec2(0.0);
        #endif
            }
            fragRippleCount = 0;
        #endif
        #ifdef UNIFY_COMPACT_RIPPLES
            fragRippleRange = uvec2(0u);
        #endif
        return;
    }

    ElementGPU E = elements[gl_InstanceIndex - 1];

    #ifdef UNIFY_COMPACT_RIPPLES
        fragRippleRange = uvec2(E.preparedRippleInfo.z, E.preparedRippleInfo.x);
    #endif

    vec2 size = E.opened != 0u ? E.size * E.scale : E.size;
    fragRect = vec4(E.position * 0.5 + 0.5, size * 0.5);

    panelSize = fragRect.zw * frame.resolution;
    lensScale = sqrt((panelSize.x * panelSize.y) / 150000.0);

    loadRippleProperties(E.rippleStrength, E.rippleSpatial, E.rippleDamping, E.rippleEnvelope);
    float timeScale = E.rippleTiming.x;
    float t_m = E.rippleTiming.y;
    float t_e = E.rippleTiming.z;
    bool rippleEnabled = E.rippleTiming.w > 0.0;

    vec2 exponents = profileExponents(panelSize, E.geometryProfile);
    vec2 halfExtent = profileHalfExtent(panelSize, E.geometryLens.z);
    vec2 axes = halfExtent / pow(vec2(f), 1.0 / exponents);

    fragLens = vec4(axes, E.geometryLens.x * lensScale, E.geometryLens.y);
    fragProfile = vec4(exponents, E.geometryLens.w, lensScale);

    fragElementID = uint(gl_InstanceIndex - 1);
    #ifdef UNIFY_CPU_RIPPLES
        int count = int(E.preparedRippleInfo.x);
        float rippleBound = E.preparedRippleInfo.y;
    #else
        int count = 0;
        float rippleBound = 0.0;

    for (int i = 0; i < 10 && rippleEnabled; i++) {
        vec4 eventData = E.ripples[i];
        if (eventData.z < 0.0) continue;
        float age = max(frame.time - eventData.z, 0.0);
        float td = clamp(age * timeScale, 0.0, t_m);
        float peakAt = eventData.z + t_m / timeScale;        float waveStart = max(peakAt, eventData.w);
        float tw = eventData.w >= 0.0 ? max((frame.time - waveStart) * timeScale, 0.0) : 0.0;
        if (tw >= t_e) continue;
        rippleBound += rippleUpperBound(td, tw);
        vec2 origin = (eventData.xy - 0.5) * size * frame.resolution * 0.5;

        #ifdef UNIFY_FAST_RIPPLES
            float radius = tw > 0.0 ? v_wave * pow(tw, rate_exp) : 0.0;
            float dropFactor = amp_d * exp(-d_d * tw * tw);
            float waveFactor = tw > 0.0 ? amp_w * (1.0 - exp(-onsetRate * tw)) * exp(-d_w * tw) : 0.0;
            float chargeFactor = amplitude * (1.0 - exp(-chargeRate * td));

            fragRipples[count] = vec4(origin, radius, chargeFactor);
            fragRippleFactors[count] = vec2(dropFactor, waveFactor);
        #else
            fragRipples[count] = vec4(origin, td, tw);
        #endif

        count++;
    }

    fragRippleCount = count;

    for (int i = count; i < 10; i++) {
        fragRipples[i] = vec4(0.0);
    #ifdef UNIFY_FAST_RIPPLES
        fragRippleFactors[i] = vec2(0.0);
    #endif
    }
    #endif


    float embossBound = 0.0;
    if (E.surfaceType == SURFACE_MATMAP) {
        vec4 emboss = matMaps[E.surfaceID].emboss;
        if (embossActive(emboss)) embossBound = max(emboss.y, 0.0);
    }

    float disturbanceBound = disturbanceUpperBound(E.disturbance);
    if (E.surfaceType == SURFACE_MATERIAL) {
        disturbanceBound += disturbanceUpperBound(materials[E.surfaceID].disturbance);
    }
    else if (E.surfaceType == SURFACE_MATMAP) {
        MatMapGPU map = matMaps[E.surfaceID];
        float baseBound = disturbanceUpperBound(materials[map.info.y].disturbance);
        float patchBound = disturbanceUpperBound(materials[map.info.z].disturbance);
        disturbanceBound += max(baseBound, patchBound);
    }
    float deformationBound = embossBound + disturbanceBound;

    float drawPadding = count > 0 || deformationBound > 0.0 ? requiredDrawPadding(panelSize, exponents, halfExtent, E.geometryLens.y, rippleBound, deformationBound) : 0.0;
    vec2 padding = vec2(drawPadding) * 2.0 / frame.resolution;
    vec2 drawPosition = E.position - padding;
    vec2 drawSize = size + 2.0 * padding;
    vec2 p = drawPosition + corner * drawSize;

    gl_Position = vec4(p, 0.0, 1.0);

    uv = (p - E.position) / size;

}
