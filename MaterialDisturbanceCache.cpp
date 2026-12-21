#include "Common.h"

namespace {
    const char* const temporalEnv = std::getenv("UNIFY_TEMPORAL_MARBLE");
    const bool temporalMarble = temporalEnv && std::strcmp(temporalEnv, "1") == 0;
    const bool latticeMarble = temporalEnv && std::strcmp(temporalEnv, "2") == 0;
}

void Application::createMaterialDisturbanceCache() {
    materialDisturbanceInitialized.fill(false);
    materialDisturbanceParameters.clear();

    const char* resolution = std::getenv("UNIFY_MATERIAL_DISTURBANCE_RESOLUTION");

    if (resolution) materialDisturbanceResolution = static_cast<uint32_t>(std::clamp(std::strtoul(resolution, nullptr, 10), 64ul, 1024ul));

    materialDisturbanceLayerCount = std::max(1u, static_cast<uint32_t>(EM.count()) * 2u);
    for (auto& history : materialDisturbanceHistory) history.assign(materialDisturbanceLayerCount, DisturbanceCacheState{});
    if (temporalMarble) materialDisturbanceLayerCount *= 5u;
    std::cout << "Temporal marble cache: " << (latticeMarble ? "Lattice" : temporalMarble ? "Spatial" : "OFF") << '\n';
    materialDisturbancesGenerated = 0;
    materialDisturbancesReused = 0;

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(device->getPhysicalDevice(), &properties);

    if (materialDisturbanceLayerCount > properties.limits.maxImageArrayLayers) throw std::runtime_error("Insufficient material disturbance texture layers!");
    if (latticeMarble) {
        VkDeviceSize bytes = materialDisturbanceLayerCount * marbleFieldBytes;
        if (bytes > properties.limits.maxStorageBufferRange) throw std::runtime_error("Marble lattice exceeds storage buffer range!");
        marblePairs.resize(materialDisturbanceLayerCount);
        for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
            createBuffer(bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, marbleBuffers[i], marbleMemory[i]);
            if (vkMapMemory(device->getDevice(), marbleMemory[i], 0, bytes, 0, &marbleMapped[i]) != VK_SUCCESS) {
                throw std::runtime_error("Failed to map marble lattice!");
            }
        }
        std::cout << "Marble lattice: " << MAX_FRAMES_IN_FLIGHT << " x " << bytes << " bytes\n";
    }

    VkExtent2D extent = {materialDisturbanceResolution, materialDisturbanceResolution};

    for (auto& texture : materialDisturbanceTextures) {
        texture = createStorageTexture(extent, materialDisturbanceLayerCount, VK_IMAGE_VIEW_TYPE_2D_ARRAY);

        VkSamplerCreateInfo samplerInfo{};
        samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        samplerInfo.magFilter = VK_FILTER_LINEAR;
        samplerInfo.minFilter = VK_FILTER_LINEAR;
        samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.maxLod = 0.0f;

        if (vkCreateSampler(device->getDevice(), &samplerInfo, nullptr, &texture.sampler) != VK_SUCCESS) throw std::runtime_error("Failed to create material disturbance sampler!");
    }

    std::cout << "Material disturbance cache: " << MAX_FRAMES_IN_FLIGHT << " x " << materialDisturbanceLayerCount << " layers | " << materialDisturbanceResolution << " x " << materialDisturbanceResolution << '\n';
}

void Application::destroyMaterialDisturbanceCache() {
    if (latticeMarble) {
        VkDevice logicalDevice = device->getDevice();
        for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
            vkUnmapMemory(logicalDevice, marbleMemory[i]);
            vkDestroyBuffer(logicalDevice, marbleBuffers[i], nullptr);
            vkFreeMemory(logicalDevice, marbleMemory[i], nullptr);
            marbleBuffers[i] = VK_NULL_HANDLE;
            marbleMemory[i] = VK_NULL_HANDLE;
            marbleMapped[i] = nullptr;
        }
        marblePairs.clear();
    }

    for (auto& texture : materialDisturbanceTextures) destroyTexture(texture);

    uint64_t total = materialDisturbancesGenerated + materialDisturbancesReused;
    double reuseRate = total > 0 ? 100.0 * static_cast<double>(materialDisturbancesReused) / total : 0.0;

    std::cout << "\n========== MATERIAL DISTURBANCE CACHE ==========\n";
    std::cout << "Fields generated: " << materialDisturbancesGenerated << '\n';
    std::cout << "Fields reused: " << materialDisturbancesReused << '\n';
    std::cout << "Cache reuse rate: " << reuseRate << "%\n";
    std::cout << "==========================================\n";

    materialDisturbanceLayerCount = 0;
}

