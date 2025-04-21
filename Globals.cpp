#include "Common.h"

uint32_t WIDTH = 1920;
uint32_t HEIGHT = 1080;

const int MAX_FRAMES_IN_FLIGHT = 2;

bool dragging = false;
double dragOffsetX = 0.0;
double dragOffsetY = 0.0;
const std::vector<const char*> validationLayers = {
    "VK_LAYER_KHRONOS_validation"
};

const std::vector<const char*> deviceExtensions = {
    VK_KHR_SWAPCHAIN_EXTENSION_NAME
};

std::vector<Vertex> vertices = {
    {{-1.0f, -1.0f}, {1.0f, 0.0f, 1.0f}},
    {{1.0f, -1.0f}, {0.0f, 1.0f, 0.0f}},
    {{1.0f, -0.9f}, {0.0f, 0.0f, 1.0f}},
    {{-1.0f, -0.9f}, {0.0f, 1.0f, 1.0f}},

    {{-1.0f, 0.9f}, {1.0f, 0.0f, 1.0f}},
    {{1.0f, 0.9f}, {0.0f, 1.0f, 0.0f}},
    {{1.0f, 1.0f}, {0.0f, 0.0f, 1.0f}},
    {{-1.0f, 1.0f}, {0.0f, 1.0f, 1.0f}}
};

const std::vector<uint16_t> indices = {
    0, 1, 2, 2, 3, 0, 4, 5, 6, 6, 7, 4
};