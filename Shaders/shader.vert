#version 450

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
layout(location = 5) flat out uvec2 fragRippleRange;

void main() {
    vec2 corner = vec2(float(gl_VertexIndex & 1), float((gl_VertexIndex >> 1) & 1));
    uv = corner;
    if (gl_InstanceIndex == 0) {
        gl_Position     = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
        fragLens        = vec4(0.0);
        fragProfile     = vec4(0.0);
        fragElementID   = 0xffffffffu;
        fragRect        = vec4(0.0, 0.0, 1.0, 1.0);
        fragRippleRange = uvec2(0u);
        return;
    }

    ElementGPU E = elements[gl_InstanceIndex - 1];
    fragRippleRange = uvec2(E.preparedRippleInfo.z, E.preparedRippleInfo.x);
    vec2 size = E.opened != 0u ? E.size * E.scale : E.size;
    fragRect = vec4(E.position * 0.5 + 0.5, size * 0.5);

    panelSize = fragRect.zw * frame.resolution;
    lensScale = sqrt((panelSize.x * panelSize.y) / 150000.0);

    loadRippleProperties(E.rippleStrength, E.rippleSpatial, E.rippleDamping, E.rippleEnvelope);

    vec2 exponents = profileExponents(panelSize, E.geometryProfile);
    vec2 halfExtent = profileHalfExtent(panelSize, E.geometryLens.z);
    vec2 axes = halfExtent / pow(vec2(f), 1.0 / exponents);

    fragLens = vec4(axes, E.geometryLens.x * lensScale, E.geometryLens.y);
    fragProfile = vec4(exponents, E.geometryLens.w, lensScale);

    fragElementID = uint(gl_InstanceIndex - 1);
    int count = int(E.preparedRippleInfo.x);
    float rippleBound = E.preparedRippleInfo.y;
    float embossBound = 0.0;
    if (E.surfaceType == SURFACE_MATMAP) {
        vec4 emboss = loadMatMapEmboss(E.surfaceID);
        if (embossActive(emboss)) embossBound = max(emboss.y, 0.0);
    }

    float disturbanceBound = disturbanceUpperBound(E.disturbance);
    if (E.surfaceType == SURFACE_MATERIAL) {
        disturbanceBound += disturbanceUpperBound(loadMaterialDisturbance(E.surfaceID));
    }
    else if (E.surfaceType == SURFACE_MATMAP) {
        MatMapGPU map = loadMatMap(E.surfaceID);
        float baseBound = disturbanceUpperBound(loadMaterialDisturbance(map.info.y));
        float patchBound = disturbanceUpperBound(loadMaterialDisturbance(map.info.z));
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
