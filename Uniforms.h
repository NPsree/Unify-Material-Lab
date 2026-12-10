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

inline constexpr uint32_t MAX_ACTIVE_RIPPLES = 512;

struct alignas(16) PreparedRippleEvent {
    glm::vec4 parameters;
    glm::vec4 factors;
};

static_assert(sizeof(PreparedRippleEvent) == 32);
static_assert(offsetof(PreparedRippleEvent, factors) == 16);

inline constexpr size_t RIPPLE_POOL_SIZE = MAX_ACTIVE_RIPPLES * sizeof(PreparedRippleEvent);