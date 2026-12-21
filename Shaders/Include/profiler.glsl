#ifdef UNIFY_SHADER_PROFILE

layout(std430, set = 0, binding = 13) buffer ShaderProfileBuffer {
    uint samples[];
} profileBuffer;

uint profileTicks[12];
uint profileCalls[12];

#define TIMER_BEGIN(ID) uint profileStart##ID = clock2x32ARB().x

#define TIMER_END(ID) \
    profileTicks[ID] += clock2x32ARB().x - profileStart##ID; \
    profileCalls[ID]++

#ifdef UNIFY_PROFILE_NOISE

#define PROFILE_BEGIN(ID)
#define PROFILE_END(ID)

#define NOISE_BEGIN(ID) TIMER_BEGIN(ID)
#define NOISE_END(ID) TIMER_END(ID)

#else

#define PROFILE_BEGIN(ID) TIMER_BEGIN(ID)
#define PROFILE_END(ID) TIMER_END(ID)

#define NOISE_BEGIN(ID)
#define NOISE_END(ID)

#endif

#define PROFILE_INIT() initShaderProfile()
#define PROFILE_STORE() storeShaderProfile()

void initShaderProfile() {
    for (uint i = 0u; i < 12u; i++) {
        profileTicks[i] = 0u;
        profileCalls[i] = 0u;
    }
}

void storeShaderProfile() {
    if (testEnabled(0x60000000u)) return;
    if (gl_HelperInvocation || SPECTRAL_BUDGET != 0u) return;

    const uint grid = 32u;

    uvec2 pixel = uvec2(gl_FragCoord.xy);
    uvec2 resolution = uvec2(frame.resolution);
    uvec2 cell = min(pixel * grid / resolution, uvec2(grid - 1u));

    uvec2 centre = (2u * cell + 1u) * resolution / (2u * grid);

    if (any(notEqual(pixel, centre))) return;

    uint slot = cell.y * grid + cell.x;
    uint offset = (fragElementID * grid * grid + slot) * 24u;

    for (uint i = 0u; i < 12u; i++) {
        profileBuffer.samples[offset + i * 2u] = profileTicks[i];
        profileBuffer.samples[offset + i * 2u + 1u] = profileCalls[i];
    }
}

#else

#define PROFILE_BEGIN(ID)
#define PROFILE_END(ID)
#define PROFILE_INIT()
#define PROFILE_STORE()

#define NOISE_BEGIN(ID)
#define NOISE_END(ID)

#endif