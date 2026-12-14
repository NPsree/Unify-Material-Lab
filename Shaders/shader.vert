#version 450

#extension GL_GOOGLE_include_directive : require

#include "Include/Disturbance/properties.glsl"
#include "Include/element.glsl"
#include "Include/types.glsl"
#include "Include/MatMap/matmaps.glsl"

layout(location = 0) flat out vec4 fragLens;
layout(location = 1) flat out vec4 fragProfile;
layout(location = 2) out vec2 uv;
layout(location = 3) flat out uint fragElementID;
layout(location = 4) flat out vec4 fragRect;
layout(location = 5) flat out uvec2 fragRippleRange;
layout(location = 6) flat out vec4 fragGeometryInverse;
layout(location = 7) out vec2 fragFieldUV;
layout(location = 8) flat out uvec3 fragSurfaceInfo;
layout(location = 9) flat out vec2 fragBoundary;
layout(location = 10) flat out vec4 fragEmboss;

void main() {
    vec2 corner = vec2(float(gl_VertexIndex & 1), float((gl_VertexIndex >> 1) & 1));
    fragFieldUV = corner;

    if (gl_InstanceIndex == 0) {
        gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);

        uv = corner;
        fragLens = vec4(0.0);
        fragProfile = vec4(0.0);
        fragElementID = 0xffffffffu;
        fragRect = vec4(0.0, 0.0, 1.0, 1.0);
        fragRippleRange = uvec2(0u);
        fragGeometryInverse = vec4(0.0);
        fragSurfaceInfo = uvec3(0u);
        fragBoundary = vec2(0.0);
        fragEmboss = vec4(0.0);

        return;
    }
    fragElementID = uint(gl_InstanceIndex - 1);
    ElementRenderGPU E = loadElement(fragElementID);
    if (E.surface.y == SURFACE_MATMAP) {
        MatMapGPU map = loadMatMap(E.surface.x);

        fragSurfaceInfo = uvec3(map.info.yz, SURFACE_MATMAP);
        fragBoundary = map.boundary.xy;
        fragEmboss = map.emboss;
    } else {
        fragSurfaceInfo = uvec3(E.surface.x, E.surface.x, SURFACE_MATERIAL);
        fragBoundary = vec2(0.0);
        fragEmboss = vec4(0.0);
    }
    fragLens = E.geometryLens;
    fragProfile = E.geometryProfile;
    fragRippleRange = E.rippleRange;
    fragGeometryInverse = E.geometryInverse;
    fragRect = vec4(E.rect.xy * 0.5 + 0.5, E.rect.zw * 0.5);
    vec2 p = E.drawRect.xy + corner * E.drawRect.zw;
    gl_Position = vec4(p, 0.0, 1.0);
    uv = (p - E.rect.xy) / E.rect.zw;
}