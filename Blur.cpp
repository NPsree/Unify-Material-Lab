#include "Common.h"

Texture Application::createBlurTarget(VkExtent2D extent) {
    Texture texture{};
    texture.extent = extent;

    VkDevice logicalDevice = device->getDevice();

    VkImageCreateInfo imageInfo{};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.extent = {extent.width, extent.height, 1};
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.format = VK_FORMAT_R16G16B16A16_SFLOAT;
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
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = imageInfo.format;
    viewInfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

    if (vkCreateImageView(logicalDevice, &viewInfo, nullptr, &texture.view) != VK_SUCCESS)
        throw std::runtime_error("Failed to create blur image view!");

    return texture;
}

void Application::createBlurTargets() {
    VkExtent2D fullExtent = swapChain->getExtent();

    for (auto& targets : blurTargets) {
        VkExtent2D extent = fullExtent;

        // DOWNSAMPLE AND OUTPUT TARGETS

        for (uint32_t i = 0; i < 4; i++) {
            extent.width = std::max(1u, extent.width / 2);
            extent.height = std::max(1u, extent.height / 2);

            targets.down[i] = createBlurTarget(extent);
            targets.output[i] = createBlurTarget(fullExtent);
        }

        // INTERMEDIATE UPSAMPLE TARGETS

        uint32_t tempIndex = 0;

        for (int depth = 1; depth <= 4; depth++) {
            for (int level = depth - 1; level > 0; level--) {
                targets.intermediate[tempIndex++] = createBlurTarget(targets.down[level - 1].extent);
            }
        }
    }

    std::cout << "Blur targets: " << blurTargets.size() << " x 14 images | " << fullExtent.width << " x " << fullExtent.height << '\n';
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
    pushRange.size = sizeof(uint32_t);

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts = &blurSetLayout;
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges = &pushRange;

    check(vkCreatePipelineLayout(logicalDevice, &pipelineLayoutInfo, nullptr, &blurLayout));

    std::ifstream file(UNIFY_SHADER_DIR "/blur.spv", std::ios::ate | std::ios::binary);

    if (!file)
        throw std::runtime_error("Failed to open blur.spv!");

    auto size = static_cast<std::streamsize>(file.tellg());

    if (size <= 0 || size % 4 != 0)
        throw std::runtime_error("Invalid blur shader size!");

    std::vector<uint32_t> code(static_cast<size_t>(size) / sizeof(uint32_t));

    file.seekg(0);

    if (!file.read(reinterpret_cast<char*>(code.data()), size))
        throw std::runtime_error("Failed to read blur shader!");

    file.close();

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

    check(vkCreateComputePipelines(logicalDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &blurPipeline));

    vkDestroyShaderModule(logicalDevice, module, nullptr);

}

