#include "Common.h"

void Application::createRefractionCache() {
    const char* resolutionEnv = std::getenv("UNIFY_REFRACTION_RESOLUTION");
    if (resolutionEnv) refractionResolution = std::clamp(static_cast<uint32_t>(std::strtoul(resolutionEnv, nullptr, 10)), 64u, 2048u);

    VkExtent2D extent = {refractionResolution, refractionResolution};

    refractionTexture = createStorageTexture(extent, 1, VK_IMAGE_VIEW_TYPE_2D_ARRAY);

    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.maxLod = 0.0f;

    if (vkCreateSampler(device->getDevice(), &samplerInfo, nullptr, &refractionTexture.sampler) != VK_SUCCESS) throw std::runtime_error("Failed to create refraction sampler!");

    std::cout << "Universal refraction cache: " << refractionResolution << " x " << refractionResolution << '\n';
}

void Application::destroyRefractionCache() {
    destroyTexture(refractionTexture);
}