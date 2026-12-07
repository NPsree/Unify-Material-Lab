#pragma once

// GLOBALS
extern uint32_t WIDTH, HEIGHT;
inline constexpr int MAX_FRAMES_IN_FLIGHT = 2;

extern bool dragging;
extern double dragOffsetX, dragOffsetY;
extern const std::vector<const char*> validationLayers;
extern const std::vector<const char*> deviceExtensions;
extern const bool enableValidationLayers;
extern ElementManager EM;