void Application::generateBackgroundBlur() {
    VkDevice logicalDevice = device->getDevice();

    auto check = [](VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Vulkan blur operation failed: " + std::to_string(result));
    };

    std::array<Texture, 4> down{};
    std::array<Texture, 6> intermediate{};

    VkExtent2D extent = backgroundTexture.extent;

    for (uint32_t i = 0; i < 4; i++) {
        extent.width = std::max(1u, extent.width / 2);
        extent.height = std::max(1u, extent.height / 2);

        down[i] = createBlurTarget(extent);
        blurTextures[i] = createBlurTarget(backgroundTexture.extent);
    }

    constexpr uint32_t passCount = 14;

    std::array<VkDescriptorPoolSize, 2> poolSizes{};

    poolSizes[0].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    poolSizes[0].descriptorCount = passCount;

    poolSizes[1].type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    poolSizes[1].descriptorCount = passCount;

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.maxSets = passCount;
    poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
    poolInfo.pPoolSizes = poolSizes.data();

    VkDescriptorPool pool;
    check(vkCreateDescriptorPool(logicalDevice, &poolInfo, nullptr, &pool));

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

    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, blurPipeline);

    auto runPass = [&](const Texture& src, Texture& dst, uint32_t upsample) {
        VkDescriptorSetAllocateInfo allocation{};
        allocation.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        allocation.descriptorPool = pool;
        allocation.descriptorSetCount = 1;
        allocation.pSetLayouts = &blurSetLayout;

        VkDescriptorSet set;
        check(vkAllocateDescriptorSets(logicalDevice, &allocation, &set));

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

        VkImageMemoryBarrier barrier{};
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = dst.image;
        barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;

        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, blurLayout, 0, 1, &set, 0, nullptr);

        vkCmdPushConstants(cmd, blurLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(uint32_t), &upsample);

        vkCmdDispatch(cmd, (dst.extent.width + 7) / 8, (dst.extent.height + 7) / 8, 1);

        barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
    };

    for (uint32_t i = 0; i < 4; i++) {
        const Texture& src = i == 0 ? backgroundTexture : down[i - 1];

        runPass(src, down[i], 0);
    }

    uint32_t tempIndex = 0;

    for (int depth = 1; depth <= 4; depth++) {
        const Texture* src = &down[depth - 1];

        for (int level = depth - 1; level >= 0; level--) {
            Texture* dst;

            if (level == 0) {
                dst = &blurTextures[depth - 1];
            }
            else {
                dst = &intermediate[tempIndex++];
                *dst = createBlurTarget(down[level - 1].extent);
            }

            runPass(*src, *dst, 1);

            src = dst;
        }
    }

    check(vkEndCommandBuffer(cmd));

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &cmd;

    check(vkQueueSubmit(device->getGraphicsQueue(), 1, &submitInfo, VK_NULL_HANDLE));
    check(vkQueueWaitIdle(device->getGraphicsQueue()));

    vkFreeCommandBuffers(logicalDevice, commandPool, 1, &cmd);

    vkDestroyDescriptorPool(logicalDevice, pool, nullptr);

    for (auto& texture : down)
        destroyTexture(texture);

    for (auto& texture : intermediate)
        destroyTexture(texture);

    std::cout << "Dual Kawase blur: 4 levels generated using 14 compute passes\n";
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
    constexpr uint32_t setCount = passCount * MAX_FRAMES_IN_FLIGHT;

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

    for (uint32_t frame = 0; frame < MAX_FRAMES_IN_FLIGHT; frame++) {
        auto& targets = blurTargets[frame];

        std::array<VkDescriptorSetLayout, passCount> layouts{};
        layouts.fill(blurSetLayout);

        std::array<VkDescriptorSet, passCount> sets{};

        VkDescriptorSetAllocateInfo allocation{};
        allocation.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        allocation.descriptorPool = blurDescriptorPool;
        allocation.descriptorSetCount = passCount;
        allocation.pSetLayouts = layouts.data();

        if (vkAllocateDescriptorSets(logicalDevice, &allocation, sets.data()) != VK_SUCCESS) throw std::runtime_error("Failed to allocate blur descriptor sets!");

        uint32_t passIndex = 0;

        auto registerPass = [&](const Texture& src, const Texture& dst, uint32_t upsample) {
            VkDescriptorSet set = sets[passIndex];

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

            targets.passes[passIndex++] = {set, dst.image, dst.extent, upsample};
        };

        // DOWNSAMPLE PASSES

        for (uint32_t i = 0; i < 4; i++) {
            const Texture& src = i == 0 ? backdropTextures[frame] : targets.down[i - 1];

            registerPass(src, targets.down[i], 0);
        }

        // UPSAMPLE PASSES

        uint32_t tempIndex = 0;

        for (int depth = 1; depth <= 4; depth++) {
            const Texture* src = &targets.down[depth - 1];

            for (int level = depth - 1; level >= 0; level--) {
                const Texture* dst = level == 0 ? &targets.output[depth - 1] : &targets.intermediate[tempIndex++];

                registerPass(*src, *dst, 1);

                src = dst;
            }
        }

        if (passIndex != passCount || tempIndex != targets.intermediate.size()) throw std::runtime_error("Invalid blur pass configuration!");
    }

    std::cout << "Blur descriptor sets: " << setCount << '\n';
}

void Application::destroyBlurDescriptors() {
    vkDestroyDescriptorPool(device->getDevice(), blurDescriptorPool, nullptr);

    blurDescriptorPool = VK_NULL_HANDLE;

    for (auto& targets : blurTargets) targets.passes = {};
}

void Application::recordBackdropBlur(VkCommandBuffer commandBuffer) {
    const auto& targets = blurTargets[currentFrame];

    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, blurPipeline);

    for (const auto& pass : targets.passes) {

        // PREPARE DESTINATION IMAGE

        VkImageMemoryBarrier barrier{};
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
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

        vkCmdPushConstants(commandBuffer, blurLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(uint32_t), &pass.upsample);

        vkCmdDispatch(commandBuffer, (pass.extent.width + 7) / 8, (pass.extent.height + 7) / 8, 1);

        // MAKE RESULT AVAILABLE FOR SAMPLING

        barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

        vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
    }
}
