#include "Common.h"

void Application::createSpatialShapeCache() {
    const char* resolutionEnv = std::getenv("UNIFY_SPATIAL_SHAPE_RESOLUTION");
    if (resolutionEnv) spatialShapeResolution = std::clamp(static_cast<uint32_t>(std::strtoul(resolutionEnv, nullptr, 10)), 64u, 2048u);

    spatialShapeParameters.clear();

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(device->getPhysicalDevice(), &properties);

    spatialShapeResolution = std::min(spatialShapeResolution, properties.limits.maxImageDimension2D);

    constexpr uint64_t memoryBudget = 64ull * 1024ull * 1024ull;
    uint64_t layerBytes = uint64_t(spatialShapeResolution) * spatialShapeResolution * 8ull;
    uint32_t maxLayers = std::min(properties.limits.maxImageArrayLayers, static_cast<uint32_t>(memoryBudget / layerBytes));

    VkExtent2D swapExtent = swapChain->getExtent();
    glm::vec2 resolution(swapExtent.width, swapExtent.height);

    for (size_t i = 0; i < EM.count(); i++) {
        ElementGPU data = EM.gpuData(i);

        for (uint32_t opened = 0; opened < 2; opened++) {
            data.opened = opened;

            PreparedGeometry G = prepareGeometry(data, resolution);

            if (!std::isfinite(G.exponents.x) || !std::isfinite(G.exponents.y)) continue;
            if (G.exponents.x < 1.0f || G.exponents.y < 1.0f) continue;
            if (G.exponents.x > 1024.0f || G.exponents.y > 1024.0f) continue;
            
            if (G.exponents.x != std::floor(G.exponents.x) || G.exponents.y != std::floor(G.exponents.y)) continue;
            glm::uvec2 n(G.exponents);

            auto existing = std::find_if(spatialShapeParameters.begin(), spatialShapeParameters.end(), [&](const SpatialShapeParameters& P) {
                return P.info.y == n.x && P.info.z == n.y;
            });

            if (existing != spatialShapeParameters.end()) continue;
            if (spatialShapeParameters.size() >= maxLayers) continue;

            uint32_t layer = static_cast<uint32_t>(spatialShapeParameters.size());

            SpatialShapeParameters params{};
            params.info = glm::uvec4(layer, n.x, n.y, 0u);
            params.domain = glm::vec4(std::pow(4.0f, 1.0f / float(n.x)), std::pow(4.0f, 1.0f / float(n.y)), 0.0f, 0.0f);

            spatialShapeParameters.push_back(params);

            std::cout << "Shape layer " << layer << " | Exponents: " << n.x << ", " << n.y << " | Domain: " << params.domain.x << ", " << params.domain.y << '\n';
        }
    }

    spatialShapeLayerCount = std::max(1u, static_cast<uint32_t>(spatialShapeParameters.size()));

    VkExtent2D extent = {spatialShapeResolution, spatialShapeResolution};

    spatialShapeTexture = createStorageTexture(extent, spatialShapeLayerCount, VK_IMAGE_VIEW_TYPE_2D_ARRAY);

    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.maxLod = 0.0f;

    if (vkCreateSampler(device->getDevice(), &samplerInfo, nullptr, &spatialShapeTexture.sampler) != VK_SUCCESS) throw std::runtime_error("Failed to create spatial shape sampler!");

    std::cout << "Spatial shape cache: " << spatialShapeLayerCount << " layers | " << spatialShapeResolution << " x " << spatialShapeResolution << '\n';
    std::cout << "Spatial shape texel storage: " << double(layerBytes * spatialShapeLayerCount) / 1048576.0 << " MiB\n";
}

void Application::destroySpatialShapeCache() {
    destroyTexture(spatialShapeTexture);
    spatialShapeParameters.clear();
    spatialShapeLayerCount = 0;
}

