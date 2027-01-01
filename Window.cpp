# include "Common.h"

Window::Window(const char* title) {
#ifdef __APPLE__
    glfwInitVulkanLoader(vkGetInstanceProcAddr);
#endif

    if (!glfwInit()) {
        throw std::runtime_error("Failed to initialise GLFW!");
    }

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_TRUE);

#ifdef __APPLE__
    glfwWindowHint(GLFW_DECORATED, GLFW_TRUE);
    glfwWindowHint(GLFW_COCOA_RETINA_FRAMEBUFFER, GLFW_FALSE);

    window = glfwCreateWindow(960, 540, title, nullptr, nullptr);
#else
    glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
    window = glfwCreateWindow(1920, 1080, title, nullptr, nullptr);
#endif

    if (!window) {
        glfwTerminate();
        throw std::runtime_error("Failed to create window!");
    }

    glfwSetWindowUserPointer(window, this);
    glfwSetFramebufferSizeCallback(window, framebufferResizeCallback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetCursorPosCallback(window, cursor_position_callback);
}

Window::~Window() {
    glfwDestroyWindow(window);
    glfwTerminate();
}

void Window::setFramebufferResizeCallback(std::function<void(int, int)> callback) {
    resizeCallback = callback;
}

GLFWwindow* Window::getWindow() const {
    return window;
}

void Window::framebufferResizeCallback(GLFWwindow* window, int width, int height) {
    auto self = static_cast<Window*>(glfwGetWindowUserPointer(window));
    if (self->resizeCallback) {
        self->resizeCallback(width, height);
    }
}