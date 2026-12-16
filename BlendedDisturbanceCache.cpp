#include "Common.h"

void Application::createBlendedDisturbanceCache() {
    blendedDisturbanceInitialized.fill(false);
    blendedDisturbanceParameters.clear();

    const char* resolution = std::getenv("UNIFY_BLENDED_DISTURBANCE_RESOLUTION");

    if (resolution) blendedDisturbanceResolution = static_cast<uint32_t>(std::clamp(std::strtoul(resolution, nullptr, 10), 64ul, 1024ul));

    blendedDisturbanceLayerCount = std::max(1u, static_cast<uint32_t>(EM.count()) * 2u);
    for (auto& history : blendedDisturbanceHistory) history.assign(EM.count(), BlendedDisturbanceCacheState{});
    blendedDisturbancesGenerated = 0;
    blendedDisturbancesReused = 0;

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(device->getPhysicalDevice(), &properties);

    if (blendedDisturbanceLayerCount > properties.limits.maxImageArrayLayers) throw std::runtime_error("Insufficient blended disturbance texture layers!");

    VkExtent2D extent = {blendedDisturbanceResolution, blendedDisturbanceResolution};

    for (auto& texture : blendedDisturbanceTextures) {
        texture = createStorageTexture(extent, blendedDisturbanceLayerCount, VK_IMAGE_VIEW_TYPE_2D_ARRAY);

        VkSamplerCreateInfo samplerInfo{};
        samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        samplerInfo.magFilter = VK_FILTER_LINEAR;
        samplerInfo.minFilter = VK_FILTER_LINEAR;
        samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.maxLod = 0.0f;

        if (vkCreateSampler(device->getDevice(), &samplerInfo, nullptr, &texture.sampler) != VK_SUCCESS) throw std::runtime_error("Failed to create blended disturbance sampler!");
    }

    std::cout << "Blended disturbance cache: " << MAX_FRAMES_IN_FLIGHT << " x " << blendedDisturbanceLayerCount << " layers | " << blendedDisturbanceResolution << " x " << blendedDisturbanceResolution << '\n';
}

void Application::destroyBlendedDisturbanceCache() {
    for (auto& texture : blendedDisturbanceTextures) destroyTexture(texture);

    uint64_t total = blendedDisturbancesGenerated + blendedDisturbancesReused;
    double reuseRate = total > 0 ? 100.0 * static_cast<double>(blendedDisturbancesReused) / total : 0.0;

    std::cout << "\n========== BLENDED DISTURBANCE CACHE ==========\n";
    std::cout << "Fields generated: " << blendedDisturbancesGenerated << '\n';
    std::cout << "Fields reused: " << blendedDisturbancesReused << '\n';
    std::cout << "Cache reuse rate: " << reuseRate << "%\n";
    std::cout << "==========================================\n";

    blendedDisturbanceLayerCount = 0;
}

void Application::createBlendedDisturbancePipeline() {
    VkDevice logicalDevice = device->getDevice();
    auto check = [](VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Vulkan blendedDisturbance operation failed: " + std::to_string(result));
    };

    std::array<VkDescriptorSetLayoutBinding, 4> bindings{};

    bindings[0].binding = 0;
    bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    bindings[0].descriptorCount = 1;
    bindings[0].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    bindings[1].binding = 1;
    bindings[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    bindings[1].descriptorCount = 1;
    bindings[1].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    bindings[2].binding = 2;
    bindings[2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    bindings[2].descriptorCount = 1;
    bindings[2].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    bindings[3] = bindings[2];
    bindings[3].binding = 3;

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = static_cast<uint32_t>(bindings.size());
    layoutInfo.pBindings = bindings.data();

    check(vkCreateDescriptorSetLayout(logicalDevice, &layoutInfo, nullptr, &blendedDisturbanceSetLayout));

    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    pushRange.offset = 0;
    pushRange.size = sizeof(BlendedDisturbanceParameters);

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts = &blendedDisturbanceSetLayout;
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges = &pushRange;

    check(vkCreatePipelineLayout(logicalDevice, &pipelineLayoutInfo, nullptr, &blendedDisturbanceLayout));

    std::ifstream file(UNIFY_SHADER_DIR "/blendedDisturbance.spv", std::ios::ate | std::ios::binary);
    if (!file) throw std::runtime_error("Failed to open blendedDisturbance.spv!");

    auto size = static_cast<std::streamsize>(file.tellg());
    if (size <= 0 || size % 4 != 0) throw std::runtime_error("Invalid blendedDisturbance shader size!");

    std::vector<uint32_t> code(static_cast<size_t>(size) / sizeof(uint32_t));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(code.data()), size)) throw std::runtime_error("Failed to read blendedDisturbance shader!");

    VkShaderModuleCreateInfo moduleInfo{};
    moduleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    moduleInfo.codeSize = static_cast<size_t>(size);
    moduleInfo.pCode = code.data();

    VkShaderModule module;
    check(vkCreateShaderModule(logicalDevice, &moduleInfo, nullptr, &module));

    VkComputePipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    pipelineInfo.layout = blendedDisturbanceLayout;
    pipelineInfo.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pipelineInfo.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    pipelineInfo.stage.module = module;
    pipelineInfo.stage.pName = "main";

    VkResult result = vkCreateComputePipelines(logicalDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &blendedDisturbancePipeline);
    vkDestroyShaderModule(logicalDevice, module, nullptr);
    check(result);

    std::cout << "Blended disturbance compute pipeline created\n";
}

