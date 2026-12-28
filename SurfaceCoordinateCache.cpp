#include "Common.h"

void Application::createSurfaceCoordinateCache() {
    VkPhysicalDevice physicalDevice = device->getPhysicalDevice();

    VkPhysicalDeviceFeatures features{};
    vkGetPhysicalDeviceFeatures(physicalDevice, &features);

    VkFormatProperties format{};
    vkGetPhysicalDeviceFormatProperties(physicalDevice, VK_FORMAT_R16G16_SFLOAT, &format);

    constexpr VkFormatFeatureFlags required = VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;

    if (!features.shaderStorageImageExtendedFormats || (format.optimalTilingFeatures & required) != required) {
        std::cout << "Surface coordinate cache unavailable: RG16F unsupported\n";
        surfaceCoordinateCacheEnabled = false;
        return;
    }

    const char* resolutionEnv = std::getenv("UNIFY_SURFACE_COORDINATE_RESOLUTION");

    if (resolutionEnv) surfaceCoordinateResolution = std::clamp(static_cast<uint32_t>(std::strtoul(resolutionEnv, nullptr, 10)), 32u, 2048u);

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(physicalDevice, &properties);

    surfaceCoordinateResolution = std::min(surfaceCoordinateResolution, properties.limits.maxImageDimension2D);

    if (EM.count() == 0 || EM.count() > properties.limits.maxImageArrayLayers / surfaceCoordinateBanks) {
        throw std::runtime_error("Unsupported surface coordinate layer count!");
    }

    surfaceCoordinateLayerCount = static_cast<uint32_t>(EM.count()) * surfaceCoordinateBanks;

    VkExtent2D extent{surfaceCoordinateResolution, surfaceCoordinateResolution};

    surfaceCoordinateTexture = createStorageTexture(extent, surfaceCoordinateLayerCount, VK_IMAGE_VIEW_TYPE_2D_ARRAY, VK_FORMAT_R16G16_SFLOAT);

    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.maxLod = 0.0f;

    if (vkCreateSampler(device->getDevice(), &samplerInfo, nullptr, &surfaceCoordinateTexture.sampler) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create surface coordinate sampler!");
    }

    surfaceCoordinateParameters.resize(EM.count());
    surfaceCoordinateHistory.clear();
    surfaceCoordinatePending = false;

    uint64_t bytes = uint64_t(surfaceCoordinateResolution) * surfaceCoordinateResolution * surfaceCoordinateLayerCount * 4ull;

    std::cout << "Surface coordinate cache: " << surfaceCoordinateLayerCount << " layers | " << surfaceCoordinateResolution << " x " << surfaceCoordinateResolution << '\n';
    std::cout << "Surface coordinate texel storage: " << double(bytes) / 1048576.0 << " MiB\n";
}

void Application::destroySurfaceCoordinateCache() {
    vkDestroyDescriptorPool(device->getDevice(), surfaceCoordinateDescriptorPool, nullptr);

    surfaceCoordinateDescriptorPool = VK_NULL_HANDLE;
    surfaceCoordinateDescriptorSet = VK_NULL_HANDLE;

    destroyTexture(surfaceCoordinateTexture);

    surfaceCoordinateParameters.clear();
    surfaceCoordinateHistory.clear();

    surfaceCoordinateLayerCount = 0;
    surfaceCoordinatePending = false;
}

void Application::createSurfaceCoordinatePipeline() {
    VkDevice logicalDevice = device->getDevice();

    auto check = [](VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Vulkan surfaceCoordinate operation failed: " + std::to_string(result));
    };

    VkDescriptorSetLayoutBinding binding{};
    binding.binding = 1;
    binding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    binding.descriptorCount = 1;
    binding.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = 1;
    layoutInfo.pBindings = &binding;

    check(vkCreateDescriptorSetLayout(logicalDevice, &layoutInfo, nullptr, &surfaceCoordinateSetLayout));

    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    pushRange.offset = 0;
    pushRange.size = sizeof(SurfaceCoordinateParameters);

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts = &surfaceCoordinateSetLayout;
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges = &pushRange;

    check(vkCreatePipelineLayout(logicalDevice, &pipelineLayoutInfo, nullptr, &surfaceCoordinateLayout));

    std::ifstream file(UNIFY_SHADER_DIR "/surfaceCoordinates.spv", std::ios::ate | std::ios::binary);
    if (!file) throw std::runtime_error("Failed to open surfaceCoordinate.spv!");

    auto size = static_cast<std::streamsize>(file.tellg());
    if (size <= 0 || size % 4 != 0) throw std::runtime_error("Invalid surfaceCoordinate shader size!");

    std::vector<uint32_t> code(static_cast<size_t>(size) / sizeof(uint32_t));

    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(code.data()), size)) throw std::runtime_error("Failed to read surfaceCoordinate shader!");

    VkShaderModuleCreateInfo moduleInfo{};
    moduleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    moduleInfo.codeSize = static_cast<size_t>(size);
    moduleInfo.pCode = code.data();

    VkShaderModule module;
    check(vkCreateShaderModule(logicalDevice, &moduleInfo, nullptr, &module));

    VkComputePipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    pipelineInfo.layout = surfaceCoordinateLayout;
    pipelineInfo.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pipelineInfo.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    pipelineInfo.stage.module = module;
    pipelineInfo.stage.pName = "main";

    VkResult result = vkCreateComputePipelines(logicalDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &surfaceCoordinatePipeline);

    vkDestroyShaderModule(logicalDevice, module, nullptr);
    check(result);

    std::cout << "SurfaceCoordinate compute pipeline created\n";
}

