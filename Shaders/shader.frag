#version 450
#extension GL_GOOGLE_include_directive : require

#ifdef UNIFY_SHADER_PROFILE
#extension GL_ARB_shader_clock : require
#endif

#define UNIFY_MATERIAL_PASS
#include "Include/sceneSampling.glsl"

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

#ifdef UNIFY_SHADER_PROFILE

uint visReads = 0u;
uint visLevel = 0u;

uvec2 visLo = uvec2(0xffffffffu);
uvec2 visHi = uvec2(0u);

uint visTile() {
    uint nx = (uint(frame.resolution.x) + 7u) / 8u;
    uvec2 p = uvec2(gl_FragCoord.xy) / 8u;

    return p.y * nx + p.x;
}

uint replayTile() {
    uint s = profileBuffer.samples[1];

    uint nx = (uint(frame.resolution.x) + s - 1u) / s;
    uvec2 p = uvec2(gl_FragCoord.xy) / s;

    return p.y * nx + p.x;
}

void replayLookup(int level, vec2 uv) {
    if (gl_HelperInvocation || fragElementID != profileBuffer.samples[0]) return;

    visReads++;

    if (profileBuffer.samples[4u + replayTile()] == 0u) return;

    if (any(isnan(uv)) || any(isinf(uv)) || level < 0 || level > 4) {
        atomicOr(profileBuffer.samples[3], 1u);
        return;
    }

    uvec2 p = uvec2(clamp(uv * frame.resolution, vec2(0.0), frame.resolution - 1.0));

    uint pixel = p.y * uint(frame.resolution.x) + p.x;
    uint start = 4u + 4u * profileBuffer.samples[2];

    atomicOr(profileBuffer.samples[start + pixel], 1u << uint(level));
}

void visRecord(float alpha) {
    if (gl_HelperInvocation) return;

    if (testEnabled(0x10000000u)) {
        if (fragElementID != profileBuffer.samples[0]) return;

        uint j = 4u + profileBuffer.samples[2] + 3u * replayTile();

        atomicAdd(profileBuffer.samples[j], 1u);

        if (alpha == 1.0) {
            atomicAdd(profileBuffer.samples[j + 1u], 1u);
        }

        atomicAdd(profileBuffer.samples[j + 2u], visReads);

        return;
    }

    uvec2 n = (uvec2(frame.resolution) + 7u) / 8u;

    uint base = 8u * (fragElementID * n.x * n.y + visTile());

    atomicAdd(profileBuffer.samples[base], 1u);

    if (alpha == 1.0) {
        atomicAdd(profileBuffer.samples[base + 1u], 1u);
    }

    if (visReads == 0u) return;

    atomicAdd(profileBuffer.samples[base + 2u], visReads);
    atomicMax(profileBuffer.samples[base + 3u], visLevel);

    atomicMax(profileBuffer.samples[base + 4u], ~visLo.x);
    atomicMax(profileBuffer.samples[base + 5u], ~visLo.y);
    atomicMax(profileBuffer.samples[base + 6u], visHi.x);
    atomicMax(profileBuffer.samples[base + 7u], visHi.y);
}

#endif

#include "Include/Disturbance/properties.glsl"
#include "Include/element.glsl"

layout(set = 0, binding =  2) uniform U_IMAGE source;
layout(set = 0, binding =  3) uniform U_IMAGE environmentMap;
layout(set = 0, binding =  4) uniform U_IMAGE blur1;
layout(set = 0, binding =  5) uniform U_IMAGE blur2;
layout(set = 0, binding =  6) uniform U_IMAGE blur3;
layout(set = 0, binding =  7) uniform U_IMAGE blur4;
layout(set = 0, binding = 12) uniform U_IMAGE backdrop;
layout(set = 0, binding = 21) uniform U_ARRAY fieldTexture;
layout(set = 0, binding = 22) uniform U_ARRAY rippleTexture;
layout(set = 0, binding = 23) uniform U_ARRAY thinFilmTexture;
layout(set = 0, binding = 24) uniform U_ARRAY metalTexture;
layout(set = 0, binding = 25) uniform U_ARRAY refractionTexture;
layout(set = 0, binding = 26) uniform U_ARRAY shapeTexture;
layout(set = 0, binding = 27) uniform U_ARRAY spatialShapeTexture;
layout(set = 0, binding = 28) uniform U_ARRAY filmThicknessTexture;
layout(set = 0, binding = 29) uniform U_ARRAY elementDisturbanceTexture;
layout(set = 0, binding = 30) uniform U_ARRAY materialDisturbanceTexture;
layout(set = 0, binding = 31) uniform U_ARRAY blendedDisturbanceTexture;
layout(set = 0, binding = 32) uniform U_ARRAY embossTexture;
layout(set = 0, binding = 33) uniform U_ARRAY surfaceTexture;
layout(set = 0, binding = 37) uniform U_ARRAY surfaceCoordinateTexture;