void Application::createSpatialShapePipeline() {
    VkDevice logicalDevice = device->getDevice();

    auto check = [](VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Vulkan spatialShape operation failed: " + std::to_string(result));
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

    check(vkCreateDescriptorSetLayout(logicalDevice, &layoutInfo, nullptr, &spatialShapeSetLayout));

    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    pushRange.offset = 0;
    pushRange.size = sizeof(SpatialShapeParameters);

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts = &spatialShapeSetLayout;
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges = &pushRange;

    check(vkCreatePipelineLayout(logicalDevice, &pipelineLayoutInfo, nullptr, &spatialShapeLayout));

    std::ifstream file(UNIFY_SHADER_DIR "/spatialShape.spv", std::ios::ate | std::ios::binary);
    if (!file) throw std::runtime_error("Failed to open spatialShape.spv!");

    auto size = static_cast<std::streamsize>(file.tellg());
    if (size <= 0 || size % 4 != 0) throw std::runtime_error("Invalid spatialShape shader size!");

    std::vector<uint32_t> code(static_cast<size_t>(size) / sizeof(uint32_t));

    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(code.data()), size)) throw std::runtime_error("Failed to read spatialShape shader!");

    VkShaderModuleCreateInfo moduleInfo{};
    moduleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    moduleInfo.codeSize = static_cast<size_t>(size);
    moduleInfo.pCode = code.data();

    VkShaderModule module;
    check(vkCreateShaderModule(logicalDevice, &moduleInfo, nullptr, &module));

    VkComputePipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    pipelineInfo.layout = spatialShapeLayout;
    pipelineInfo.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pipelineInfo.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    pipelineInfo.stage.module = module;
    pipelineInfo.stage.pName = "main";

    VkResult result = vkCreateComputePipelines(logicalDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &spatialShapePipeline);

    vkDestroyShaderModule(logicalDevice, module, nullptr);
    check(result);

    std::cout << "SpatialShape compute pipeline created\n";
}

void Application::destroySpatialShapePipeline() {
    VkDevice logicalDevice = device->getDevice();

    vkDestroyPipeline(logicalDevice, spatialShapePipeline, nullptr);
    vkDestroyPipelineLayout(logicalDevice, spatialShapeLayout, nullptr);
    vkDestroyDescriptorSetLayout(logicalDevice, spatialShapeSetLayout, nullptr);

    spatialShapePipeline = VK_NULL_HANDLE;
    spatialShapeLayout = VK_NULL_HANDLE;
    spatialShapeSetLayout = VK_NULL_HANDLE;
}

void Application::generateSpatialShapeCache() {
    VkDevice logicalDevice = device->getDevice();

    auto check = [](VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("SpatialShape cache generation failed: " + std::to_string(result));
    };

    VkDescriptorPoolSize poolSize{};
    poolSize.type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    poolSize.descriptorCount = 1;

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = 1;
    poolInfo.pPoolSizes = &poolSize;
    poolInfo.maxSets = 1;

    VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
    check(vkCreateDescriptorPool(logicalDevice, &poolInfo, nullptr, &descriptorPool));

    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = descriptorPool;
    allocInfo.descriptorSetCount = 1;
    allocInfo.pSetLayouts = &spatialShapeSetLayout;

    VkDescriptorSet descriptorSet;
    check(vkAllocateDescriptorSets(logicalDevice, &allocInfo, &descriptorSet));

    VkDescriptorImageInfo imageInfo{};
    imageInfo.imageView = spatialShapeTexture.view;
    imageInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

    VkWriteDescriptorSet write{};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = descriptorSet;
    write.dstBinding = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    write.descriptorCount = 1;
    write.pImageInfo = &imageInfo;

    vkUpdateDescriptorSets(logicalDevice, 1, &write, 0, nullptr);

    VkCommandBufferAllocateInfo commandInfo{};
    commandInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    commandInfo.commandPool = commandPool;
    commandInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    commandInfo.commandBufferCount = 1;

    VkCommandBuffer cmd;
    check(vkAllocateCommandBuffers(logicalDevice, &commandInfo, &cmd));

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    check(vkBeginCommandBuffer(cmd, &beginInfo));

    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = spatialShapeTexture.image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, spatialShapeLayerCount};

    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.srcAccessMask = 0;
    barrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;

    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, spatialShapePipeline);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, spatialShapeLayout, 0, 1, &descriptorSet, 0, nullptr);

    uint32_t groups = (spatialShapeResolution + 7u) / 8u;
    for (size_t i = 0; i < spatialShapeParameters.size(); i++) {
        const SpatialShapeParameters& params = spatialShapeParameters[i];
        vkCmdPushConstants(cmd, spatialShapeLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(SpatialShapeParameters), &params);
        vkCmdDispatch(cmd, groups, groups, 1);

        if (i + 1 < spatialShapeParameters.size()) {
            VkMemoryBarrier writeBarrier{};
            writeBarrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
            writeBarrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
            writeBarrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
            vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &writeBarrier, 0, nullptr, 0, nullptr);
        }
    }

    barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    check(vkEndCommandBuffer(cmd));

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &cmd;

    check(vkQueueSubmit(device->getGraphicsQueue(), 1, &submitInfo, VK_NULL_HANDLE));
    check(vkQueueWaitIdle(device->getGraphicsQueue()));

    vkFreeCommandBuffers(logicalDevice, commandPool, 1, &cmd);
    vkDestroyDescriptorPool(logicalDevice, descriptorPool, nullptr);

    std::cout << "Universal spatialShape LUT generated\n";
}
