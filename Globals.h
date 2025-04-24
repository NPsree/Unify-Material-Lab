#pragma once

// GLOBALS
extern uint32_t WIDTH, HEIGHT;
extern const int MAX_FRAMES_IN_FLIGHT;

extern bool dragging;
extern bool vertexupdate;
extern double dragOffsetX, dragOffsetY;
extern const std::vector<const char*> validationLayers;
extern const std::vector<const char*> deviceExtensions;
extern std::vector<Vertex> vertices;
extern std::vector<uint16_t> indices;
extern const bool enableValidationLayers;
extern ElementManager EM;