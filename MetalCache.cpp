#include "Common.h"

void Application::createMetalCache() {
    const char* resolutionEnv = std::getenv("UNIFY_METAL_RESOLUTION");
    if (resolutionEnv) metalResolution = std::clamp(static_cast<uint32_t>(std::strtoul(resolutionEnv, nullptr, 10)), 64u, 4096u);

    metalLayerCount = std::max(1u, static_cast<uint32_t>(metalParameters.size()));

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(device->getPhysicalDevice(), &properties);

    if (metalLayerCount > properties.limits.maxImageArrayLayers) throw std::runtime_error("Insufficient metallic Fresnel texture layers!");

    VkExtent2D extent = {metalResolution, 1};

    metalTexture = createStorageTexture(extent, metalLayerCount, VK_IMAGE_VIEW_TYPE_2D_ARRAY);

    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.maxLod = 0.0f;

    if (vkCreateSampler(device->getDevice(), &samplerInfo, nullptr, &metalTexture.sampler) != VK_SUCCESS) throw std::runtime_error("Failed to create metallic Fresnel sampler!");

    std::cout << "Metal cache: " << metalLayerCount << " layers | " << metalResolution << " x 1\n";
}

void Application::destroyMetalCache() {
    destroyTexture(metalTexture);
    metalParameters.clear();
    metalLayerCount = 0;
}