void Application::createMaterialDisturbancePipeline() {
    VkDevice logicalDevice = device->getDevice();
    auto check = [](VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Vulkan materialDisturbance operation failed: " + std::to_string(result));
    };

    std::array<VkDescriptorSetLayoutBinding, 3> bindings{};

    bindings[0].binding = 0;
    bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    bindings[0].descriptorCount = 1;
    bindings[0].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    bindings[1].binding = 1;
    bindings[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    bindings[1].descriptorCount = 1;
    bindings[1].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    bindings[2].binding = 2;
    bindings[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    bindings[2].descriptorCount = 1;
    bindings[2].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = latticeMarble ? 3u : 2u;
    layoutInfo.pBindings = bindings.data();

    check(vkCreateDescriptorSetLayout(logicalDevice, &layoutInfo, nullptr, &materialDisturbanceSetLayout));

    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    pushRange.offset = 0;
    pushRange.size = sizeof(DisturbanceParameters);

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts = &materialDisturbanceSetLayout;
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges = &pushRange;

    check(vkCreatePipelineLayout(logicalDevice, &pipelineLayoutInfo, nullptr, &materialDisturbanceLayout));

    const char* path = UNIFY_SHADER_DIR "/disturbance.spv";
    if (temporalMarble) path = UNIFY_SHADER_DIR "/disturbance_temporal.spv";
    if (latticeMarble) path = UNIFY_SHADER_DIR "/disturbance_lattice.spv";
    std::ifstream file(path, std::ios::ate | std::ios::binary);
    if (!file) throw std::runtime_error("Failed to open materialDisturbance.spv!");

    auto size = static_cast<std::streamsize>(file.tellg());
    if (size <= 0 || size % 4 != 0) throw std::runtime_error("Invalid materialDisturbance shader size!");

    std::vector<uint32_t> code(static_cast<size_t>(size) / sizeof(uint32_t));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(code.data()), size)) throw std::runtime_error("Failed to read materialDisturbance shader!");

    VkShaderModuleCreateInfo moduleInfo{};
    moduleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    moduleInfo.codeSize = static_cast<size_t>(size);
    moduleInfo.pCode = code.data();

    VkShaderModule module;
    check(vkCreateShaderModule(logicalDevice, &moduleInfo, nullptr, &module));

    VkComputePipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    pipelineInfo.layout = materialDisturbanceLayout;
    pipelineInfo.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pipelineInfo.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    pipelineInfo.stage.module = module;
    pipelineInfo.stage.pName = "main";

    VkResult result = vkCreateComputePipelines(logicalDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &materialDisturbancePipeline);
    vkDestroyShaderModule(logicalDevice, module, nullptr);
    check(result);

    std::cout << "Material disturbance compute pipeline created\n";
}

void Application::destroyMaterialDisturbancePipeline() {
    VkDevice logicalDevice = device->getDevice();

    vkDestroyPipeline(logicalDevice, materialDisturbancePipeline, nullptr);
    vkDestroyPipelineLayout(logicalDevice, materialDisturbanceLayout, nullptr);
    vkDestroyDescriptorSetLayout(logicalDevice, materialDisturbanceSetLayout, nullptr);

    materialDisturbancePipeline = VK_NULL_HANDLE;
    materialDisturbanceLayout = VK_NULL_HANDLE;
    materialDisturbanceSetLayout = VK_NULL_HANDLE;
}

