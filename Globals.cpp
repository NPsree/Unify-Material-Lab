#include "Common.h"

uint32_t WIDTH = 1920;
uint32_t HEIGHT = 1080;

const int MAX_FRAMES_IN_FLIGHT = 2;

bool dragging = false;
bool vertexupdate = false;
double dragOffsetX = 0.0;
double dragOffsetY = 0.0;
const std::vector<const char*> validationLayers = {
    "VK_LAYER_KHRONOS_validation"
};

const std::vector<const char*> deviceExtensions = {
    VK_KHR_SWAPCHAIN_EXTENSION_NAME
};

std::vector<Vertex> vertices = {};

std::vector<uint16_t> indices = {};

ElementManager EM;

//std::vector<Vertex> vertices = {
//    {{-1.0f, -1.0f}, {0.541176f, 0.729411f, 0.698039f}},
//    {{1.0f, -1.0f}, {0.541176f, 0.729411f, 0.698039f}},
//    {{1.0f, -0.9f}, {0.541176f, 0.729411f, 0.698039f}},
//    {{-1.0f, -0.9f}, {0.541176f, 0.729411f, 0.698039f}},
//
//    {{-1.0f, -0.9f}, {0.929411f, 0.631372f, 0.941176f}},
//    {{1.0f, -0.9f}, {0.929411f, 0.631372f, 0.941176f}},
//    {{1.0f, 0.9f}, {0.929411f, 0.631372f, 0.941176f}},
//    {{-1.0f, 0.9f}, {0.929411f, 0.631372f, 0.941176f}},
//
//    {{-1.0f, 0.9f}, {0.541176f, 0.729411f, 0.698039f}},
//    {{1.0f, 0.9f}, {0.541176f, 0.729411f, 0.698039f}},
//    {{1.0f, 1.0f}, {0.541176f, 0.729411f, 0.698039f}},
//    {{-1.0f, 1.0f}, {0.541176f, 0.729411f, 0.698039f}}
//
//};
//
//std::vector<uint16_t> indices = {
//    0, 1, 2, 2, 3, 0, 4, 5, 6, 6, 7, 4, 8, 9, 10, 10, 11, 8
//};

#ifdef NDEBUG
const bool enableValidationLayers = false;
#else
const bool enableValidationLayers = true;
#endif