layout(push_constant) uniform AnimationPlayback {
    vec4 film;
    vec4 fieldExtent;
    vec4 coordinateSampling;
} playback;

vec2 matMapFieldUV(vec2 uv) {
    vec2 extent = playback.fieldExtent.xy;
    vec2 capacity = vec2(textureSize(U_CACHE(fieldTexture), 0).xy);
    vec2 pixel = clamp(uv * extent, vec2(0.5), extent - 0.5);
    return pixel / capacity;
}

layout(constant_id =  4) const uint RIPPLE_CACHE_MODE = 3u;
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
layout(constant_id = 21) const uint PIPELINE_KEY = 0xffffffffu;
layout(constant_id = 22) const uint SURFACE_COORDINATE_MODE = 1u;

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
    if (RIPPLE_CACHE_MODE == 0u) return ripple(point, fragRippleRange);
    vec3 cached;
    if (RIPPLE_CACHE_MODE == 1u) {
        cached = sampleBicubic(rippleTexture, fragFieldUV, fragElementID).rgb;
    }
    else if (RIPPLE_CACHE_MODE == 2u) {
        cached = textureLod(U_CACHE(rippleTexture), vec3(fragFieldUV, float(fragElementID)), 0.0).rgb;
    }
    else {
        cached = sampleBiquadratic(rippleTexture, fragFieldUV, fragElementID);
    }
    return Function(cached.x, cached.yz);
}

#include "Include/Disturbance/disturbance.glsl"

DisturbanceContribution resolveElementDisturbance(vec2 point, uint elementID) {
    DisturbanceGPU properties = loadElementDisturbance(elementID);
    if (ELEMENT_DISTURBANCE_CACHE_ENABLED == 0u) return evaluateDisturbance(point, properties);
    vec3 cached = textureLod(U_CACHE(elementDisturbanceTexture), vec3(fragFieldUV, float(elementID)), 0.0).rgb;
    return evaluateDisturbance(Function(cached.x, cached.yz), properties);
}

#include "Include/MatMap/disturbance.glsl"
#include "Include/Geometry/geometry.glsl"
#include "Include/Geometry/surface.glsl"

#include "Include/Coordinates/material.glsl"
#include "Include/Coordinates/surface.glsl"
#include "Include/Coordinates/surfaceCache.glsl"

const uint MATERIAL_MASK = PIPELINE_KEY & 31u;
const uint COATING_MASK = (PIPELINE_KEY >> 5u) & 3u;
const bool VELVET_ENABLED = (PIPELINE_KEY & 128u) != 0u;

#include "Include/Mode/refract.glsl"
#include "Include/Mode/normal.glsl"
#include "Include/Mode/dispersion.glsl"
#include "Include/Mode/absorption.glsl"
#include "Include/Mode/glass.glsl"
#include "Include/Mode/metal.glsl"
#include "Include/Mode/iridescent.glsl"
#include "Include/Mode/paper.glsl"
#include "Include/Mode/plastic.glsl"
#include "Include/Material/shading.glsl"
#include "Include/Mode/spectralHeatmap.glsl"

float velvetPile(uint id) {
    MaterialGPU m = loadMaterial(id);
    if (m.info.x != MATERIAL_PAPER) return 0.0;
    return m.surface.z * smoothstep(0.0, 0.85, m.surface.w);
}

