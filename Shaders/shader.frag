#version 450
#extension GL_GOOGLE_include_directive : require

layout(location = 0) out vec4 fragColor;

layout(location = 0) flat in vec4 fragColour;
layout(location = 1) flat in uint fragHovered;
layout(location = 2) in vec2 qt_TexCoord0;
layout(location = 3) flat in uint fragBackground;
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

#include "Include/parameters.glsl"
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

// ========================================================================
// HELPERS
// ========================================================================



// ========================================================================
// GLASS CALCULUS
// ========================================================================



// =========================================================================
// MAIN FUNCTIONS
// =========================================================================



// =========================================================================
// MODE PICKER
// =========================================================================

void main() {
    if (fragBackground != 0u) {
        fragColor = sampleBackground(gl_FragCoord.xy / frame.resolution);
        return;
    }

    panelSize = sourceRect.zw * frame.resolution;

    lensScale = sqrt((panelSize.x * panelSize.y) / 150000.0);

    float ar = panelSize.x / panelSize.y;
    if(ar >= 1) {
        n_x = 2.0 * round(ar) * edgeSharpness;
        n_y = 2.0 * edgeSharpness;
    }
    else {
        n_y = 2.0 * round(1 / ar) * edgeSharpness;
        n_x = 2.0 * edgeSharpness;
    }

    // a = panelSize.x * 0.46;//0.31;
    // g = panelSize.y * 0.46;//0.31;
    vec2 halfExtent = max(panelSize * 0.5 - vec2(2.0), vec2(0.001));
    a = halfExtent.x / pow(f, 1.0 / n_x);
    g = halfExtent.y / pow(f, 1.0 / n_y);
    b = 40.0 * lensScale;

    v_wave = 170.0 * lensScale;
    c_w = 0.0012 / (lensScale * lensScale);
    c_d = 0.0015 / (lensScale * lensScale);

    tintParams = vec4(1.0, 0.0, 0.7, 0.000007 / pow(lensScale, t_power));

    switch (debugMode) {
        case 0: render_col(); break;
        case 1: render_norm(); break;
        case 2: render_disp(); break;
        case 3: render_abs(); break;
        case 4: render_blur(); break;
        case 5: render_metal(); break;
        default: render_blur(); break;
    }
}