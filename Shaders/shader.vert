#version 450

struct ElementGPU {
    vec2 position;
    vec2 size;

    vec4 colour;

    vec2 scale;
    uint hovered;
    uint opened;
    vec4 ripples[10];
};

layout(std430, set = 0, binding = 1)
readonly buffer ElementBuffer {
    ElementGPU elements[];
};

layout(location = 0) flat out vec4 fragColour;
layout(location = 1) flat out uint fragHovered;
layout(location = 2) out vec2 uv;
layout(location = 3) flat out uint fragBackground;
layout(location = 4) flat out vec4 fragRect;
layout(location = 5) flat out vec4 fragRipples[10];

void main() {
    vec2 corner = vec2(float(gl_VertexIndex & 1), float((gl_VertexIndex >> 1) & 1));
    uv = corner;
    if (gl_InstanceIndex == 0) {
        gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);

        fragColour = vec4(1.0);
        fragHovered = 0u;
        fragBackground = 1u;

        fragRect = vec4(0.0, 0.0, 1.0, 1.0);
        for (int i = 0; i < 10; i++)
            fragRipples[i] = vec4(0.0, 0.0, -1.0, -1.0);
        return;
    }

    ElementGPU E = elements[gl_InstanceIndex - 1];

    vec2 size = E.opened != 0u ? E.size * E.scale : E.size;
    fragRect = vec4(E.position * 0.5 + 0.5, size * 0.5);
    vec2 p = E.position + corner * size;

    gl_Position = vec4(p, 0.0, 1.0);

    fragColour = E.colour;
    fragHovered = E.hovered;
    fragBackground = 0u;
    for (int i = 0; i < 10; i++)
        fragRipples[i] = E.ripples[i];
}
