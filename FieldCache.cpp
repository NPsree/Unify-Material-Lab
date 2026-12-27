#include "Common.h"

void Application::createFieldCache() {
    const char* aspectEnv = std::getenv("UNIFY_MATMAP_ASPECT");
    aspectMatMapFields = aspectEnv && std::strcmp(aspectEnv, "1") == 0;
    std::cout << "Aspect-aware MatMap fields: " << (aspectMatMapFields ? "ON" : "OFF") << '\n';
    const char* mappingEnv = std::getenv("UNIFY_MATMAP_MAPPING_CACHE");
    matMapMappingCache = mappingEnv && std::strcmp(mappingEnv, "1") == 0;
    std::cout << "MatMap mapping cache: " << (matMapMappingCache ? "ON" : "OFF") << '\n';

    if (fieldResolution < 8u || fieldResolution % 8u != 0u) {
        throw std::runtime_error("Field resolution must be a multiple of 8!");
    }

    fieldInitialized.fill(false);
    fieldParameters.clear();
    fieldLayerCount = std::max(1u, static_cast<uint32_t>(EM.count()));
    for (auto& history : fieldHistory) history.assign(fieldLayerCount, FieldCacheState{});
    if (spatialEmbossCacheEnabled) fieldLayerCount *= 2u;
    fieldsGenerated = 0;
    fieldsReused = 0;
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

void Application::createFieldPipeline() {
    VkDevice logicalDevice = device->getDevice();
    auto check = [](VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Vulkan field operation failed: " + std::to_string(result));
    };

    std::array<VkDescriptorSetLayoutBinding, 7> bindings{};

    bindings[0].binding = 0;
    bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    bindings[0].descriptorCount = 1;
    bindings[0].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    bindings[1].binding = 1;
    bindings[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    bindings[1].descriptorCount = 1;
    bindings[1].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    bindings[2] = {15, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    bindings[3] = {20, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    bindings[4] = {22, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    bindings[5] = {37, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    bindings[6] = {38, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = matMapLatticeMode != 0u ? 7u : 6u;
    layoutInfo.pBindings = bindings.data();

    check(vkCreateDescriptorSetLayout(logicalDevice, &layoutInfo, nullptr, &fieldSetLayout));

    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    pushRange.offset = 0;
    pushRange.size = sizeof(FieldParameters);

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts = &fieldSetLayout;
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges = &pushRange;

    check(vkCreatePipelineLayout(logicalDevice, &pipelineLayoutInfo, nullptr, &fieldLayout));

    const char* path = matMapLatticeMode != 0u ? UNIFY_SHADER_DIR "/matmap_lattice.spv" : UNIFY_SHADER_DIR "/matmap.spv";
    std::ifstream file(path, std::ios::ate | std::ios::binary);
    if (!file) throw std::runtime_error("Failed to open matmap.spv!");

    auto size = static_cast<std::streamsize>(file.tellg());
    if (size <= 0 || size % 4 != 0) throw std::runtime_error("Invalid field shader size!");

    std::vector<uint32_t> code(static_cast<size_t>(size) / sizeof(uint32_t));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(code.data()), size)) throw std::runtime_error("Failed to read field shader!");

    VkShaderModuleCreateInfo moduleInfo{};
    moduleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    moduleInfo.codeSize = static_cast<size_t>(size);
    moduleInfo.pCode = code.data();

    VkShaderModule module;
    check(vkCreateShaderModule(logicalDevice, &moduleInfo, nullptr, &module));

    VkComputePipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    pipelineInfo.layout = fieldLayout;
    pipelineInfo.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pipelineInfo.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    pipelineInfo.stage.module = module;
    pipelineInfo.stage.pName = "main";

    VkResult result = vkCreateComputePipelines(logicalDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &fieldPipeline);
    vkDestroyShaderModule(logicalDevice, module, nullptr);
    check(result);

    std::cout << "Field compute pipeline created\n";
}

void Application::createFieldDescriptors() {
    VkDevice logicalDevice = device->getDevice();

    std::array<VkDescriptorPoolSize, 4> poolSizes{};

    poolSizes[0].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    poolSizes[0].descriptorCount = 2u * MAX_FRAMES_IN_FLIGHT;

    poolSizes[1].type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    poolSizes[1].descriptorCount = MAX_FRAMES_IN_FLIGHT;

    poolSizes[2] = {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, (matMapLatticeMode != 0u ? 2u : 1u) * MAX_FRAMES_IN_FLIGHT};
    poolSizes[3] = {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2u * MAX_FRAMES_IN_FLIGHT};

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
    poolInfo.pPoolSizes = poolSizes.data();
    poolInfo.maxSets = MAX_FRAMES_IN_FLIGHT;

    if (vkCreateDescriptorPool(logicalDevice, &poolInfo, nullptr, &fieldDescriptorPool) != VK_SUCCESS) throw std::runtime_error("Failed to create field descriptor pool!");

    std::array<VkDescriptorSetLayout, MAX_FRAMES_IN_FLIGHT> layouts;
    layouts.fill(fieldSetLayout);

    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = fieldDescriptorPool;
    allocInfo.descriptorSetCount = MAX_FRAMES_IN_FLIGHT;
    allocInfo.pSetLayouts = layouts.data();

    if (vkAllocateDescriptorSets(logicalDevice, &allocInfo, fieldDescriptorSets.data()) != VK_SUCCESS) throw std::runtime_error("Failed to allocate field descriptor sets!");

    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        VkDescriptorBufferInfo bufferInfo{};
        bufferInfo.buffer = uniformBuffers[i];
        bufferInfo.offset = 0;
        bufferInfo.range = sizeof(FrameUniforms);

        VkDescriptorImageInfo imageInfo{};
        imageInfo.imageView = fieldTextures[i].view;
        imageInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

        std::array<VkWriteDescriptorSet, 7> writes{};

        writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[0].dstSet = fieldDescriptorSets[i];
        writes[0].dstBinding = 0;
        writes[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        writes[0].descriptorCount = 1;
        writes[0].pBufferInfo = &bufferInfo;

        writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[1].dstSet = fieldDescriptorSets[i];
        writes[1].dstBinding = 1;
        writes[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        writes[1].descriptorCount = 1;
        writes[1].pImageInfo = &imageInfo;

        VkDescriptorBufferInfo pool{ripplePoolBuffers[i], 0, RIPPLE_POOL_SIZE};
        VkDescriptorBufferInfo overflow{rippleOverflowBuffers[i], 0, rippleOverflowBufferSize};
        VkDescriptorImageInfo ripple{rippleTextures[i].sampler, rippleTextures[i].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};

        // Ripple pool
        writes[2] = writes[0];
        writes[2].dstBinding = 15;
        writes[2].pBufferInfo = &pool;

        // Ripple overflow
        writes[3] = writes[0];
        writes[3].dstBinding = 20;
        writes[3].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        writes[3].pBufferInfo = &overflow;

        // Ripple cache
        writes[4] = writes[1];
        writes[4].dstBinding = 22;
        writes[4].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        writes[4].pImageInfo = &ripple;

        // Surface coordinate cache
        const Texture& coordinates = surfaceCoordinateCacheEnabled ? surfaceCoordinateTexture : rippleTextures[i];
        VkDescriptorImageInfo coordinateInfo{coordinates.sampler, coordinates.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        writes[5] = writes[4];
        writes[5].dstBinding = 37;
        writes[5].pImageInfo = &coordinateInfo;

        // Animation Lattice Cache
        VkDescriptorBufferInfo latticeInfo{};
        if (matMapLatticeMode != 0u) {
            latticeInfo.buffer = matMapLatticeBuffer;
            latticeInfo.offset = 0;
            latticeInfo.range = matMapLatticeBytes;
            writes[6] = writes[3];
            writes[6].dstBinding = 38;
            writes[6].pBufferInfo = &latticeInfo;
        }

        vkUpdateDescriptorSets(logicalDevice, matMapLatticeMode != 0u ? 7u : 6u, writes.data(), 0, nullptr);
    }

    std::cout << "Field descriptor sets: " << MAX_FRAMES_IN_FLIGHT << '\n';
}

void Application::destroyFieldDescriptors() {
    vkDestroyDescriptorPool(device->getDevice(), fieldDescriptorPool, nullptr);

    fieldDescriptorPool = VK_NULL_HANDLE;
    fieldDescriptorSets.fill(VK_NULL_HANDLE);
}

void Application::destroyFieldPipeline() {
    VkDevice logicalDevice = device->getDevice();

    vkDestroyPipeline(logicalDevice, fieldPipeline, nullptr);
    vkDestroyPipelineLayout(logicalDevice, fieldLayout, nullptr);
    vkDestroyDescriptorSetLayout(logicalDevice, fieldSetLayout, nullptr);

    fieldPipeline = VK_NULL_HANDLE;
    fieldLayout = VK_NULL_HANDLE;
    fieldSetLayout = VK_NULL_HANDLE;
}

void Application::recordFieldGeneration(VkCommandBuffer commandBuffer) {
    static const char* reuse = std::getenv("UNIFY_FIELD_REUSE");
    static const bool reuseEnabled = !reuse || std::strcmp(reuse, "0") != 0;
    auto& history = fieldHistory[currentFrame];
    std::vector<FieldParameters> dirtyFields;
    dirtyFields.reserve(fieldParameters.size());
    uint32_t flags = frameUniforms.testFlags & 16u;
    for (const auto& params : fieldParameters) {
        auto& cached = history.at(params.target.x);

        const auto extent = fieldExtents.at(params.target.x + 1u);
        const float time = isFieldAnimated(params) ? frameUniforms.time : 0.0f;

        bool stationary = params.target.z == 0u;
        bool sameMapping = cached.valid
            && stationary
            && cached.params.target.z == 0u
            && cached.extent == extent
            && cached.params.domain == params.domain
            && cached.params.geometry == params.geometry
            && cached.params.profile == params.profile
            && cached.params.bounds == params.bounds;

        bool valid = sameMapping
            && cached.params.info == params.info
            && cached.params.pattern == params.pattern
            && cached.time == time
            && cached.flags == flags;

        if (valid && reuseEnabled) {
            fieldsReused++;
            continue;
        }

        bool fits = extent.x <= fieldResolution / 3u || extent.y <= fieldResolution / 3u;
        bool cacheMapping = matMapMappingCache
            && stationary
            && params.profile.w > 0.0f
            && fits;

        bool reuseMapping = cacheMapping && sameMapping && cached.mappingValid;
        FieldParameters job = params;

        if (cacheMapping) {
            job.profile.w = reuseMapping ? 3.0f : 2.0f;
        }

        dirtyFields.push_back(job);

        cached = {params, time, flags, true, cached.revision + 1u};
        cached.extent = extent;
        cached.mappingValid = cacheMapping;

        fieldsGenerated++;
    }

    if (dirtyFields.empty() && fieldInitialized[currentFrame]) return;
    
    Texture& texture = fieldTextures[currentFrame];

    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = texture.image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, fieldLayerCount};

    // Prepare texture for compute writes
    bool initialized = fieldInitialized[currentFrame];

    barrier.oldLayout = initialized ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.srcAccessMask = initialized ? VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT : 0;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;

    VkPipelineStageFlags sourceStage = initialized ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;

    vkCmdPipelineBarrier(commandBuffer, sourceStage, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    // Generate procedural fields
    if (!dirtyFields.empty()) {
        vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, fieldPipeline);
        vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, fieldLayout, 0, 1, &fieldDescriptorSets[currentFrame], 0, nullptr);
        for (auto& job : dirtyFields) {
            const uint32_t elementID = job.target.x;
            const auto extent = fieldExtents.at(elementID + 1u);
            if (matMapLatticeMode != 0u) {
                uint32_t mapID = EM.gpuData(elementID).surfaceID;
                const auto& offsets = matMapLatticeOffsets.at(mapID);
                job.info.y = offsets.x;
                job.info.z = offsets.y;
            }
            vkCmdPushConstants(commandBuffer, fieldLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(FieldParameters), &job);
            vkCmdDispatch(commandBuffer, extent.x / 8u, extent.y / 8u, 1);
        }
    }

    // Make generated fields available to fragment shaders
    barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    fieldInitialized[currentFrame] = true;
}

void Application::destroyFieldCache() {
    for (auto& texture : fieldTextures) destroyTexture(texture);
    fieldLayerCount = 0;
    uint64_t total = fieldsGenerated + fieldsReused;
    double reuseRate = total > 0 ? 100.0 * static_cast<double>(fieldsReused) / total : 0.0;
    std::cout << "\n========== FIELD CACHE ==========\n";
    std::cout << "Fields generated: " << fieldsGenerated << '\n';
    std::cout << "Fields reused: " << fieldsReused << '\n';
    std::cout << "Cache reuse rate: " << reuseRate << "%\n";
    std::cout << "=================================\n";
}

bool Application::isFieldAnimated(const FieldParameters& params) const {
    if (params.pattern.w == 0.0f) return false;
    bool cheapPattern = (frameUniforms.testFlags & 16u) != 0u;
    switch (static_cast<MatMapType>(params.info.x)) {
        case MatMapType::Cow:
            return !cheapPattern;

        case MatMapType::Ladybug:
            return true;

        case MatMapType::Marble:
            return !cheapPattern && params.pattern.z > 0.0f;

        default:
            return false;
    }
}

glm::uvec2 Application::getFieldExtent(glm::vec2 size) const {
    if (!aspectMatMapFields || surfaceCacheEnabled) {
        return glm::uvec2(fieldResolution);
    }
    const float longest = std::max(size.x, size.y);
    if (longest <= 0.0f) return glm::uvec2(fieldResolution);
    const float scale = float(fieldResolution) / longest;
    auto dimension = [&](float length) {
        uint32_t pixels = static_cast<uint32_t>(std::ceil(length * scale));
        uint32_t aligned = (pixels + 7u) & ~7u;
        return std::clamp(aligned, std::min(128u, fieldResolution), fieldResolution);
    };
    return glm::uvec2(dimension(size.x), dimension(size.y));
}
