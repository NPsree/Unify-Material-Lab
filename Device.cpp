#include "Common.h"

Device::Device(VkInstance instance, VkSurfaceKHR surface) {
	pickPhysicalDevice(instance, surface);
    createLogicalDevice(surface);
}

void Device::pickPhysicalDevice(VkInstance instance, VkSurfaceKHR surface) {
    uint32_t deviceCount = 0;
    vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);
    if (deviceCount == 0) {
        throw std::runtime_error("failed to find GPUs with Vulkan support!");
    }
    std::vector<VkPhysicalDevice> devices(deviceCount);
    vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());
    for (const auto& device : devices) {
        if (isDeviceSuitable(device, surface)) {
            physicalDevice = device;
            VkPhysicalDeviceProperties properties{};
            vkGetPhysicalDeviceProperties(physicalDevice, &properties);
            std::cout << "Selected GPU: " << properties.deviceName << '\n';
            break;
        }
    }

    if (physicalDevice == VK_NULL_HANDLE) {
        throw std::runtime_error("failed to find a suitable GPU!");
    }

}

void Device::createLogicalDevice(VkSurfaceKHR surface) {
    QueueFamilyIndices indices = findQueueFamilies(physicalDevice, surface);

    std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
    std::set<uint32_t> uniqueQueueFamilies = {indices.graphicsFamily.value()};
    if (surface != VK_NULL_HANDLE) {
        uniqueQueueFamilies.insert(indices.presentFamily.value());
    }

    float queuePriority = 1.0f;
    for (uint32_t queueFamily : uniqueQueueFamilies) {
        VkDeviceQueueCreateInfo queueCreateInfo{};
        queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queueCreateInfo.queueFamilyIndex = queueFamily;
        queueCreateInfo.queueCount = 1;
        queueCreateInfo.pQueuePriorities = &queuePriority;
        queueCreateInfos.push_back(queueCreateInfo);
    }

    VkPhysicalDeviceFeatures deviceFeatures{};
    VkPhysicalDeviceFeatures availableFeatures{};
    vkGetPhysicalDeviceFeatures(physicalDevice, &availableFeatures);
    deviceFeatures.shaderStorageImageExtendedFormats = availableFeatures.shaderStorageImageExtendedFormats;
    VkDeviceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    createInfo.queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size());
    createInfo.pQueueCreateInfos = queueCreateInfos.data();

    std::vector<const char*> extensions;
    if (surface != VK_NULL_HANDLE) extensions.assign(deviceExtensions.begin(), deviceExtensions.end());
    
    #ifdef UNIFY_VULKAN_PORTABILITY
        uint32_t portabilityExtensionCount = 0;
        vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &portabilityExtensionCount, nullptr);
        std::vector<VkExtensionProperties> portabilityExtensions(portabilityExtensionCount);
        vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &portabilityExtensionCount, portabilityExtensions.data());
        bool portabilitySubset = std::any_of(portabilityExtensions.begin(), portabilityExtensions.end(), [](const VkExtensionProperties& extension) {
            return std::strcmp(extension.extensionName, "VK_KHR_portability_subset") == 0;
        });
        if (portabilitySubset) {
            extensions.push_back("VK_KHR_portability_subset");
            std::cout << "Vulkan portability subset: ON\n";
        }
    #endif

    #ifdef UNIFY_SHADER_PROFILE
        VkPhysicalDeviceShaderClockFeaturesKHR supportedClock{};
        supportedClock.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_CLOCK_FEATURES_KHR;
        VkPhysicalDeviceFeatures2 supportedFeatures{};
        supportedFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        supportedFeatures.pNext = &supportedClock;
        vkGetPhysicalDeviceFeatures2(physicalDevice, &supportedFeatures);
        if (!supportedClock.shaderSubgroupClock || !supportedFeatures.features.fragmentStoresAndAtomics) {
            throw std::runtime_error("Shader profiling is unsupported on this GPU!");
        }
        VkPhysicalDeviceShaderClockFeaturesKHR enabledClock{};
        enabledClock.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_CLOCK_FEATURES_KHR;
        enabledClock.shaderSubgroupClock = VK_TRUE;
        deviceFeatures.fragmentStoresAndAtomics = VK_TRUE;
        createInfo.pNext = &enabledClock;
        extensions.push_back(VK_KHR_SHADER_CLOCK_EXTENSION_NAME);
        std::cout << "Shader clock profiling: ON\n";
    #endif

    // Pipeline Stats
    VkPhysicalDevicePipelineExecutablePropertiesFeaturesKHR executableFeatures{};
    executableFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_EXECUTABLE_PROPERTIES_FEATURES_KHR;
    const char* statsEnv = std::getenv("UNIFY_PIPELINE_STATS");
    if (statsEnv && std::strcmp(statsEnv, "1") == 0) {
        uint32_t extensionCount = 0;
        vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &extensionCount, nullptr);
        std::vector<VkExtensionProperties> availableExtensions(extensionCount);
        vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &extensionCount, availableExtensions.data());
        bool supported = std::any_of(availableExtensions.begin(), availableExtensions.end(), [](const VkExtensionProperties& extension) {
            return std::strcmp(extension.extensionName, VK_KHR_PIPELINE_EXECUTABLE_PROPERTIES_EXTENSION_NAME) == 0;
        });
        if (!supported) throw std::runtime_error("Pipeline executable extension unsupported!");
        VkPhysicalDeviceFeatures2 supportedFeatures{};
        supportedFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        supportedFeatures.pNext = &executableFeatures;
        vkGetPhysicalDeviceFeatures2(physicalDevice, &supportedFeatures);
        if (!executableFeatures.pipelineExecutableInfo) throw std::runtime_error("Pipeline executable capture unsupported!");
        executableFeatures.pNext = const_cast<void*>(createInfo.pNext);
        createInfo.pNext = &executableFeatures;
        extensions.push_back(VK_KHR_PIPELINE_EXECUTABLE_PROPERTIES_EXTENSION_NAME);
        pipelineStatsEnabled = true;
        std::cout << "Pipeline executable capture: ON\n";
    }

    // Device Information
    createInfo.pEnabledFeatures = &deviceFeatures;
    createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
    createInfo.ppEnabledExtensionNames = extensions.data();

    createInfo.enabledLayerCount = 0;
    createInfo.ppEnabledLayerNames = nullptr;    if (vkCreateDevice(physicalDevice, &createInfo, nullptr, &device) != VK_SUCCESS) {
        throw std::runtime_error("failed to create logical device!");
    }
    vkGetDeviceQueue(device, indices.graphicsFamily.value(), 0, &graphicsQueue);
    if (surface != VK_NULL_HANDLE) {
        vkGetDeviceQueue(device, indices.presentFamily.value(), 0, &presentQueue);
    }
    else {
        presentQueue = VK_NULL_HANDLE;
    }

}

