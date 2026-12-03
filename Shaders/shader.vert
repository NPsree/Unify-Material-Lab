#version 450

struct ElementGPU {
    vec2 position;
    vec2 size;

    vec4 colour;

    vec2 scale;
    uint hovered;
    uint opened;
};

layout(std430, set = 0, binding = 1)
readonly buffer ElementBuffer {
    ElementGPU elements[];
};

layout(location = 0) flat out vec4 fragColour;
layout(location = 1) flat out uint fragHovered;
layout(location = 2) out vec2 uv;

void main() {
    ElementGPU E = elements[gl_InstanceIndex];
    vec2 corner = vec2(float(gl_VertexIndex & 1), float((gl_VertexIndex >> 1) & 1));
    vec2 size = E.opened != 0u ? E.size * E.scale : E.size;
    vec2 p = E.position + corner * size;
    gl_Position = vec4(p, 0.0, 1.0);
    fragColour = E.colour;
    fragHovered = E.hovered;
    uv = corner;
}