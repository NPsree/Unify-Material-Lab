#include "Common.h"

static bool skipBlurIntermediate(VkExtent2D extent, VkExtent2D outputExtent) {
    return extent.width >= outputExtent.width && extent.height >= outputExtent.height;
}

Texture Application::createStorageTexture(VkExtent2D extent, uint32_t layers, VkImageViewType viewType, VkFormat format) {
    Texture texture{};
    texture.extent = extent;

    VkDevice logicalDevice = device->getDevice();

    if (format == VK_FORMAT_R16_SFLOAT || format == VK_FORMAT_R16G16_SFLOAT) {
        VkFormatProperties properties{};
        vkGetPhysicalDeviceFormatProperties(device->getPhysicalDevice(), format, &properties);
        constexpr VkFormatFeatureFlags required = VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
        if ((properties.optimalTilingFeatures & required) != required) throw std::runtime_error("Required floating-point storage image format unsupported!");
    }

    VkImageCreateInfo imageInfo{};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.extent = {extent.width, extent.height, 1};
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = layers;
    imageInfo.format = format;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageInfo.usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateImage(logicalDevice, &imageInfo, nullptr, &texture.image) != VK_SUCCESS)
        throw std::runtime_error("Failed to create blur image!");

    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(logicalDevice, texture.image, &requirements);

    VkMemoryAllocateInfo allocation{};
    allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocation.allocationSize = requirements.size;
    allocation.memoryTypeIndex = findMemoryType(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

    if (vkAllocateMemory(logicalDevice, &allocation, nullptr, &texture.memory) != VK_SUCCESS)
        throw std::runtime_error("Failed to allocate blur image memory!");

    if (vkBindImageMemory(logicalDevice, texture.image, texture.memory, 0) != VK_SUCCESS)
        throw std::runtime_error("Failed to bind blur image memory!");

    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = texture.image;
    viewInfo.viewType = viewType;
    viewInfo.format = imageInfo.format;
    viewInfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, layers};

    if (vkCreateImageView(logicalDevice, &viewInfo, nullptr, &texture.view) != VK_SUCCESS)
        throw std::runtime_error("Failed to create blur image view!");

    return texture;
}

void Application::createBlurTargets() {
    blurTargets.resize(MAX_FRAMES_IN_FLIGHT * backdropSlotsPerFrame);
    VkExtent2D fullExtent = swapChain->getExtent();
    constexpr uint32_t outputDivisor = 2u;

    VkExtent2D outputExtent = {
        std::max(1u, fullExtent.width / outputDivisor),
        std::max(1u, fullExtent.height / outputDivisor)
    };
    for (auto& targets : blurTargets) {
        VkExtent2D extent = fullExtent;

        // DOWNSAMPLE AND OUTPUT TARGETS
        for (uint32_t i = 0; i < 4; i++) {
            extent.width = std::max(1u, extent.width / 2);
            extent.height = std::max(1u, extent.height / 2);
            targets.down[i] = createStorageTexture(extent);
            // uint32_t divisor = variableResolution ? (i < 2u ? 4u : 8u) : outputDivisor;
            uint32_t divisor = (i + 1) * (i + 1) * 2;
            VkExtent2D levelExtent = {
                std::max(1u, fullExtent.width / divisor),
                std::max(1u, fullExtent.height / divisor)
            };
            targets.output[i] = createStorageTexture(levelExtent);
        }

        // INTERMEDIATE UPSAMPLE TARGETS
        uint32_t tempIndex = 0;
        for (int depth = 1; depth <= 4; depth++) {
            for (int level = depth - 1; level > 0; level--) {
                VkExtent2D extent = targets.down[level - 1].extent;
                VkExtent2D outputExtent = targets.output[depth - 1].extent;
                if (!skipBlurIntermediate(extent, outputExtent)) {
                    targets.intermediate[tempIndex] = createStorageTexture(extent);
                }
                tempIndex++;
            }
        }
    }
    std::cout << "Blur output resolution: " << outputExtent.width << " x " << outputExtent.height << '\n';
    uint32_t imageCount = 8;
    for (const auto& texture : blurTargets[0].intermediate) {
        if (texture.image != VK_NULL_HANDLE) imageCount++;
    }
    std::cout << "Blur targets: " << blurTargets.size() << " x " << imageCount << " images | " << fullExtent.width << " x " << fullExtent.height << '\n';
}

