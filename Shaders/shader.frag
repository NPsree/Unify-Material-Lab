#version 450

layout(location = 0) out vec4 outColor;

layout(location = 0) flat in vec4 fragColour;
layout(location = 1) flat in uint fragHovered;
layout(location = 2) in vec2 uv;

layout(std140, set = 0, binding = 0)
uniform FrameUniforms {
    vec2 resolution;
    float time;
    float brightness;
} frame;

void main() {
    float hover = fragHovered != 0u ? 1.1 : 1.0;
    outColor = vec4(fragColour.rgb * hover * frame.brightness, fragColour.a);
}