void addVelvetFuzz(inout SurfaceData S, MatMapSample M, inout float coverage, vec2 fieldStep) {
    const float fuzzDensity = 7.5;
    const float fuzzBend = 12.5;
    
    // Skip pipelines without paper
    if (!VELVET_ENABLED || (MATERIAL_MASK & 8u) == 0u) return;

    // Restrict evaluation to the silhouette
    float dist = S.edgeDistance;
    if (dist <= -fuzzLength || dist >= velvetRootWidth()) return;

    // Material-dependent fibre density
    float base = velvetPile(M.baseMaterial);
    float top = M.baseMaterial == M.patchMaterial ? base : velvetPile(M.patchMaterial);
    if (max(base, top) <= 0.0) return;

    // Project onto the silhouette
    vec2 outward = S.normal.xy / max(length(S.normal.xy), 1e-5);
    vec2 rootOffset = outward * dist;
    vec2 rootPosition = S.position.xy + rootOffset;
    vec2 root = rootPosition + 0.5 * panelSize;

    // Anchor fibre roots to the surface
    vec2 rootFieldUV = fragFieldUV + rootOffset * fieldStep;
    vec2 surfaceRoot = fibrePosition(rootPosition, rootFieldUV);

    // Fibre coordinates
    vec2 texSize = vec2(textureSize(U_TILE(fibreMap), 0));
    vec2 tangent = vec2(-outward.y, outward.x);
    float t = -dist / fuzzLength;

    // Local fibre orientation
    float lean = textureLod(U_TILE(fibreMap), (surfaceRoot / 5.0 + vec2(73.0, 151.0)) / texSize, 0.0).w;

    // Progressive fibre bending
    // Wind properties
    const vec2 windDirection = normalize(vec2(1.0, 0.35));
    const float windStrength = 30.0;
    const float windSpeed = 3.8;

    // Wind propagation
    float windTime = frame.time * windSpeed;
    float windPosition = dot(surfaceRoot, windDirection);

    // Travelling gusts
    float gust = 0.55;
    gust += 0.28 * sin(1.8 * windTime - 0.012 * windPosition);
    gust += 0.17 * sin(3.1 * windTime - 0.027 * windPosition);

    // Individual fibre response
    float response = 1.0 + 0.25 * lean;

    // Project wind onto the local tangent
    float wind = dot(windDirection, tangent) * windStrength * gust * response;

    // Progressive fibre bending
    float strand = clamp(t, 0.0, 1.0);
    float naturalBend = lean * t * (0.5 + 1.6 * max(t, 0.0)) * fuzzBend;
    float windBend = wind * strand * strand;

    vec2 bend = tangent * (naturalBend + windBend);
    vec2 bentRoot = root - bend;
    vec2 bentSurfaceRoot = surfaceRoot - bend;

    // Resolve material independently at the fibre root
    float rootCoverage = coverage;
    if (dist < edgeBlendWidth && M.baseMaterial != M.patchMaterial) {
        vec2 sampleRoot = bentRoot - outward * (edgeBlendWidth + 1.0);
        vec2 delta = sampleRoot - (S.position.xy + 0.5 * panelSize);
        vec2 rootUV = fragFieldUV + delta * fieldStep;
        vec3 fieldAtRoot = textureLod(U_CACHE(fieldTexture), vec3(matMapFieldUV(rootUV), float(fragElementID)), 0.0).rgb;
        MatMapSample R = M;
        R.field = Function(fieldAtRoot.x, fieldAtRoot.yz);
        rootCoverage = materialCoverage(R, abs(fieldAtRoot.y) + abs(fieldAtRoot.z));
    }
    // if (base > 0.0 && top == 0.0) rootCoverage = 0.0;
    float pile = mix(base, top, rootCoverage);
    if (pile <= 0.0) return;

    // Individual fibre variation
    // Soft fibre sampling
    vec2 fibreUV = bentSurfaceRoot / texSize;
    vec2 fibreStep = tangent * 0.85 / texSize;

    vec4 centre = textureLod(U_TILE(fibreMap), fibreUV, 0.0);
    vec4 left = textureLod(U_TILE(fibreMap), fibreUV - fibreStep, 0.0);
    vec4 right = textureLod(U_TILE(fibreMap), fibreUV + fibreStep, 0.0);

    S.fringeSample = 0.5 * centre + 0.25 * (left + right);
    if (dist >= edgeBlendWidth) return;
    float noise = S.fringeSample.w;
    float tuft = 0.5 + 0.5 * noise;
    float reach = mix(0.4, 1.0, tuft) * fuzzLength;

    // Dense underlying pile
    float undercoat = 0.49 * smoothstep(-0.5 * fuzzLength, 0.55, dist);

    // Longer, softer fibre tips
    float tips = mix(0.16, 0.35, tuft) * smoothstep(-reach, 0.35, dist);

    // Combined coverage
    float fringe = undercoat + (1.0 - undercoat) * tips;

    // Density adjustment
    fringe = 1.0 - pow(1.0 - fringe, fuzzDensity);
    float seal = smoothstep(-0.35 * reach, 0.0, dist);
    fringe = mix(fringe, 1.0, seal);

    // Progressive fibre translucency
    float tipFade = smoothstep(0.0, reach, -dist);
    fringe *= 1.0 - 0.65 * tipFade;
    
    float extra = (qt_Opacity - S.opacity) * fringe;
    // float marker = cos(surfaceRoot.x * 0.15);
    // extra *= smoothstep(0.75, 0.95, marker);
    if (extra <= 0.0) return;

    // Preserve non-fibrous material coverage
    float alpha = S.opacity + extra * pile;
    coverage = clamp((coverage * S.opacity + rootCoverage * extra * top) / max(alpha, 1e-6), 0.0, 1.0);
    S.opacity = alpha;
}

