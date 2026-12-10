#version 450
#extension GL_GOOGLE_include_directive : require

#ifdef UNIFY_SHADER_PROFILE
#extension GL_ARB_shader_clock : require
#endif

#if defined(UNIFY_FAST_RIPPLES) && !defined(UNIFY_CPU_RIPPLES)
layout(location = 16) flat in vec2 fragRippleFactors[10];
#endif

layout(location = 0) out vec4 fragColor;

layout(location = 0) flat in vec4 fragLens;
layout(location = 1) flat in vec4 fragProfile;
layout(location = 2) in vec2 qt_TexCoord0;
layout(location = 3) flat in uint fragElementID;
layout(location = 4) flat in vec4 sourceRect;
#ifndef UNIFY_CPU_RIPPLES
layout(location = 5) flat in vec4 fragRipples[10];
layout(location = 15) flat in int fragRippleCount;
#endif
#ifdef UNIFY_COMPACT_RIPPLES
layout(location = 5) flat in uvec2 fragRippleRange;
#endif

#ifdef UNIFY_COMPACT_RIPPLES
struct PreparedRippleEvent {
    vec4 parameters;
    vec4 factors;
};

layout(std140, set = 0, binding = 15) uniform RipplePool {
    PreparedRippleEvent events[512];
} ripplePool;
#endif

#include "Include/uniforms.glsl"
#include "Include/profiler.glsl"
#include "Include/Disturbance/properties.glsl"
#include "Include/element.glsl"

layout(set = 0, binding =  2) uniform sampler2D source;
layout(set = 0, binding =  3) uniform sampler2D environmentMap;
layout(set = 0, binding =  4) uniform sampler2D blur1;
layout(set = 0, binding =  5) uniform sampler2D blur2;
layout(set = 0, binding =  6) uniform sampler2D blur3;
layout(set = 0, binding =  7) uniform sampler2D blur4;
layout(set = 0, binding = 12) uniform sampler2D backdrop;

#include "Include/Helpers/maths.glsl"
#include "Include/Material/materials.glsl"
#include "Include/parameters.glsl"
#include "Include/types.glsl"
#include "Include/Geometry/rippleProperties.glsl"
#include "Include/Material/properties.glsl"
#include "Include/Helpers/interpolation.glsl"
#include "Include/Helpers/hash.glsl"
#include "Include/Helpers/noiseCache.glsl"
#include "Include/Helpers/noise.glsl"
#include "Include/Helpers/marble.glsl"
#include "Include/MatMap/matmaps.glsl"
#include "Include/MatMap/cow.glsl"
#include "Include/MatMap/ladybug.glsl"
#include "Include/MatMap/marble.glsl"
#include "Include/MatMap/resolver.glsl"
#include "Include/MatMap/relief.glsl"
#include "Include/MatMap/coverage.glsl"

#include "Include/Helpers/colour.glsl"
#include "Include/Helpers/sampling.glsl"
#include "Include/Helpers/optics.glsl"

#include "Include/Geometry/ripple.glsl"
#include "Include/Disturbance/disturbance.glsl"
#include "Include/MatMap/disturbance.glsl"
#include "Include/Geometry/geometry.glsl"
#include "Include/Geometry/surface.glsl"

#include "Include/Mode/refract.glsl"
#include "Include/Mode/normal.glsl"
#include "Include/Mode/dispersion.glsl"
#include "Include/Mode/absorption.glsl"
#include "Include/Mode/glass.glsl"
#include "Include/Mode/metal.glsl"
#include "Include/Mode/iridescent.glsl"
#include "Include/Material/shading.glsl"

void main() {
    if (fragElementID == 0xffffffffu) {
        fragColor = sampleBackground(gl_FragCoord.xy / frame.resolution);
        return;
    }

    panelSize = sourceRect.zw * frame.resolution;

    a = fragLens.x;
    g = fragLens.y;
    b = fragLens.z;
    n_z = fragLens.w;

    n_x = fragProfile.x;
    n_y = fragProfile.y;
    edgeBlendWidth = fragProfile.z;
    lensScale = fragProfile.w;
    loadRippleProperties(elements[fragElementID].rippleStrength, elements[fragElementID].rippleSpatial, elements[fragElementID].rippleDamping, elements[fragElementID].rippleEnvelope);
    PROFILE_INIT();

    PROFILE_BEGIN(0);
    MatMapSample M = resolveSurface(fragElementID, qt_TexCoord0);
    PROFILE_END(0);

    PROFILE_BEGIN(1);
    float footprint = fwidth(M.field.value);
    float coverage = materialCoverage(M, footprint);
    Function E = embossField(M);
    PROFILE_END(1);

    SurfaceData S = calculateSurface(qt_TexCoord0, E, M.emboss.y, M.emboss.z, fragElementID, M);

    if (S.fieldValue <= 0.0) {
        PROFILE_STORE(); 
        discard;
    }

    PROFILE_BEGIN(7);
    vec3 colour = shadeSurface(M, S, coverage);
    if (testEnabled(TEST_FORCE_GRADIENT)) {
        colour += 0.0001 * vec3(M.field.gradient, 0.0);
    }
    PROFILE_END(7);

    PROFILE_STORE();

    fragColor = vec4(colour * S.opacity, S.opacity);
}