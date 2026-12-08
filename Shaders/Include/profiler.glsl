#ifdef UNIFY_SHADER_PROFILE

layout(std430, set = 0, binding = 13) buffer ShaderProfileBuffer {
    uint samples[];
} profileBuffer;

uint profileTicks[8];

#define PROFILE_BEGIN(ID) uint profileStart##ID = clock2x32ARB().x
#define PROFILE_END(ID) profileTicks[ID] = clock2x32ARB().x - profileStart##ID + 1u

#define PROFILE_INIT() profileTicks[7] = 0u
#define PROFILE_STORE() storeShaderProfile()

void storeShaderProfile() {
    if (gl_HelperInvocation) return;

    const uint grid = 32u;

    uvec2 pixel = uvec2(gl_FragCoord.xy);
    uvec2 resolution = uvec2(frame.resolution);
    uvec2 cell = min(pixel * grid / resolution, uvec2(grid - 1u));

    uvec2 centre = (2u * cell + 1u) * resolution / (2u * grid);

    if (any(notEqual(pixel, centre))) return;

    uint slot = cell.y * grid + cell.x;
    uint offset = (fragElementID * grid * grid + slot) * 8u;

    for (uint i = 0u; i < 8u; i++) {
        profileBuffer.samples[offset + i] = profileTicks[i];
    }
}

#else

#define PROFILE_BEGIN(ID)
#define PROFILE_END(ID)
#define PROFILE_INIT()
#define PROFILE_STORE()

#endif