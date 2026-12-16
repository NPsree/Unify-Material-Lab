#include "Common.h"

void Application::createElementDisturbanceCache() {
    elementDisturbanceInitialized.fill(false);
    elementDisturbanceParameters.clear();

    const char* resolution = std::getenv("UNIFY_ELEMENT_DISTURBANCE_RESOLUTION");

    if (resolution) elementDisturbanceResolution = static_cast<uint32_t>(std::clamp(std::strtoul(resolution, nullptr, 10), 64ul, 1024ul));

    elementDisturbanceLayerCount = std::max(1u, static_cast<uint32_t>(EM.count()));

    for (auto& history : elementDisturbanceHistory) history.assign(elementDisturbanceLayerCount, DisturbanceCacheState{});
    elementDisturbancesGenerated = 0;
    elementDisturbancesReused = 0;

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(device->getPhysicalDevice(), &properties);

    if (elementDisturbanceLayerCount > properties.limits.maxImageArrayLayers) throw std::runtime_error("Insufficient element disturbance texture layers!");

    VkExtent2D extent = {elementDisturbanceResolution, elementDisturbanceResolution};

    for (auto& texture : elementDisturbanceTextures) {
        texture = createStorageTexture(extent, elementDisturbanceLayerCount, VK_IMAGE_VIEW_TYPE_2D_ARRAY);

        VkSamplerCreateInfo samplerInfo{};
        samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        samplerInfo.magFilter = VK_FILTER_LINEAR;
        samplerInfo.minFilter = VK_FILTER_LINEAR;
        samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.maxLod = 0.0f;

        if (vkCreateSampler(device->getDevice(), &samplerInfo, nullptr, &texture.sampler) != VK_SUCCESS) throw std::runtime_error("Failed to create element disturbance sampler!");
    }

    std::cout << "Element disturbance cache: " << MAX_FRAMES_IN_FLIGHT << " x " << elementDisturbanceLayerCount << " layers | " << elementDisturbanceResolution << " x " << elementDisturbanceResolution << '\n';
}

void Application::destroyElementDisturbanceCache() {
    for (auto& texture : elementDisturbanceTextures) destroyTexture(texture);

    uint64_t total = elementDisturbancesGenerated + elementDisturbancesReused;
    double reuseRate = total > 0 ? 100.0 * static_cast<double>(elementDisturbancesReused) / total : 0.0;

    std::cout << "\n========== ELEMENT DISTURBANCE CACHE ==========\n";
    std::cout << "Fields generated: " << elementDisturbancesGenerated << '\n';
    std::cout << "Fields reused: " << elementDisturbancesReused << '\n';
    std::cout << "Cache reuse rate: " << reuseRate << "%\n";
    std::cout << "==========================================\n";

    elementDisturbanceLayerCount = 0;
}

void Application::createElementDisturbancePipeline() {
    VkDevice logicalDevice = device->getDevice();
    auto check = [](VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Vulkan elementDisturbance operation failed: " + std::to_string(result));
    };

    std::array<VkDescriptorSetLayoutBinding, 2> bindings{};

    bindings[0].binding = 0;
    bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    bindings[0].descriptorCount = 1;
    bindings[0].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    bindings[1].binding = 1;
    bindings[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    bindings[1].descriptorCount = 1;
    bindings[1].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = static_cast<uint32_t>(bindings.size());
    layoutInfo.pBindings = bindings.data();

    check(vkCreateDescriptorSetLayout(logicalDevice, &layoutInfo, nullptr, &elementDisturbanceSetLayout));

    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    pushRange.offset = 0;
    pushRange.size = sizeof(DisturbanceParameters);

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts = &elementDisturbanceSetLayout;
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges = &pushRange;

    check(vkCreatePipelineLayout(logicalDevice, &pipelineLayoutInfo, nullptr, &elementDisturbanceLayout));

    std::ifstream file(UNIFY_SHADER_DIR "/disturbance.spv", std::ios::ate | std::ios::binary);
    if (!file) throw std::runtime_error("Failed to open elementDisturbance.spv!");

    auto size = static_cast<std::streamsize>(file.tellg());
    if (size <= 0 || size % 4 != 0) throw std::runtime_error("Invalid elementDisturbance shader size!");

    std::vector<uint32_t> code(static_cast<size_t>(size) / sizeof(uint32_t));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(code.data()), size)) throw std::runtime_error("Failed to read elementDisturbance shader!");

    VkShaderModuleCreateInfo moduleInfo{};
    moduleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    moduleInfo.codeSize = static_cast<size_t>(size);
    moduleInfo.pCode = code.data();

    VkShaderModule module;
    check(vkCreateShaderModule(logicalDevice, &moduleInfo, nullptr, &module));

    VkComputePipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    pipelineInfo.layout = elementDisturbanceLayout;
    pipelineInfo.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pipelineInfo.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    pipelineInfo.stage.module = module;
    pipelineInfo.stage.pName = "main";

    VkResult result = vkCreateComputePipelines(logicalDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &elementDisturbancePipeline);
    vkDestroyShaderModule(logicalDevice, module, nullptr);
    check(result);

    std::cout << "Element disturbance compute pipeline created\n";
}

void Application::destroyElementDisturbancePipeline() {
    VkDevice logicalDevice = device->getDevice();

    vkDestroyPipeline(logicalDevice, elementDisturbancePipeline, nullptr);
    vkDestroyPipelineLayout(logicalDevice, elementDisturbanceLayout, nullptr);
    vkDestroyDescriptorSetLayout(logicalDevice, elementDisturbanceSetLayout, nullptr);

    elementDisturbancePipeline = VK_NULL_HANDLE;
    elementDisturbanceLayout = VK_NULL_HANDLE;
    elementDisturbanceSetLayout = VK_NULL_HANDLE;
}