void Application::destroySurfaceCoordinatePipeline() {
    VkDevice logicalDevice = device->getDevice();

    vkDestroyPipeline(logicalDevice, surfaceCoordinatePipeline, nullptr);
    vkDestroyPipelineLayout(logicalDevice, surfaceCoordinateLayout, nullptr);
    vkDestroyDescriptorSetLayout(logicalDevice, surfaceCoordinateSetLayout, nullptr);

    surfaceCoordinatePipeline = VK_NULL_HANDLE;
    surfaceCoordinateLayout = VK_NULL_HANDLE;
    surfaceCoordinateSetLayout = VK_NULL_HANDLE;
}

void Application::createSurfaceCoordinateDescriptors() {
    VkDevice logicalDevice = device->getDevice();

    VkDescriptorPoolSize poolSize{};
    poolSize.type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    poolSize.descriptorCount = 1;

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = 1;
    poolInfo.pPoolSizes = &poolSize;
    poolInfo.maxSets = 1;

    if (vkCreateDescriptorPool(logicalDevice, &poolInfo, nullptr, &surfaceCoordinateDescriptorPool) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create surface coordinate descriptor pool!");
    }

    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = surfaceCoordinateDescriptorPool;
    allocInfo.descriptorSetCount = 1;
    allocInfo.pSetLayouts = &surfaceCoordinateSetLayout;

    if (vkAllocateDescriptorSets(logicalDevice, &allocInfo, &surfaceCoordinateDescriptorSet) != VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate surface coordinate descriptor set!");
    }

    VkDescriptorImageInfo imageInfo{};
    imageInfo.imageView = surfaceCoordinateTexture.view;
    imageInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

    VkWriteDescriptorSet write{};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = surfaceCoordinateDescriptorSet;
    write.dstBinding = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    write.descriptorCount = 1;
    write.pImageInfo = &imageInfo;

    vkUpdateDescriptorSets(logicalDevice, 1, &write, 0, nullptr);
}

void Application::recordSurfaceCoordinateGeneration(VkCommandBuffer commandBuffer) {
    surfaceCoordinatePending = false;

    if (!surfaceCoordinateCacheEnabled) return;

    if (surfaceCoordinateParameters.size() * surfaceCoordinateBanks != surfaceCoordinateLayerCount) {
        throw std::runtime_error("Surface coordinate layer count mismatch!");
    }

    if (surfaceCoordinateParameters == surfaceCoordinateHistory) return;

    bool initial = surfaceCoordinateHistory.empty();

    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = surfaceCoordinateTexture.image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, surfaceCoordinateLayerCount};

    barrier.oldLayout = initial ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.srcAccessMask = initial ? 0 : VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;

    VkPipelineStageFlags readers = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
    VkPipelineStageFlags source = initial ? VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT : readers;

    vkCmdPipelineBarrier(commandBuffer, source, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, surfaceCoordinatePipeline);
    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, surfaceCoordinateLayout, 0, 1, &surfaceCoordinateDescriptorSet, 0, nullptr);

    uint32_t groups = (surfaceCoordinateResolution + 7u) / 8u;

    for (size_t i = 0; i < surfaceCoordinateParameters.size(); ++i) {
        const auto& params = surfaceCoordinateParameters[i];

        if (!initial && params == surfaceCoordinateHistory[i]) continue;
        if (anchorMatMaps) {
            for (auto& history : fieldHistory) history.at(i).valid = false;
        }
        vkCmdPushConstants(commandBuffer, surfaceCoordinateLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(SurfaceCoordinateParameters), &params);
        vkCmdDispatch(commandBuffer, groups, groups, surfaceCoordinateBanks);
    }

    barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, readers, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    surfaceCoordinatePending = true;
}

void Application::commitSurfaceCoordinateGeneration() {
    if (!surfaceCoordinatePending) return;

    surfaceCoordinateHistory = surfaceCoordinateParameters;
    surfaceCoordinatePending = false;
}