void Application::destroyBlurTargets() {
    for (auto& targets : blurTargets) {
        for (auto& texture : targets.down) destroyTexture(texture);
        for (auto& texture : targets.intermediate) destroyTexture(texture);
        for (auto& texture : targets.output) destroyTexture(texture);
    }
}

void Application::createBlurPipeline() {
    VkDevice logicalDevice = device->getDevice();

    auto check = [](VkResult result) {
        if (result != VK_SUCCESS)
            throw std::runtime_error("Vulkan blur operation failed: " + std::to_string(result));
    };

    uint32_t queueCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device->getPhysicalDevice(), &queueCount, nullptr);

    std::vector<VkQueueFamilyProperties> queueProperties(queueCount);
    vkGetPhysicalDeviceQueueFamilyProperties(device->getPhysicalDevice(), &queueCount, queueProperties.data());

    uint32_t family = device->findQueueFamilies(device->getPhysicalDevice(), surface).graphicsFamily.value();

    if (!(queueProperties[family].queueFlags & VK_QUEUE_COMPUTE_BIT))
        throw std::runtime_error("Graphics queue does not support compute!");

    VkFormatProperties properties{};
    vkGetPhysicalDeviceFormatProperties(device->getPhysicalDevice(), VK_FORMAT_R16G16B16A16_SFLOAT, &properties);

    VkFormatFeatureFlags required = VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;

    if ((properties.optimalTilingFeatures & required) != required)
        throw std::runtime_error("Blur image format not supported!");

    std::array<VkDescriptorSetLayoutBinding, 2> bindings{};

    bindings[0].binding = 0;
    bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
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

    VkDescriptorSetLayout layout;
    check(vkCreateDescriptorSetLayout(logicalDevice, &layoutInfo, nullptr, &blurSetLayout));

    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    pushRange.offset = 0;
    pushRange.size = 5 * sizeof(uint32_t);

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts = &blurSetLayout;
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges = &pushRange;

    check(vkCreatePipelineLayout(logicalDevice, &pipelineLayoutInfo, nullptr, &blurLayout));

    auto createFilter = [&](const char* path, VkPipeline& pipeline) {
        std::ifstream file(path, std::ios::ate | std::ios::binary);

        if (!file) throw std::runtime_error(std::string("Failed to open shader: ") + path);

        auto size = static_cast<std::streamsize>(file.tellg());

        if (size <= 0 || size % 4 != 0) throw std::runtime_error("Invalid compute shader size!");

        std::vector<uint32_t> code(static_cast<size_t>(size) / sizeof(uint32_t));

        file.seekg(0);

        if (!file.read(reinterpret_cast<char*>(code.data()), size)) throw std::runtime_error("Failed to read compute shader!");

        VkShaderModuleCreateInfo moduleInfo{};
        moduleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        moduleInfo.codeSize = static_cast<size_t>(size);
        moduleInfo.pCode = code.data();

        VkShaderModule module;
        check(vkCreateShaderModule(logicalDevice, &moduleInfo, nullptr, &module));

        VkComputePipelineCreateInfo pipelineInfo{};
        pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
        pipelineInfo.layout = blurLayout;
        pipelineInfo.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        pipelineInfo.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
        pipelineInfo.stage.module = module;
        pipelineInfo.stage.pName = "main";

        VkResult result = vkCreateComputePipelines(logicalDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline);

        vkDestroyShaderModule(logicalDevice, module, nullptr);

        check(result);
    };

    createFilter(UNIFY_SHADER_DIR "/blur.spv", blurPipeline);

    VkPipeline irradiancePipeline = VK_NULL_HANDLE;
    VkPipeline fibrePipeline = VK_NULL_HANDLE;

    createFilter(UNIFY_SHADER_DIR "/irradiance.spv", irradiancePipeline);
    createFilter(UNIFY_SHADER_DIR "/fibres.spv", fibrePipeline);

    bakeMaterialMap(irradianceTexture, {64, 64}, irradiancePipeline, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE);
    bakeMaterialMap(fibreTexture, {512, 512}, fibrePipeline, VK_SAMPLER_ADDRESS_MODE_REPEAT);

    vkDestroyPipeline(logicalDevice, irradiancePipeline, nullptr);
    vkDestroyPipeline(logicalDevice, fibrePipeline, nullptr);
}