bool Device::isDeviceSuitable(VkPhysicalDevice physicalDevice, VkSurfaceKHR surface) {
    QueueFamilyIndices indices = findQueueFamilies(physicalDevice, surface);
    if (surface == VK_NULL_HANDLE) {
        return indices.graphicsFamily.has_value();
    }
    bool extensionsSupported = checkDeviceExtensionSupport(physicalDevice);

    bool swapChainAdequate = false;
    if (extensionsSupported) {
        SwapChainSupportDetails swapChainSupport = querySwapChainSupport(physicalDevice, surface);
        swapChainAdequate = !swapChainSupport.formats.empty() && !swapChainSupport.presentModes.empty();
    }

    return indices.isComplete() && extensionsSupported && swapChainAdequate;
}

QueueFamilyIndices Device::findQueueFamilies(VkPhysicalDevice device, VkSurfaceKHR surface) {
    QueueFamilyIndices indices;

    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);

    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies.data());

    int i = 0;
    for (const auto& queueFamily : queueFamilies) {
        if (queueFamily.queueCount > 0 &&
            (queueFamily.queueFlags & VK_QUEUE_GRAPHICS_BIT)) {

            indices.graphicsFamily = i;

            if (surface == VK_NULL_HANDLE)
                return indices;
        }

        if (surface == VK_NULL_HANDLE) {
            i++;
            continue;
        }
        VkBool32 presentSupport = false;
        vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &presentSupport);

        if (presentSupport) {
            indices.presentFamily = i;
        }

        if (indices.isComplete()) {
            break;
        }

        i++;
    }

    return indices;
}

bool Device::checkDeviceExtensionSupport(VkPhysicalDevice device) {
    uint32_t extensionCount;
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, nullptr);

    std::vector<VkExtensionProperties> availableExtensions(extensionCount);
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, availableExtensions.data());

    std::set<std::string> requiredExtensions(deviceExtensions.begin(), deviceExtensions.end());

    for (const auto& extension : availableExtensions) {
        requiredExtensions.erase(extension.extensionName);
    }

    return requiredExtensions.empty();
}

SwapChainSupportDetails Device::querySwapChainSupport(VkPhysicalDevice device, VkSurfaceKHR surface) {
    SwapChainSupportDetails details;
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, surface, &details.capabilities);
    uint32_t formatCount;
    vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount, nullptr);

    if (formatCount != 0) {
        details.formats.resize(formatCount);
        vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount, details.formats.data());
    }

    uint32_t presentModeCount;
    vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModeCount, nullptr);

    if (presentModeCount != 0) {
        details.presentModes.resize(presentModeCount);
        vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModeCount, details.presentModes.data());
    }

    return details;
}

Device::~Device() {
    vkDestroyDevice(device, nullptr);
}