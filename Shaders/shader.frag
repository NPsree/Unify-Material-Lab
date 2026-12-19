#version 450
#extension GL_GOOGLE_include_directive : require

#ifdef UNIFY_SHADER_PROFILE
#extension GL_ARB_shader_clock : require
#endif

layout(location =  0) out vec4 fragColor;

layout(location =  0) flat in vec4 fragLens;
layout(location =  1) flat in vec4 fragProfile;
layout(location =  2) in vec2 qt_TexCoord0;
layout(location =  3) flat in uint fragElementID;
layout(location =  4) flat in vec4 sourceRect;
layout(location =  5) flat in uvec2 fragRippleRange;
layout(location =  6) flat in vec4 fragGeometryInverse;
layout(location =  7) in vec2 fragFieldUV;
layout(location =  8) flat in uvec4 fragSurfaceInfo;
layout(location =  9) flat in vec2 fragBoundary;
layout(location = 10) flat in vec4 fragEmboss;
layout(location = 11) flat in vec4 fragSpatialShape;

#include "Include/Geometry/rippleBuffers.glsl"
#include "Include/uniforms.glsl"
layout(constant_id = 16) const uint SPECTRAL_BUDGET = 0u;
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
layout(set = 0, binding = 21) uniform sampler2DArray fieldTexture;
layout(set = 0, binding = 22) uniform sampler2DArray rippleTexture;
layout(set = 0, binding = 23) uniform sampler2DArray thinFilmTexture;
layout(set = 0, binding = 24) uniform sampler2DArray metalTexture;
layout(set = 0, binding = 25) uniform sampler2DArray refractionTexture;
layout(set = 0, binding = 26) uniform sampler2DArray shapeTexture;
layout(set = 0, binding = 27) uniform sampler2DArray spatialShapeTexture;
layout(set = 0, binding = 28) uniform sampler2DArray filmThicknessTexture;
layout(set = 0, binding = 29) uniform sampler2DArray elementDisturbanceTexture;
layout(set = 0, binding = 30) uniform sampler2DArray materialDisturbanceTexture;
layout(set = 0, binding = 31) uniform sampler2DArray blendedDisturbanceTexture;
layout(set = 0, binding = 32) uniform sampler2DArray embossTexture;
layout(set = 0, binding = 33) uniform sampler2DArray surfaceTexture;

layout(constant_id =  4) const uint RIPPLE_CACHE_ENABLED = 1u;
layout(constant_id =  5) const uint THIN_FILM_CACHE_ENABLED = 1u;
layout(constant_id =  6) const uint METAL_CACHE_ENABLED = 1u;
layout(constant_id =  7) const uint REFRACTION_CACHE_ENABLED = 1u;
layout(constant_id =  8) const uint SHAPE_CACHE_ENABLED = 0u;
layout(constant_id =  9) const uint SPATIAL_SHAPE_CACHE_ENABLED = 0u;
layout(constant_id = 10) const uint FILM_THICKNESS_CACHE_ENABLED = 1u;
layout(constant_id = 11) const uint ELEMENT_DISTURBANCE_CACHE_ENABLED = 1u;
layout(constant_id = 12) const uint MATERIAL_DISTURBANCE_CACHE_ENABLED = 1u;
layout(constant_id = 13) const uint BLENDED_DISTURBANCE_CACHE_ENABLED = 1u;
layout(constant_id = 14) const uint EMBOSS_CACHE_MODE = 0u;
layout(constant_id = 15) const uint SPECTRAL_HEATMAP_PX = 0u;
layout(constant_id = 20) const uint SURFACE_CACHE_ENABLED = 0u;

#include "Include/Helpers/maths.glsl"
#include "Include/Material/materials.glsl"
#include "Include/Material/spectral.glsl"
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
#include "Include/MatMap/field.glsl"
#include "Include/MatMap/resolver.glsl"
#include "Include/MatMap/relief.glsl"
#include "Include/MatMap/emboss.glsl"
#include "Include/MatMap/coverage.glsl"

#include "Include/Helpers/colour.glsl"
#include "Include/Helpers/sampling.glsl"
#include "Include/Helpers/optics.glsl"

#include "Include/Geometry/ripple.glsl"

Function ripple(vec2 point) {
    if (fragRippleRange.y == 0u) return Function(0.0, vec2(0.0));
    if (RIPPLE_CACHE_ENABLED == 0u) return ripple(point, fragRippleRange);
    vec3 cached = textureLod(rippleTexture, vec3(fragFieldUV, float(fragElementID)), 0.0).rgb;
    return Function(cached.x, cached.yz);
}

#include "Include/Disturbance/disturbance.glsl"

DisturbanceContribution resolveElementDisturbance(vec2 point, uint elementID) {
    DisturbanceGPU properties = loadElementDisturbance(elementID);
    if (ELEMENT_DISTURBANCE_CACHE_ENABLED == 0u) return evaluateDisturbance(point, properties);
    vec3 cached = textureLod(elementDisturbanceTexture, vec3(fragFieldUV, float(elementID)), 0.0).rgb;
    return evaluateDisturbance(Function(cached.x, cached.yz), properties);
}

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
#include "Include/Mode/spectralHeatmap.glsl"

void main() {
    if (fragElementID == 0xffffffffu) {
        fragColor = (SPECTRAL_HEATMAP_PX > 0u || SPECTRAL_BUDGET != 0u) ? vec4(0.0, 0.0, 0.0, 1.0) : sampleBackground(gl_FragCoord.xy / frame.resolution);
        return;
    }

    panelSize = sourceRect.zw * frame.resolution;

    shapeGradientScale = fragLens.xy;
    b = fragLens.z;
    invBlurLength = fragLens.w;
    shapeExponent = uvec2(fragProfile.xy);
    edgeBlendWidth = fragProfile.z;
    invPanelLength = fragProfile.w;
    geometryInverse = fragGeometryInverse;
    loadElementRippleProperties(fragElementID);

    // loadGlassProperties(loadMaterial(loadElementSurface(fragElementID).x));
    // render_col();

    PROFILE_INIT();

    PROFILE_BEGIN(0);
    MatMapSample M = resolveSurface(fragElementID, qt_TexCoord0);
    PROFILE_END(0);

    float footprint = fwidth(M.field.value);
    float coverage = materialCoverage(M, footprint);
    PROFILE_BEGIN(1);
    Function E = Function(0.0, vec2(0.0));
    if (SURFACE_CACHE_ENABLED == 0u) E = embossField(M);
    PROFILE_END(1);

    SurfaceData S = calculateSurface(qt_TexCoord0, E, M.emboss.y, M.emboss.z, fragElementID, M);

    if (S.fieldValue <= 0.0) {
        PROFILE_STORE(); 
        discard;
    }

    if (SPECTRAL_HEATMAP_PX > 0u || SPECTRAL_BUDGET != 0u) {
        vec3 colour = spectralHeatmap(M, S, coverage);
        PROFILE_STORE();
        fragColor = vec4(colour * S.opacity, S.opacity);
        return;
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