void Application::destroyBlurPipeline() {
    VkDevice logicalDevice = device->getDevice();

    vkDestroyPipeline(logicalDevice, blurPipeline, nullptr);
    vkDestroyPipelineLayout(logicalDevice, blurLayout, nullptr);
    vkDestroyDescriptorSetLayout(logicalDevice, blurSetLayout, nullptr);

    blurPipeline = VK_NULL_HANDLE;
    blurLayout = VK_NULL_HANDLE;
    blurSetLayout = VK_NULL_HANDLE;
}

void Application::createBlurDescriptors() {
    VkDevice logicalDevice = device->getDevice();

    constexpr uint32_t passCount = 14;
    uint32_t activePassCount = 8;
    for (const auto& texture : blurTargets[0].intermediate) {
        if (texture.image != VK_NULL_HANDLE) activePassCount++;
    }
    uint32_t setCount = activePassCount * static_cast<uint32_t>(blurTargets.size());

    std::array<VkDescriptorPoolSize, 2> poolSizes{};

    poolSizes[0].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    poolSizes[0].descriptorCount = setCount;

    poolSizes[1].type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    poolSizes[1].descriptorCount = setCount;

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.maxSets = setCount;
    poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
    poolInfo.pPoolSizes = poolSizes.data();

    if (vkCreateDescriptorPool(logicalDevice, &poolInfo, nullptr, &blurDescriptorPool) != VK_SUCCESS) throw std::runtime_error("Failed to create blur descriptor pool!");

    // DESCRIPTOR SETS PER FRAME

    for (uint32_t frame = 0; frame < blurTargets.size(); frame++) {
        auto& targets = blurTargets[frame];
        std::vector<VkDescriptorSetLayout> layouts(activePassCount, blurSetLayout);
        std::vector<VkDescriptorSet> sets(activePassCount);
        VkDescriptorSetAllocateInfo allocation{};
        allocation.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        allocation.descriptorPool = blurDescriptorPool;
        allocation.descriptorSetCount = activePassCount;
        allocation.pSetLayouts = layouts.data();

        if (vkAllocateDescriptorSets(logicalDevice, &allocation, sets.data()) != VK_SUCCESS) throw std::runtime_error("Failed to allocate blur descriptor sets!");

        uint32_t passIndex = 0;
        uint32_t descriptorIndex = 0;

        auto registerPass = [&](const Texture& src, const Texture& dst, uint32_t upsample, int32_t sourcePass) {
            VkDescriptorSet set = sets[descriptorIndex++];

            VkDescriptorImageInfo srcInfo{};
            srcInfo.sampler = backgroundTexture.sampler;
            srcInfo.imageView = src.view;
            srcInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

            VkDescriptorImageInfo dstInfo{};
            dstInfo.imageView = dst.view;
            dstInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

            std::array<VkWriteDescriptorSet, 2> writes{};

            writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[0].dstSet = set;
            writes[0].dstBinding = 0;
            writes[0].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            writes[0].descriptorCount = 1;
            writes[0].pImageInfo = &srcInfo;

            writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[1].dstSet = set;
            writes[1].dstBinding = 1;
            writes[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
            writes[1].descriptorCount = 1;
            writes[1].pImageInfo = &dstInfo;

            vkUpdateDescriptorSets(logicalDevice, static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);

            targets.passes[passIndex++] = {set, dst.image, dst.extent, upsample, sourcePass};
        };

        // DOWNSAMPLE PASSES
        for (uint32_t i = 0; i < 4; i++) {
            const Texture& src = i == 0 ? backdropTextures[frame] : targets.down[i - 1];
            registerPass(src, targets.down[i], 0, static_cast<int32_t>(i) - 1);
        }

        // UPSAMPLE PASSES
        uint32_t tempIndex = 0;
        for (int depth = 1; depth <= 4; depth++) {
            const Texture* src = &targets.down[depth - 1];
            int32_t parent = depth - 1;
            for (int level = depth - 1; level >= 0; level--) {
                const Texture* dst = level == 0 ? &targets.output[depth - 1] : &targets.intermediate[tempIndex++];
                int32_t index = static_cast<int32_t>(passIndex);
                if (dst->image == VK_NULL_HANDLE) {
                    targets.passes[passIndex++] = {};
                    continue;
                }
                registerPass(*src, *dst, 1, parent);
                src = dst;
                parent = index;
            }
        }
        if (passIndex != passCount || descriptorIndex != activePassCount || tempIndex != targets.intermediate.size()) throw std::runtime_error("Invalid blur pass configuration!");
    }

    std::cout << "Blur descriptor sets: " << setCount << '\n';
}

void Application::destroyBlurDescriptors() {
    vkDestroyDescriptorPool(device->getDevice(), blurDescriptorPool, nullptr);

    blurDescriptorPool = VK_NULL_HANDLE;

    for (auto& targets : blurTargets) targets.passes = {};
}

static VkRect2D getRequiredSourceRegion(VkRect2D destinationRegion, VkExtent2D destinationExtent, VkExtent2D sourceExtent) {
    double sx = static_cast<double>(sourceExtent.width) / destinationExtent.width;
    double sy = static_cast<double>(sourceExtent.height) / destinationExtent.height;

    constexpr int32_t halo = 2;

    int32_t x0 = static_cast<int32_t>(std::floor(destinationRegion.offset.x * sx)) - halo;
    int32_t y0 = static_cast<int32_t>(std::floor(destinationRegion.offset.y * sy)) - halo;

    int32_t x1 = static_cast<int32_t>(std::ceil((destinationRegion.offset.x + destinationRegion.extent.width) * sx)) + halo;
    int32_t y1 = static_cast<int32_t>(std::ceil((destinationRegion.offset.y + destinationRegion.extent.height) * sy)) + halo;

    x0 = std::clamp(x0, 0, static_cast<int32_t>(sourceExtent.width));
    y0 = std::clamp(y0, 0, static_cast<int32_t>(sourceExtent.height));
    x1 = std::clamp(x1, 0, static_cast<int32_t>(sourceExtent.width));
    y1 = std::clamp(y1, 0, static_cast<int32_t>(sourceExtent.height));

    return {{x0, y0}, {static_cast<uint32_t>(x1 - x0), static_cast<uint32_t>(y1 - y0)}};
}

static VkRect2D mergeBlurRegions(VkRect2D A, VkRect2D B) {
    if (A.extent.width == 0 || A.extent.height == 0) return B;
    if (B.extent.width == 0 || B.extent.height == 0) return A;

    int32_t x0 = std::min(A.offset.x, B.offset.x);
    int32_t y0 = std::min(A.offset.y, B.offset.y);

    int32_t x1 = std::max(A.offset.x + static_cast<int32_t>(A.extent.width), B.offset.x + static_cast<int32_t>(B.extent.width));
    int32_t y1 = std::max(A.offset.y + static_cast<int32_t>(A.extent.height), B.offset.y + static_cast<int32_t>(B.extent.height));

    return {{x0, y0}, {static_cast<uint32_t>(x1 - x0), static_cast<uint32_t>(y1 - y0)}};
}

static bool containsBlurRegion(VkRect2D A, VkRect2D B) {
    if (A.extent.width == 0 || A.extent.height == 0) return false;

    return A.offset.x <= B.offset.x && A.offset.y <= B.offset.y &&
           A.offset.x + static_cast<int32_t>(A.extent.width) >= B.offset.x + static_cast<int32_t>(B.extent.width) &&
           A.offset.y + static_cast<int32_t>(A.extent.height) >= B.offset.y + static_cast<int32_t>(B.extent.height);
}

static VkRect2D intersectBlurRegions(VkRect2D A, VkRect2D B) {
    int32_t x0 = std::max(A.offset.x, B.offset.x);
    int32_t y0 = std::max(A.offset.y, B.offset.y);

    int32_t x1 = std::min(A.offset.x + static_cast<int32_t>(A.extent.width), B.offset.x + static_cast<int32_t>(B.extent.width));
    int32_t y1 = std::min(A.offset.y + static_cast<int32_t>(A.extent.height), B.offset.y + static_cast<int32_t>(B.extent.height));

    if (x1 <= x0 || y1 <= y0) return {};

    return {{x0, y0}, {static_cast<uint32_t>(x1 - x0), static_cast<uint32_t>(y1 - y0)}};
}

static VkRect2D getAffectedDestinationRegion(VkRect2D sourceRegion, VkExtent2D sourceExtent, VkExtent2D destinationExtent) {
    if (sourceRegion.extent.width == 0 || sourceRegion.extent.height == 0) return {};

    double sx = static_cast<double>(destinationExtent.width) / sourceExtent.width;
    double sy = static_cast<double>(destinationExtent.height) / sourceExtent.height;

    constexpr int32_t halo = 2;

    int32_t x0 = static_cast<int32_t>(std::floor((sourceRegion.offset.x - halo) * sx));
    int32_t y0 = static_cast<int32_t>(std::floor((sourceRegion.offset.y - halo) * sy));
    int32_t x1 = static_cast<int32_t>(std::ceil((sourceRegion.offset.x + static_cast<int32_t>(sourceRegion.extent.width) + halo) * sx));
    int32_t y1 = static_cast<int32_t>(std::ceil((sourceRegion.offset.y + static_cast<int32_t>(sourceRegion.extent.height) + halo) * sy));

    x0 = std::clamp(x0, 0, static_cast<int32_t>(destinationExtent.width));
    y0 = std::clamp(y0, 0, static_cast<int32_t>(destinationExtent.height));
    x1 = std::clamp(x1, 0, static_cast<int32_t>(destinationExtent.width));
    y1 = std::clamp(y1, 0, static_cast<int32_t>(destinationExtent.height));

    return {{x0, y0}, {static_cast<uint32_t>(x1 - x0), static_cast<uint32_t>(y1 - y0)}};
}

void Application::markBackdropDirty(const RenderLayer& layer) {
    for (uint32_t index : layer.elements) {
        glm::vec4 bounds = getDrawBounds(EM.gpuData(index));

        if (bounds.z <= bounds.x || bounds.w <= bounds.y) continue;

        VkRect2D region = {
            {static_cast<int32_t>(bounds.x), static_cast<int32_t>(bounds.y)},
            {static_cast<uint32_t>(bounds.z - bounds.x), static_cast<uint32_t>(bounds.w - bounds.y)}
        };

        dirtyBackdropRegion = mergeBlurRegions(dirtyBackdropRegion, region);
    }
}

Application::BackdropPlan Application::planBackdropBlur(uint32_t slot, uint32_t mask, VkRect2D outputRegion, VkRect2D validRegion, VkRect2D dirtyRegion) const {
    BackdropPlan plan{};
    plan.mask = mask;

    const auto& targets = blurTargets[slot];
    auto& regions = plan.regions;

    static constexpr uint32_t finalPasses[4] = {4, 6, 9, 13};

    // INITIALISE REQUIRED OUTPUT REGIONS
    VkExtent2D fullExtent = swapChain->getExtent();

    for (uint32_t level = 0; level < 4; level++) {
        if ((mask & (1u << level)) == 0u) continue;

        VkExtent2D outputExtent = targets.output[level].extent;

        if (outputExtent.width == fullExtent.width && outputExtent.height == fullExtent.height) {
            regions[finalPasses[level]] = outputRegion;
        }
        else {
            regions[finalPasses[level]] = getRequiredSourceRegion(outputRegion, fullExtent, outputExtent);
        }
    }

    // PROPAGATE THROUGH DEPENDENCIES
    for (int32_t i = 13; i >= 0; i--) {
        const auto& region = regions[i];
        if (region.extent.width == 0 || region.extent.height == 0) continue;

        int32_t parent = targets.passes[i].sourcePass;
        if (parent < 0) continue;

        VkRect2D required = getRequiredSourceRegion(region, targets.passes[i].extent, targets.passes[parent].extent);
        regions[parent] = mergeBlurRegions(regions[parent], required);
    }

    // BACKDROP CAPTURE REGION
    plan.captureRegion = outputRegion;

    if (regions[0].extent.width > 0 && regions[0].extent.height > 0) {
        VkRect2D blurSource = getRequiredSourceRegion(regions[0], targets.passes[0].extent, fullExtent);
        plan.captureRegion = mergeBlurRegions(plan.captureRegion, blurSource);
    }

    plan.copyRegion = plan.captureRegion;

    if (containsBlurRegion(validRegion, plan.captureRegion)) {
        plan.copyRegion = intersectBlurRegions(plan.captureRegion, dirtyRegion);
    }

    return plan;
}

bool Application::recordBackdropBlur(VkCommandBuffer commandBuffer, const BackdropPlan& plan) {
    const auto& targets = blurTargets[activeBackdropSlot];

    uint32_t passIndex = 0;
    static constexpr const char* passNames[] = {
        "Blur 01 - Downsample 1",
        "Blur 02 - Downsample 2",
        "Blur 03 - Downsample 3",
        "Blur 04 - Downsample 4",
        "Blur 05 - Level 1 final",
        "Blur 06 - Level 2 intermediate",
        "Blur 07 - Level 2 final",
        "Blur 08 - Level 3 intermediate 1",
        "Blur 09 - Level 3 intermediate 2",
        "Blur 10 - Level 3 final",
        "Blur 11 - Level 4 intermediate 1",
        "Blur 12 - Level 4 intermediate 2",
        "Blur 13 - Level 4 intermediate 3",
        "Blur 14 - Level 4 final"
    };

    static constexpr uint32_t passLevels[14] = {
        1, 2, 3, 4,
        1,
        2, 2,
        3, 3, 3,
        4, 4, 4, 4
    };

    const uint32_t mask = plan.mask;
    const auto& regions = plan.regions;
    const auto& captureRegion = plan.captureRegion;
    const auto& copyRegion = plan.copyRegion;
    const VkExtent2D fullExtent = swapChain->getExtent();
    
    bool backdropUpdated = copyRegion.extent.width > 0 && copyRegion.extent.height > 0;
    if (detailedGPUProfile) {
        auto& workload = frameWorkloads[currentFrame];

        workload.captureRequests++;

        if (backdropUpdated) {
            workload.captures++;
            workload.capturePixels += uint64_t(copyRegion.extent.width) * copyRegion.extent.height;
        }
    }
    if (backdropUpdated) {
        captureBackdrop(commandBuffer, copyRegion);
        markGPUStage(commandBuffer, "Backdrop capture");
    }

    validBackdropRegion = captureRegion;
    dirtyBackdropRegion = {};

    // PARTIAL BLUR REGENERATION
    std::array<VkRect2D, 14> updatedBlurRegions{};
    std::array<bool, 14> preserveBlurContents{};
    for (uint32_t i = 0; i < 14; i++) {
        VkRect2D required = regions[i];
        if (required.extent.width == 0 || required.extent.height == 0) {
            validBlurRegions[i] = {};
            continue;
        }

        const auto& pass = targets.passes[i];
        int32_t parent = pass.sourcePass;
        VkRect2D sourceUpdate = parent < 0 ? copyRegion : updatedBlurRegions[parent];
        VkExtent2D sourceExtent = parent < 0 ? fullExtent : targets.passes[parent].extent;
        bool reusable = containsBlurRegion(validBlurRegions[i], required);
        VkRect2D update = required;
        if (reusable) {
            VkRect2D affected = getAffectedDestinationRegion(sourceUpdate, sourceExtent, pass.extent);
            update = intersectBlurRegions(required, affected);
        }
        if (detailedGPUProfile && reusable && (update.extent.width == 0 || update.extent.height == 0)) {
            frameWorkloads[currentFrame].blur[i].skipped++;
        }
        preserveBlurContents[i] = reusable;
        updatedBlurRegions[i] = update;
        validBlurRegions[i] = required;
    }

    if (mask == 0u) return backdropUpdated;
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, blurPipeline);
    for (const auto& pass : targets.passes) {
        const uint32_t index = passIndex++;
        if (index < 4u) {
            if ((mask >> index) == 0u) continue;
        }
        else {
            if ((mask & (1u << (passLevels[index] - 1u))) == 0u) continue;
        }

        // REGION-SPECIFIC DISPATCH
        bool finalPass = index == 4u || index == 6u || index == 9u || index == 13u;
        VkRect2D region = updatedBlurRegions[index];
        if (region.extent.width == 0 || region.extent.height == 0) continue;
        std::array<uint32_t, 5> params = {
            pass.upsample == 0u ? 2u : 3u,
            static_cast<uint32_t>(region.offset.x),
            static_cast<uint32_t>(region.offset.y),
            region.extent.width,
            region.extent.height
        };

        // PREPARE DESTINATION IMAGE
        VkImageMemoryBarrier barrier{};
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.oldLayout = preserveBlurContents[index] ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
        barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = pass.destination;
        barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        barrier.srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

        // EXECUTE BLUR PASS
        vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, blurLayout, 0, 1, &pass.descriptorSet, 0, nullptr);
        vkCmdPushConstants(commandBuffer, blurLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(params), params.data());
        uint32_t groupsX = (region.extent.width + 7) / 8;
        uint32_t groupsY = (region.extent.height + 7) / 8;
        vkCmdDispatch(commandBuffer, groupsX, groupsY, 1);
        if (detailedGPUProfile) {
            auto& workload = frameWorkloads[currentFrame].blur[index];
            workload.dispatches++;
            workload.pixels += uint64_t(region.extent.width) * region.extent.height;
            workload.workgroups += uint64_t(groupsX) * groupsY;
        }

        // MAKE RESULT AVAILABLE FOR SAMPLING
        barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

        markGPUStage(commandBuffer, passNames[index]);
    }
    return backdropUpdated;
}

