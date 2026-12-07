#version 450

layout(set = 0, binding = 11) uniform sampler2D sceneImage;

layout(location = 0) out vec4 fragColor;

void main() {
    fragColor = texelFetch(sceneImage, ivec2(gl_FragCoord.xy), 0);
}