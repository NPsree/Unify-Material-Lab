#version 450

layout(location = 0) out vec4 outColor;

layout(location = 0) flat in vec4 fragColour;
layout(location = 1) flat in uint fragHovered;
layout(location = 2) in vec2 uv;
layout(location = 3) flat in uint fragBackground;

layout(std140, set = 0, binding = 0) uniform FrameUniforms {
    vec2 resolution;
    float time;
    float brightness;
} frame;

layout(set = 0, binding = 2) uniform sampler2D background;
layout(set = 0, binding = 3) uniform sampler2D environment;

void main() {
    vec2 screenUV = gl_FragCoord.xy / frame.resolution;

    if (fragBackground != 0u) {
        outColor = texture(background, screenUV);
        return;
    }

    vec2 p = uv * 2.0 - 1.0;
    vec2 offset = p * dot(p, p) * 0.025;

    vec3 colour = texture(background, screenUV + offset).rgb;

    colour = mix(colour, fragColour.rgb, 0.08);

    if (fragHovered != 0u)
        colour *= 1.1;

    outColor = vec4(colour, 1.0);
}