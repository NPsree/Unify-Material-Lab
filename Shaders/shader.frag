#version 450

layout(location = 0) out vec4 outColor;
layout(location = 0) in vec3 fragColor;

layout(std140, set = 0, binding = 0) uniform FrameUniforms {
    vec2 resolution;
    float time;
    float brightness;
} frame;

void main() {
    // float pulse = 0.5 + 0.5 * sin(frame.time);
    outColor = vec4(fragColor * frame.brightness, 1.0);
}