vec3 coordinateGrid(vec2 p) {
    const float spacing = 32.0;
    vec2 gridUV = p / spacing;
    vec2 cell = floor(gridUV);
    float checker = mod(cell.x + cell.y, 2.0);
    vec3 dark = vec3(0.035);
    vec3 light = vec3(0.65);
    vec3 colour = mix(dark, light, checker);
    vec2 distanceToLine = abs(fract(gridUV + 0.5) - 0.5);
    vec2 width = max(fwidth(gridUV), vec2(0.00001));
    vec2 line = 1.0 - smoothstep(vec2(0.0), width, distanceToLine);
    colour = mix(colour, vec3(0.95, 0.15, 0.05), max(line.x, line.y));

    return colour;
}

Coordinates metricSurfaceCoordinates(SurfaceData S) {
    vec2 p = S.position.xy;
    vec2 position = metricSurfacePosition(p);
    mat2 inputJacobian = mat2(S.positionDx.xy, S.positionDy.xy);
    mat2 outputJacobian = mat2(dFdx(position), dFdy(position));
    mat2 J = outputJacobian * inverse(inputJacobian);
    return Coordinates(position, J);
}

Coordinates hybridSurfaceCoordinates(SurfaceData S, float weight) {
    vec2 p = S.position.xy;
    vec2 separable = separableSurfacePosition(p);
    vec2 metric = metricSurfacePosition(p);
    vec2 position = mix(separable, metric, weight);
    mat2 inputJacobian = mat2(S.positionDx.xy, S.positionDy.xy);
    mat2 outputJacobian = mat2(dFdx(position), dFdy(position));
    mat2 J = outputJacobian * inverse(inputJacobian);
    return Coordinates(position, J);
}

Coordinates materialCoordinates(SurfaceData S) {
    vec2 p = S.position.xy;
    vec2 restPosition = p;

    if (fragRippleRange.y != 0u && c_f != 0.0 && shapeCurvature > 0.0) {
        Function R = ripple(p);
        vec2 power = vec2(1.0) / ((shapeExponent + vec2(1.0)) * shapeCurvature);
        restPosition = materialRestPosition(p, R, power, c_f / f, c_d);
    }

    vec2 position;
    if (fragLens.y == 0.0 || (fragLens.y == 2.0 && p.x < 0.0)) {
        position = metricSurfacePosition(restPosition);
    }
    else {
        vec2 exponents = shapeExponent + vec2(1.0);
        vec2 halfExtent = pow(vec2(f), vec2(1.0) / exponents) / geometryInverse.xy;

        position = cachedSurfacePosition(surfaceCoordinateTexture, restPosition, halfExtent, fragElementID);
    }

    mat2 inputJacobian = mat2(S.positionDx.xy, S.positionDy.xy);
    mat2 outputJacobian = mat2(dFdx(position), dFdy(position));
    mat2 J = outputJacobian * inverse(inputJacobian);
    return Coordinates(position, J);
}

