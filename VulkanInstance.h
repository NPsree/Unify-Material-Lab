#pragma once

class VulkanInstance {
public:
    VulkanInstance();
    ~VulkanInstance();

    VkInstance getInstance() const { return instance; }
    VkDebugUtilsMessengerEXT getDebugMessenger() const { return debugMessenger; }

private:
    VkInstance instance;
    VkDebugUtilsMessengerEXT debugMessenger;
    bool enableValidationLayers;

    void setupDebugMessenger();

    bool checkValidationLayerSupport();
    std::vector<const char*> getRequiredExtensions() const;
};