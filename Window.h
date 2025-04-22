#pragma once

class Window {
public:
    Window(const char* title);
    ~Window();

    void setFramebufferResizeCallback(std::function<void(int, int)> callback);
    GLFWwindow* getWindow() const;

private:
    GLFWwindow* window;
    std::function<void(int, int)> resizeCallback;

    static void framebufferResizeCallback(GLFWwindow* window, int width, int height);
};