void main() {

#ifdef UNIFY_SHADER_PROFILE
    if (testEnabled(0x20000000u)) {
        if (fragElementID != 0xffffffffu) discard;

        uint m = profileBuffer.samples[visTile()];

        vec3 c = vec3(0.0);

        if (m == 1u) c = vec3(0, 0, 1);
        else if (m == 2u) c = vec3(0, 1, 0);
        else if (m == 4u) c = vec3(1, 1, 0);
        else if (m != 0u) c = vec3(1, 0, 0);

        fragColor = vec4(c, 1.0);
        return;
    }
#endif

    if (MATERIAL_MASK == 0u || fragElementID == 0xffffffffu) {
        fragColor = (SPECTRAL_HEATMAP_PX > 0u || SPECTRAL_BUDGET != 0u) ? vec4(0.0, 0.0, 0.0, 1.0) : sampleBackground(gl_FragCoord.xy / frame.resolution);
        return;
    }

    panelSize = sourceRect.zw * frame.resolution;

    shapeCurvature = fragLens.x;
    b = fragLens.z;
    invBlurLength = fragLens.w;
    shapeExponent = fragProfile.xy;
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

#if 0
    if (fragElementID == 3u && testEnabled(512u)) {
        // Underlying surface without emboss
        SurfaceData base = calculateSurface(qt_TexCoord0, E, 0.0, 0.0, fragElementID, M);

        // Normal displacement
        float amplitude = b * M.emboss.z;
        float displacement = amplitude * E.value;
        vec3 delta = displacement * base.normal;
        vec3 displaced = base.position + delta;

        // Projected deformation Jacobian
        mat2 J0 = mat2(base.positionDx.xy, base.positionDy.xy);
        mat2 J1 = mat2(dFdx(displaced.xy), dFdy(displaced.xy));
        mat2 J = J1 * inverse(J0);

        // Visualise displacement components
        vec3 colour = abs(delta) / max(abs(amplitude), 1e-6);

        // Detect local folding
        if (determinant(J) <= 0.0) {
            colour = vec3(1.0, 1.0, 1.0);
        }
        if (base.opacity <= 0.0) discard;

        fragColor = vec4(colour * base.opacity, base.opacity);
        return;
    }
#endif

    SurfaceData S = calculateSurface(qt_TexCoord0, E, M.emboss.y, M.emboss.z, fragElementID, M);

#if 0
    if (fragElementID == 3u && fragLens.y == 2.0) {
        Coordinates C = materialCoordinates(S);
        vec3 colour = coordinateGrid(C.position);
        if (determinant(C.jacobian) <= 0.0) {
            colour = vec3(1.0, 0.0, 1.0);
        }
        if (S.opacity <= 0.0) discard;
        fragColor = vec4(colour * S.opacity, S.opacity);
        return;
    }
#endif

    if (VELVET_ENABLED && SPECTRAL_HEATMAP_PX == 0u && SPECTRAL_BUDGET == 0u) {
        vec2 fieldStep = vec2(dFdx(fragFieldUV.x), dFdy(fragFieldUV.y)) / vec2(S.positionDx.x, S.positionDy.y);
        addVelvetFuzz(S, M, coverage, fieldStep);
    }

    if (S.fieldValue <= 0.0 && S.opacity <= 0.0) {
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
    // vec3 colour = mix(0.5 + 0.5 * S.normal, vec3(coverage), 0.25);
#ifdef UNIFY_SHADER_PROFILE
    if (testEnabled(0x40000000u)) visRecord(S.opacity);
#endif
    if (testEnabled(TEST_FORCE_GRADIENT)) {
        colour += 0.0001 * vec3(M.field.gradient, 0.0);
    }
    PROFILE_END(7);

    PROFILE_STORE();

    fragColor = vec4(colour * S.opacity, S.opacity);
}