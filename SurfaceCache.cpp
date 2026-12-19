#include "Common.h"

void Application::createSurfaceCache(const VkSpecializationInfo& specialization) {
    VkDevice logicalDevice = device->getDevice();
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(device->getPhysicalDevice(), &properties);
    const auto& limits = properties.limits;
    if (EM.count() == 0 || EM.count() > limits.maxImageArrayLayers || EM.count() > limits.maxComputeWorkGroupCount[2]) {
        throw std::runtime_error("Unsupported surface layer count!");
    }
    surfaceLayers = static_cast<uint32_t>(EM.count());

    VkFormatProperties format{};
    vkGetPhysicalDeviceFormatProperties(device->getPhysicalDevice(), VK_FORMAT_R16G16B16A16_SFLOAT, &format);
    const VkFormatFeatureFlags required = VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
    if ((format.optimalTilingFeatures & required) != required) throw std::runtime_error("Surface cache requires filterable RGBA16F storage images!");

    VkExtent2D extent{surfaceResolution, surfaceResolution};
    for (auto& texture : surfaceTextures) {
        texture = createStorageTexture(extent, surfaceLayers, VK_IMAGE_VIEW_TYPE_2D_ARRAY);

        VkSamplerCreateInfo samplerInfo{};
        samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        samplerInfo.magFilter = VK_FILTER_LINEAR;
        samplerInfo.minFilter = VK_FILTER_LINEAR;
        samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.maxLod = 0.0f;

        if (vkCreateSampler(device->getDevice(), &samplerInfo, nullptr, &texture.sampler) != VK_SUCCESS) throw std::runtime_error("Failed to create surface sampler!");
    }

    auto check = [](VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Failed to create surface compute pipeline!");
    };

    std::ifstream file(UNIFY_SHADER_DIR "/surface.spv", std::ios::ate | std::ios::binary);
    if (!file) throw std::runtime_error("Failed to open surface.spv!");

    auto size = static_cast<std::streamsize>(file.tellg());
    if (size <= 0 || size % 4 != 0) throw std::runtime_error("Invalid surface shader size!");

    std::vector<uint32_t> code(static_cast<size_t>(size) / sizeof(uint32_t));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(code.data()), size)) throw std::runtime_error("Failed to read surface shader!");

    VkShaderModuleCreateInfo moduleInfo{};
    moduleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    moduleInfo.codeSize = static_cast<size_t>(size);
    moduleInfo.pCode = code.data();

    VkShaderModule module;
    check(vkCreateShaderModule(logicalDevice, &moduleInfo, nullptr, &module));

    VkComputePipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    pipelineInfo.layout = pipeline->getPipelineLayout();
    pipelineInfo.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pipelineInfo.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    pipelineInfo.stage.module = module;
    pipelineInfo.stage.pName = "main";
    pipelineInfo.stage.pSpecializationInfo = &specialization;

    VkResult result = vkCreateComputePipelines(logicalDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &surfacePipeline);
    vkDestroyShaderModule(logicalDevice, module, nullptr);
    check(result);

    std::cout << "Surface cache: " << MAX_FRAMES_IN_FLIGHT << " x " << surfaceLayers << " layers | " << surfaceResolution << " x " << surfaceResolution << " | rebuilt every frame\n";
}

void Application::recordSurfaceGeneration(VkCommandBuffer commandBuffer) {
    if (EM.count() != surfaceLayers) throw std::runtime_error("Recreate the surface cache after changing the element count!");

    // This frame slot has completed. All texels are overwritten on every dispatch.
    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = surfaceTextures[currentFrame].image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, surfaceLayers};
    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.srcAccessMask = 0;
    barrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    VkDescriptorSet set = descriptorSets[currentFrame * backdropSlotsPerFrame];
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, surfacePipeline);
    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline->getPipelineLayout(), 0, 1, &set, 0, nullptr);
    uint32_t groups = (surfaceResolution + 7u) / 8u;
    vkCmdDispatch(commandBuffer, groups, groups, surfaceLayers);

    barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
}

void Application::destroySurfaceCache() {
    vkDestroyPipeline(device->getDevice(), surfacePipeline, nullptr);
    surfacePipeline = VK_NULL_HANDLE;
    for (auto& texture : surfaceTextures) destroyTexture(texture);
    surfaceLayers = 0;
}