void Application::destroyBlendedDisturbancePipeline() {
    VkDevice logicalDevice = device->getDevice();

    vkDestroyPipeline(logicalDevice, blendedDisturbancePipeline, nullptr);
    vkDestroyPipelineLayout(logicalDevice, blendedDisturbanceLayout, nullptr);
    vkDestroyDescriptorSetLayout(logicalDevice, blendedDisturbanceSetLayout, nullptr);

    blendedDisturbancePipeline = VK_NULL_HANDLE;
    blendedDisturbanceLayout = VK_NULL_HANDLE;
    blendedDisturbanceSetLayout = VK_NULL_HANDLE;
}

void Application::createBlendedDisturbanceDescriptors() {
    VkDevice logicalDevice = device->getDevice();

    std::array<VkDescriptorPoolSize, 3> poolSizes{};

    poolSizes[0].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    poolSizes[0].descriptorCount = MAX_FRAMES_IN_FLIGHT;

    poolSizes[1].type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    poolSizes[1].descriptorCount = MAX_FRAMES_IN_FLIGHT;

    poolSizes[2].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    poolSizes[2].descriptorCount = MAX_FRAMES_IN_FLIGHT * 2;

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
    poolInfo.pPoolSizes = poolSizes.data();
    poolInfo.maxSets = MAX_FRAMES_IN_FLIGHT;

    if (vkCreateDescriptorPool(logicalDevice, &poolInfo, nullptr, &blendedDisturbanceDescriptorPool) != VK_SUCCESS) throw std::runtime_error("Failed to create element disturbance descriptor pool!");

    std::array<VkDescriptorSetLayout, MAX_FRAMES_IN_FLIGHT> layouts;
    layouts.fill(blendedDisturbanceSetLayout);

    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = blendedDisturbanceDescriptorPool;
    allocInfo.descriptorSetCount = MAX_FRAMES_IN_FLIGHT;
    allocInfo.pSetLayouts = layouts.data();

    if (vkAllocateDescriptorSets(logicalDevice, &allocInfo, blendedDisturbanceDescriptorSets.data()) != VK_SUCCESS) throw std::runtime_error("Failed to allocate element disturbance descriptor sets!");

    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        VkDescriptorBufferInfo bufferInfo{};
        bufferInfo.buffer = uniformBuffers[i];
        bufferInfo.offset = 0;
        bufferInfo.range = sizeof(FrameUniforms);

        VkDescriptorImageInfo imageInfo{};
        imageInfo.imageView = blendedDisturbanceTextures[i].view;
        imageInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

        VkDescriptorImageInfo fieldInfo{};
        fieldInfo.imageView = fieldTextures[i].view;
        fieldInfo.sampler = fieldTextures[i].sampler;
        fieldInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

        VkDescriptorImageInfo disturbanceInfo{};
        disturbanceInfo.imageView = materialDisturbanceTextures[i].view;
        disturbanceInfo.sampler = materialDisturbanceTextures[i].sampler;
        disturbanceInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

        std::array<VkWriteDescriptorSet, 4> writes{};

        writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[0].dstSet = blendedDisturbanceDescriptorSets[i];
        writes[0].dstBinding = 0;
        writes[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        writes[0].descriptorCount = 1;
        writes[0].pBufferInfo = &bufferInfo;

        writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[1].dstSet = blendedDisturbanceDescriptorSets[i];
        writes[1].dstBinding = 1;
        writes[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        writes[1].descriptorCount = 1;
        writes[1].pImageInfo = &imageInfo;

        writes[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[2].dstSet = blendedDisturbanceDescriptorSets[i];
        writes[2].dstBinding = 2;
        writes[2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        writes[2].descriptorCount = 1;
        writes[2].pImageInfo = &fieldInfo;

        writes[3] = writes[2];
        writes[3].dstBinding = 3;
        writes[3].pImageInfo = &disturbanceInfo;

        vkUpdateDescriptorSets(logicalDevice, static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);
    }

    std::cout << "Element disturbance descriptor sets: " << MAX_FRAMES_IN_FLIGHT << '\n';
}

void Application::destroyBlendedDisturbanceDescriptors() {
    vkDestroyDescriptorPool(device->getDevice(), blendedDisturbanceDescriptorPool, nullptr);
    blendedDisturbanceDescriptorPool = VK_NULL_HANDLE;
    blendedDisturbanceDescriptorSets.fill(VK_NULL_HANDLE);
}

void Application::recordBlendedDisturbanceGeneration(VkCommandBuffer commandBuffer) {
    static const char* reuse = std::getenv("UNIFY_BLENDED_DISTURBANCE_REUSE");
    static const bool reuseEnabled = !reuse || std::strcmp(reuse, "0") != 0;

    auto& history = blendedDisturbanceHistory[currentFrame];

    const auto& fields = fieldHistory[currentFrame];
    const auto& disturbances = materialDisturbanceHistory[currentFrame];

    std::vector<const BlendedDisturbanceParameters*> dirtyFields;

    // Dependency tracking
    for (const auto& params : blendedDisturbanceParameters) {
        uint32_t elementID = params.target.x;
        uint32_t baseLayer = elementID * 2u;
        uint32_t patchLayer = baseLayer + 1u;

        bool mixedMaterials = params.target.y != 0u;
        bool activeA = (params.target.z & 1u) != 0u;
        bool activeB = (params.target.z & 2u) != 0u;

        if (mixedMaterials && !fields.at(elementID).valid) throw std::runtime_error("Missing MatMap field dependency!");
        if (activeA && !disturbances.at(baseLayer).valid) throw std::runtime_error("Missing base disturbance dependency!");
        if (activeB && !disturbances.at(patchLayer).valid) throw std::runtime_error("Missing patch disturbance dependency!");

        uint64_t fieldRevision = mixedMaterials ? fields.at(elementID).revision : 0u;
        uint64_t baseRevision = activeA ? disturbances.at(baseLayer).revision : 0u;
        uint64_t patchRevision = activeB ? disturbances.at(patchLayer).revision : 0u;

        auto& cached = history.at(elementID);

        bool valid = cached.valid
            && cached.params.target == params.target
            && cached.params.coefficients == params.coefficients
            && cached.params.emboss == params.emboss
            && cached.params.boundary == params.boundary
            && cached.fieldRevision == fieldRevision
            && cached.baseRevision == baseRevision
            && cached.patchRevision == patchRevision;

        if (valid && reuseEnabled) {
            blendedDisturbancesReused++;
            continue;
        }

        dirtyFields.push_back(&params);

        cached = {params, fieldRevision, baseRevision, patchRevision, true};

        blendedDisturbancesGenerated++;
    }

    bool initialized = blendedDisturbanceInitialized[currentFrame];

    if (dirtyFields.empty() && initialized) return;

    Texture& texture = blendedDisturbanceTextures[currentFrame];

    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = texture.image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, blendedDisturbanceLayerCount};

    // Prepare output texture
    barrier.oldLayout = initialized ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.srcAccessMask = initialized ? VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT : 0;
    barrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;

    VkPipelineStageFlags sourceStage = initialized ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;

    vkCmdPipelineBarrier(commandBuffer, sourceStage, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    // Generate dirty blended disturbances
    if (!dirtyFields.empty()) {
        vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, blendedDisturbancePipeline);
        vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, blendedDisturbanceLayout, 0, 1, &blendedDisturbanceDescriptorSets[currentFrame], 0, nullptr);

        uint32_t groups = (blendedDisturbanceResolution + 7u) / 8u;

        VkMemoryBarrier writeBarrier{};
        writeBarrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        writeBarrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        writeBarrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;

        for (size_t i = 0; i < dirtyFields.size(); i++) {
            if (i > 0) vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &writeBarrier, 0, nullptr, 0, nullptr);

            vkCmdPushConstants(commandBuffer, blendedDisturbanceLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(BlendedDisturbanceParameters), dirtyFields[i]);

            vkCmdDispatch(commandBuffer, groups, groups, 1);
        }
    }

    // Make blended results available to consumers
    barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    blendedDisturbanceInitialized[currentFrame] = true;
}
