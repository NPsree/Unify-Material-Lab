#pragma once

class SwapChain {
public:
    SwapChain(Device* device, VkSurfaceKHR surface, Window* window);

    VkSwapchainKHR getSwapchain() const { return swapChain; }
    VkFormat getImageFormat() const { return swapChainImageFormat; }
    VkExtent2D getExtent() const { return swapChainExtent; }
    VkRenderPass getRenderPass() const { return renderPass; }
    std::vector<VkFramebuffer>& getSwapChainFrameBuffers() { return swapChainFramebuffers; }

    void recreateSwapChain(Window* window, VkSurfaceKHR surface, Device* device);
    void createFramebuffers(Device* device);
    void cleanupSwapChain(Device* device);

private:
    VkSwapchainKHR swapChain;
    std::vector<VkImage> swapChainImages;
    VkFormat swapChainImageFormat;
    VkExtent2D swapChainExtent;
    std::vector<VkImageView> swapChainImageViews;
    std::vector<VkFramebuffer> swapChainFramebuffers;
    VkRenderPass renderPass;

    void createSwapchain(Device* device, VkSurfaceKHR surface, Window* window);
    VkExtent2D chooseSwapExtent(const VkSurfaceCapabilitiesKHR& capabilities, Window* window);
    void createImageViews(Device* device);
    void createRenderPass(Device* device);
};