void Application::createElementDisturbanceDescriptors() {
    VkDevice logicalDevice = device->getDevice();

    std::array<VkDescriptorPoolSize, 2> poolSizes{};

    poolSizes[0].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    poolSizes[0].descriptorCount = MAX_FRAMES_IN_FLIGHT;

    poolSizes[1].type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    poolSizes[1].descriptorCount = MAX_FRAMES_IN_FLIGHT;

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
    poolInfo.pPoolSizes = poolSizes.data();
    poolInfo.maxSets = MAX_FRAMES_IN_FLIGHT;

    if (vkCreateDescriptorPool(logicalDevice, &poolInfo, nullptr, &elementDisturbanceDescriptorPool) != VK_SUCCESS) throw std::runtime_error("Failed to create element disturbance descriptor pool!");

    std::array<VkDescriptorSetLayout, MAX_FRAMES_IN_FLIGHT> layouts;
    layouts.fill(elementDisturbanceSetLayout);

    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = elementDisturbanceDescriptorPool;
    allocInfo.descriptorSetCount = MAX_FRAMES_IN_FLIGHT;
    allocInfo.pSetLayouts = layouts.data();

    if (vkAllocateDescriptorSets(logicalDevice, &allocInfo, elementDisturbanceDescriptorSets.data()) != VK_SUCCESS) throw std::runtime_error("Failed to allocate element disturbance descriptor sets!");

    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        VkDescriptorBufferInfo bufferInfo{};
        bufferInfo.buffer = uniformBuffers[i];
        bufferInfo.offset = 0;
        bufferInfo.range = sizeof(FrameUniforms);

        VkDescriptorImageInfo imageInfo{};
        imageInfo.imageView = elementDisturbanceTextures[i].view;
        imageInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

        std::array<VkWriteDescriptorSet, 2> writes{};

        writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[0].dstSet = elementDisturbanceDescriptorSets[i];
        writes[0].dstBinding = 0;
        writes[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        writes[0].descriptorCount = 1;
        writes[0].pBufferInfo = &bufferInfo;

        writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[1].dstSet = elementDisturbanceDescriptorSets[i];
        writes[1].dstBinding = 1;
        writes[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        writes[1].descriptorCount = 1;
        writes[1].pImageInfo = &imageInfo;

        vkUpdateDescriptorSets(logicalDevice, static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);
    }

    std::cout << "Element disturbance descriptor sets: " << MAX_FRAMES_IN_FLIGHT << '\n';
}

void Application::destroyElementDisturbanceDescriptors() {
    vkDestroyDescriptorPool(device->getDevice(), elementDisturbanceDescriptorPool, nullptr);
    elementDisturbanceDescriptorPool = VK_NULL_HANDLE;
    elementDisturbanceDescriptorSets.fill(VK_NULL_HANDLE);
}

void Application::recordElementDisturbanceGeneration(VkCommandBuffer commandBuffer) {
    static const char* reuse = std::getenv("UNIFY_ELEMENT_DISTURBANCE_REUSE");
    static const bool reuseEnabled = !reuse || std::strcmp(reuse, "0") != 0;

    auto& history = elementDisturbanceHistory[currentFrame];
    std::vector<const DisturbanceParameters*> dirtyFields;

    for (const auto& params : elementDisturbanceParameters) {
        auto& cached = history.at(params.target.x);

        bool valid = cached.valid
            && cached.params.domain == params.domain
            && cached.params.geometry == params.geometry
            && cached.params.pattern == params.pattern
            && cached.params.target == params.target;

        if (valid && reuseEnabled) {
            elementDisturbancesReused++;
            continue;
        }

        dirtyFields.push_back(&params);
        cached = {params, true};
        elementDisturbancesGenerated++;
    }

    bool initialized = elementDisturbanceInitialized[currentFrame];

    if (dirtyFields.empty() && initialized) return;

    Texture& texture = elementDisturbanceTextures[currentFrame];

    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = texture.image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, elementDisturbanceLayerCount};

    // Prepare texture for compute writes
    barrier.oldLayout = initialized ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.srcAccessMask = initialized ? VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT : 0;
    barrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;

    VkPipelineStageFlags sourceStage = initialized ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;

    vkCmdPipelineBarrier(commandBuffer, sourceStage, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    // Generate dirty element disturbance noise fields
    if (!dirtyFields.empty()) {
        vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, elementDisturbancePipeline);
        vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, elementDisturbanceLayout, 0, 1, &elementDisturbanceDescriptorSets[currentFrame], 0, nullptr);

        uint32_t groups = (elementDisturbanceResolution + 7u) / 8u;

        VkMemoryBarrier writeBarrier{};
        writeBarrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        writeBarrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        writeBarrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;

        for (size_t i = 0; i < dirtyFields.size(); i++) {
            if (i > 0) vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &writeBarrier, 0, nullptr, 0, nullptr);

            vkCmdPushConstants(commandBuffer, elementDisturbanceLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(DisturbanceParameters), dirtyFields[i]);
            vkCmdDispatch(commandBuffer, groups, groups, 1);
        }
    }

    // Make generated fields available to consumers
    barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    elementDisturbanceInitialized[currentFrame] = true;
}
