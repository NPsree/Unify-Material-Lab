#version 450
#extension GL_GOOGLE_include_directive : require
#include "Include/sceneSampling.glsl"

layout(set = 0, binding = 11) uniform U_IMAGE sceneImage;

layout(location = 0) out vec4 fragColor;

void main() {
    fragColor = texelFetch(U_CLAMP(sceneImage), ivec2(gl_FragCoord.xy), 0);
}