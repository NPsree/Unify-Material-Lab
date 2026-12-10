#pragma once

struct alignas(16) FrameUniforms {
    float width;
    float height;
    float time;
    float brightness;
    uint32_t testFlags;
    uint32_t padding[3];
};

static_assert(sizeof(FrameUniforms) == 32);

#ifdef UNIFY_RIPPLE_UBO
inline constexpr uint32_t MAX_RIPPLE_UBO_ELEMENTS = 32;

struct alignas(16) PreparedRippleUniform {
    glm::vec4 info;
    std::array<glm::vec4, 10> parameters;
    std::array<glm::vec4, 10> factors;
};

static_assert(sizeof(PreparedRippleUniform) == 336);
static_assert(offsetof(PreparedRippleUniform, parameters) == 16);
static_assert(offsetof(PreparedRippleUniform, factors) == 176);

inline constexpr size_t FRAME_UNIFORM_BUFFER_SIZE = sizeof(FrameUniforms) + MAX_RIPPLE_UBO_ELEMENTS * sizeof(PreparedRippleUniform);
#else
inline constexpr size_t FRAME_UNIFORM_BUFFER_SIZE = sizeof(FrameUniforms);
#endif

#ifdef UNIFY_COMPACT_RIPPLES
inline constexpr uint32_t MAX_ACTIVE_RIPPLES = 512;

struct alignas(16) PreparedRippleEvent {
    glm::vec4 parameters;
    glm::vec4 factors;
};

static_assert(sizeof(PreparedRippleEvent) == 32);
static_assert(offsetof(PreparedRippleEvent, factors) == 16);

inline constexpr size_t RIPPLE_POOL_SIZE = MAX_ACTIVE_RIPPLES * sizeof(PreparedRippleEvent);
#endif
