#pragma once

class VulkanInstance {
public:
    VulkanInstance(bool headless = false);
    ~VulkanInstance();

    VkInstance getInstance() const { return instance; }
    VkDebugUtilsMessengerEXT getDebugMessenger() const { return debugMessenger; }

private:
    VkInstance instance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT debugMessenger = VK_NULL_HANDLE;
    void setupDebugMessenger();

    bool checkValidationLayerSupport();
    std::vector<const char*> getRequiredExtensions(bool headless) const;
};