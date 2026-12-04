#version 450
#extension GL_GOOGLE_include_directive : require

layout(location = 0) out vec4 fragColor;

layout(location = 0) flat in vec4 fragLens;
layout(location = 1) flat in vec4 fragProfile;
layout(location = 2) in vec2 qt_TexCoord0;
layout(location = 3) flat in uint fragMaterialID;
layout(location = 4) flat in vec4 sourceRect;
layout(location = 5) flat in vec4 fragRipples[10];
layout(location = 15) flat in int fragRippleCount;

#include "Include/uniforms.glsl"

layout(set = 0, binding = 2) uniform sampler2D source;
layout(set = 0, binding = 3) uniform sampler2D environmentMap;
layout(set = 0, binding = 4) uniform sampler2D blur1;
layout(set = 0, binding = 5) uniform sampler2D blur2;
layout(set = 0, binding = 6) uniform sampler2D blur3;
layout(set = 0, binding = 7) uniform sampler2D blur4;

#include "Include/Material/materials.glsl"
#include "Include/parameters.glsl"
#include "Include/Material/properties.glsl"
#include "Include/Geometry/bounds.glsl"
#include "Include/types.glsl"

#include "Include/Helpers/maths.glsl"
#include "Include/Helpers/colour.glsl"
#include "Include/Helpers/sampling.glsl"
#include "Include/Helpers/optics.glsl"

#include "Include/Geometry/ripple.glsl"
#include "Include/Geometry/geometry.glsl"

#include "Include/Mode/refract.glsl"
#include "Include/Mode/normal.glsl"
#include "Include/Mode/dispersion.glsl"
#include "Include/Mode/absorption.glsl"
#include "Include/Mode/glass.glsl"
#include "Include/Mode/metal.glsl"

void main() {
    if (fragMaterialID == 0xffffffffu) {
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

    v_wave = 170.0 * lensScale;
    c_w = 0.0012 / (lensScale * lensScale);
    c_d = 0.0015 / (lensScale * lensScale);

    MaterialGPU material = materials[fragMaterialID];

    loadSurfaceProperties(material);

    switch (material.info.x) {
        case MATERIAL_GLASS:
            loadGlassProperties(material);
            render_blur();
            break;

        case MATERIAL_METAL:
            loadMetalProperties(material);
            render_metal();
            break;

        default:
            fragColor = vec4(0.0);
            break;
    }
}