void Application::bakeMaterialMap(Texture& target, VkExtent2D extent, VkPipeline pipeline, VkSamplerAddressMode addressV) {
    VkDevice logicalDevice = device->getDevice();

    auto check = [](VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Material map generation failed: " + std::to_string(result));
    };

    target = createStorageTexture(extent);

    VkSamplerCreateInfo sampler{};
    sampler.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sampler.magFilter = VK_FILTER_LINEAR;
    sampler.minFilter = VK_FILTER_LINEAR;
    sampler.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    sampler.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    sampler.addressModeV = addressV;
    sampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sampler.maxLod = 0.0f;

    check(vkCreateSampler(logicalDevice, &sampler, nullptr, &target.sampler));

    std::array<VkDescriptorPoolSize, 2> sizes{};

    sizes[0] = {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1};
    sizes[1] = {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1};

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.maxSets = 1;
    poolInfo.poolSizeCount = 2;
    poolInfo.pPoolSizes = sizes.data();

    VkDescriptorPool pool;
    check(vkCreateDescriptorPool(logicalDevice, &poolInfo, nullptr, &pool));

    VkDescriptorSetAllocateInfo allocation{};
    allocation.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocation.descriptorPool = pool;
    allocation.descriptorSetCount = 1;
    allocation.pSetLayouts = &blurSetLayout;

    VkDescriptorSet set;
    check(vkAllocateDescriptorSets(logicalDevice, &allocation, &set));

    VkDescriptorImageInfo src{};
    src.sampler = environmentTexture.sampler;
    src.imageView = environmentTexture.view;
    src.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    VkDescriptorImageInfo dst{};
    dst.imageView = target.view;
    dst.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

    std::array<VkWriteDescriptorSet, 2> writes{};

    writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[0].dstSet = set;
    writes[0].dstBinding = 0;
    writes[0].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    writes[0].descriptorCount = 1;
    writes[0].pImageInfo = &src;

    writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[1].dstSet = set;
    writes[1].dstBinding = 1;
    writes[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    writes[1].descriptorCount = 1;
    writes[1].pImageInfo = &dst;

    vkUpdateDescriptorSets(logicalDevice, 2, writes.data(), 0, nullptr);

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
    barrier.image = target.image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;

    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, blurLayout, 0, 1, &set, 0, nullptr);

    vkCmdDispatch(cmd, (extent.width + 7u) / 8u, (extent.height + 7u) / 8u, 1);

    barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    check(vkEndCommandBuffer(cmd));

    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &cmd;

    check(vkQueueSubmit(device->getGraphicsQueue(), 1, &submit, VK_NULL_HANDLE));
    check(vkQueueWaitIdle(device->getGraphicsQueue()));

    vkFreeCommandBuffers(logicalDevice, commandPool, 1, &cmd);
    vkDestroyDescriptorPool(logicalDevice, pool, nullptr);
}
