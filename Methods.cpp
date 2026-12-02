#include "Common.h"

VkResult CreateDebugUtilsMessengerEXT(VkInstance instance, const VkDebugUtilsMessengerCreateInfoEXT* pCreateInfo, const VkAllocationCallbacks* pAllocator, VkDebugUtilsMessengerEXT* pDebugMessenger) {
    auto func = (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT");
    if (func != nullptr) {
        return func(instance, pCreateInfo, pAllocator, pDebugMessenger);
    }
    else {
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    }
}

void DestroyDebugUtilsMessengerEXT(VkInstance instance, VkDebugUtilsMessengerEXT debugMessenger, const VkAllocationCallbacks* pAllocator) {
    auto func = (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT");
    if (func != nullptr) {
        func(instance, debugMessenger, pAllocator);
    }
}

void mouse_button_callback(GLFWwindow* window, int button, int action, int mods) {
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        double mouseX, mouseY;
        glfwGetCursorPos(window, &mouseX, &mouseY);
        if (action == GLFW_PRESS) {
            dragging = true;
            dragOffsetX = mouseX;
            dragOffsetY = mouseY;
        }
        else if (action == GLFW_RELEASE) {
            dragging = false;
            int width, height;
            glfwGetWindowSize(window, &width, &height);
            if (width <= 0 || height <= 0)
                return;
            float x = (2.0 * mouseX / width) - 1.0;
            float y = (2.0 * mouseY / height) - 1.0;
            EM.click(EM.checkLocation(x, y));
        }
    }
}

void cursor_position_callback(GLFWwindow* window, double xpos, double ypos) {
    if (dragging) {
        int newX = static_cast<int>(xpos - dragOffsetX);
        int newY = static_cast<int>(ypos - dragOffsetY);
        int winX, winY;
        glfwGetWindowPos(window, &winX, &winY);
        glfwSetWindowPos(window, winX + newX, winY + newY);
    }
    else {
        int width, height;
        glfwGetWindowSize(window, &width, &height);
        if (width <= 0 || height <= 0)
            return;
        float x = (2.0 * xpos / width) - 1.0;
        float y = (2.0 * ypos / height) - 1.0;
        EM.setHover(EM.checkLocation(x, y));
    }
}
