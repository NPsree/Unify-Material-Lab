#include "Common.h"

void Application::createFieldCache() {
    fieldLayerCount = std::max(1u, static_cast<uint32_t>(EM.count()));

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(device->getPhysicalDevice(), &properties);

    if (fieldLayerCount > properties.limits.maxImageArrayLayers) throw std::runtime_error("Insufficient field texture layers!");

    VkExtent2D extent = {fieldResolution, fieldResolution};

    for (auto& texture : fieldTextures) {
        texture = createStorageTexture(extent, fieldLayerCount, VK_IMAGE_VIEW_TYPE_2D_ARRAY);

        VkSamplerCreateInfo samplerInfo{};
        samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        samplerInfo.magFilter = VK_FILTER_LINEAR;
        samplerInfo.minFilter = VK_FILTER_LINEAR;
        samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.maxLod = 0.0f;

        if (vkCreateSampler(device->getDevice(), &samplerInfo, nullptr, &texture.sampler) != VK_SUCCESS) throw std::runtime_error("Failed to create field sampler!");
    }

    std::cout << "Field cache: " << MAX_FRAMES_IN_FLIGHT << " x " << fieldLayerCount << " layers | " << fieldResolution << " x " << fieldResolution << '\n';
}

void Application::destroyFieldCache() {
    for (auto& texture : fieldTextures) destroyTexture(texture);

    fieldLayerCount = 0;
}