void Application::createMaterialDisturbanceDescriptors() {
    VkDevice logicalDevice = device->getDevice();

    std::array<VkDescriptorPoolSize, 3> poolSizes{};

    poolSizes[0].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    poolSizes[0].descriptorCount = MAX_FRAMES_IN_FLIGHT;

    poolSizes[1].type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    poolSizes[1].descriptorCount = MAX_FRAMES_IN_FLIGHT;

    poolSizes[2].type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    poolSizes[2].descriptorCount = MAX_FRAMES_IN_FLIGHT;

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = latticeMarble ? 3u : 2u;
    poolInfo.pPoolSizes = poolSizes.data();
    poolInfo.maxSets = MAX_FRAMES_IN_FLIGHT;

    if (vkCreateDescriptorPool(logicalDevice, &poolInfo, nullptr, &materialDisturbanceDescriptorPool) != VK_SUCCESS) throw std::runtime_error("Failed to create element disturbance descriptor pool!");

    std::array<VkDescriptorSetLayout, MAX_FRAMES_IN_FLIGHT> layouts;
    layouts.fill(materialDisturbanceSetLayout);

    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = materialDisturbanceDescriptorPool;
    allocInfo.descriptorSetCount = MAX_FRAMES_IN_FLIGHT;
    allocInfo.pSetLayouts = layouts.data();

    if (vkAllocateDescriptorSets(logicalDevice, &allocInfo, materialDisturbanceDescriptorSets.data()) != VK_SUCCESS) throw std::runtime_error("Failed to allocate element disturbance descriptor sets!");

    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        VkDescriptorBufferInfo bufferInfo{};
        bufferInfo.buffer = uniformBuffers[i];
        bufferInfo.offset = 0;
        bufferInfo.range = sizeof(FrameUniforms);

        VkDescriptorImageInfo imageInfo{};
        imageInfo.imageView = materialDisturbanceTextures[i].view;
        imageInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

        std::array<VkWriteDescriptorSet, 3> writes{};

        writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[0].dstSet = materialDisturbanceDescriptorSets[i];
        writes[0].dstBinding = 0;
        writes[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        writes[0].descriptorCount = 1;
        writes[0].pBufferInfo = &bufferInfo;

        writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[1].dstSet = materialDisturbanceDescriptorSets[i];
        writes[1].dstBinding = 1;
        writes[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        writes[1].descriptorCount = 1;
        writes[1].pImageInfo = &imageInfo;

        VkDescriptorBufferInfo latticeInfo{};

        if (latticeMarble) {
            latticeInfo.buffer = marbleBuffers[i];
            latticeInfo.offset = 0;
            latticeInfo.range = materialDisturbanceLayerCount * marbleFieldBytes;

            writes[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[2].dstSet = materialDisturbanceDescriptorSets[i];
            writes[2].dstBinding = 2;
            writes[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            writes[2].descriptorCount = 1;
            writes[2].pBufferInfo = &latticeInfo;
        }

        vkUpdateDescriptorSets(logicalDevice, latticeMarble ? 3u : 2u, writes.data(), 0, nullptr);
    }

    std::cout << "Element disturbance descriptor sets: " << MAX_FRAMES_IN_FLIGHT << '\n';
}

void Application::destroyMaterialDisturbanceDescriptors() {
    vkDestroyDescriptorPool(device->getDevice(), materialDisturbanceDescriptorPool, nullptr);
    materialDisturbanceDescriptorPool = VK_NULL_HANDLE;
    materialDisturbanceDescriptorSets.fill(VK_NULL_HANDLE);
}

void Application::recordMaterialDisturbanceGeneration(VkCommandBuffer commandBuffer) {
    static const char* reuse = std::getenv("UNIFY_MATERIAL_DISTURBANCE_REUSE");
    static const bool reuseEnabled = !reuse || std::strcmp(reuse, "0") != 0;

    auto& history = materialDisturbanceHistory[currentFrame];
    std::vector<DisturbanceParameters> dirtyFields;
    dirtyFields.reserve(materialDisturbanceParameters.size());

    for (const auto& params : materialDisturbanceParameters) {
        auto& cached = history.at(params.target.x);

        bool valid = cached.valid
            && cached.params.domain == params.domain
            && cached.params.geometry == params.geometry
            && cached.params.pattern == params.pattern
            && cached.params.target == params.target;

        if (valid && reuseEnabled) {
            materialDisturbancesReused++;
            continue;
        }

        auto job = params;
        if (temporalMarble && params.target.y == static_cast<uint32_t>(DisturbanceType::Marble) && params.pattern.z != 0.0f && params.pattern.y > 0.0f) {
            bool same = reuseEnabled
                && cached.valid
                && cached.params.domain == params.domain
                && cached.params.geometry == params.geometry
                && cached.params.target == params.target
                && glm::vec3(cached.params.pattern) == glm::vec3(params.pattern);

            job.target.w = same ? 2u : 1u;
            job.geometry.w = same ? cached.params.pattern.w : 0.0f;
        }
        if (latticeMarble && params.target.y == static_cast<uint32_t>(DisturbanceType::Marble) && params.pattern.y > 0.0f && params.pattern.z != 0.0f) {
            job.target.w = prepareMarbleLattice(params) ? 1u : 0u;
        }
        dirtyFields.push_back(job);
        cached = {params, true, cached.revision + 1u};
        materialDisturbancesGenerated++;
    }

    bool initialized = materialDisturbanceInitialized[currentFrame];

    if (dirtyFields.empty() && initialized) return;

    Texture& texture = materialDisturbanceTextures[currentFrame];
    const VkAccessFlags access = temporalMarble ? VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT : VK_ACCESS_SHADER_WRITE_BIT;
    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = texture.image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, materialDisturbanceLayerCount};

    // Prepare texture for compute writes
    barrier.oldLayout = initialized ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.srcAccessMask = initialized ? VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT : 0;
    barrier.dstAccessMask = access;

    VkPipelineStageFlags sourceStage = initialized ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;

    vkCmdPipelineBarrier(commandBuffer, sourceStage, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    // Generate dirty material disturbance noise fields
    if (!dirtyFields.empty()) {
        vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, materialDisturbancePipeline);
        vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, materialDisturbanceLayout, 0, 1, &materialDisturbanceDescriptorSets[currentFrame], 0, nullptr);

        uint32_t groups = (materialDisturbanceResolution + 7u) / 8u;

        VkMemoryBarrier writeBarrier{};
        writeBarrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        writeBarrier.srcAccessMask = access;
        writeBarrier.dstAccessMask = access;

        for (size_t i = 0; i < dirtyFields.size(); i++) {
            if (i > 0) vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &writeBarrier, 0, nullptr, 0, nullptr);

            vkCmdPushConstants(commandBuffer, materialDisturbanceLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(DisturbanceParameters), &dirtyFields[i]);
            vkCmdDispatch(commandBuffer, groups, groups, 1);
        }
    }

    // Make generated fields available to consumers
    barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = access;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    materialDisturbanceInitialized[currentFrame] = true;
}
