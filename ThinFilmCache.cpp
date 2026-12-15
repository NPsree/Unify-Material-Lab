#include "Common.h"

void Application::createThinFilmCache() {
    thinFilmLayerCount = std::max(1u, static_cast<uint32_t>(thinFilmParameters.size()));

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(device->getPhysicalDevice(), &properties);

    if (thinFilmLayerCount > properties.limits.maxImageArrayLayers) throw std::runtime_error("Insufficient thin-film texture layers!");

    VkExtent2D extent = {thinFilmResolution, thinFilmResolution};

    thinFilmTexture = createStorageTexture(extent, thinFilmLayerCount, VK_IMAGE_VIEW_TYPE_2D_ARRAY);

    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.maxLod = 0.0f;

    if (vkCreateSampler(device->getDevice(), &samplerInfo, nullptr, &thinFilmTexture.sampler) != VK_SUCCESS) throw std::runtime_error("Failed to create thin-film sampler!");

    std::cout << "Thin-film cache: " << thinFilmLayerCount << " layers | " << thinFilmResolution << " x " << thinFilmResolution << '\n';
}

void Application::destroyThinFilmCache() {
    destroyTexture(thinFilmTexture);
    thinFilmParameters.clear();
    thinFilmLayerCount = 0;
}

void Application::createThinFilmPipeline() {
    VkDevice logicalDevice = device->getDevice();

    auto check = [](VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Vulkan thin-film operation failed: " + std::to_string(result));
    };

    std::array<VkDescriptorSetLayoutBinding, 3> bindings{};

    bindings[0].binding = 1;
    bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    bindings[0].descriptorCount = 1;
    bindings[0].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    bindings[1].binding = 10;
    bindings[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    bindings[1].descriptorCount = 1;
    bindings[1].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    bindings[2].binding = 16;
    bindings[2].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    bindings[2].descriptorCount = 1;
    bindings[2].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = static_cast<uint32_t>(bindings.size());
    layoutInfo.pBindings = bindings.data();

    check(vkCreateDescriptorSetLayout(logicalDevice, &layoutInfo, nullptr, &thinFilmSetLayout));

    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    pushRange.offset = 0;
    pushRange.size = sizeof(ThinFilmParameters);

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts = &thinFilmSetLayout;
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges = &pushRange;

    check(vkCreatePipelineLayout(logicalDevice, &pipelineLayoutInfo, nullptr, &thinFilmLayout));

    std::ifstream file(UNIFY_SHADER_DIR "/thinFilm.spv", std::ios::ate | std::ios::binary);
    if (!file) throw std::runtime_error("Failed to open thinFilm.spv!");

    auto size = static_cast<std::streamsize>(file.tellg());
    if (size <= 0 || size % 4 != 0) throw std::runtime_error("Invalid thin-film shader size!");

    std::vector<uint32_t> code(static_cast<size_t>(size) / sizeof(uint32_t));

    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(code.data()), size)) throw std::runtime_error("Failed to read thin-film shader!");

    VkShaderModuleCreateInfo moduleInfo{};
    moduleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    moduleInfo.codeSize = static_cast<size_t>(size);
    moduleInfo.pCode = code.data();

    VkShaderModule module;
    check(vkCreateShaderModule(logicalDevice, &moduleInfo, nullptr, &module));

    VkComputePipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    pipelineInfo.layout = thinFilmLayout;
    pipelineInfo.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pipelineInfo.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    pipelineInfo.stage.module = module;
    pipelineInfo.stage.pName = "main";

    VkResult result = vkCreateComputePipelines(logicalDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &thinFilmPipeline);

    vkDestroyShaderModule(logicalDevice, module, nullptr);
    check(result);

    std::cout << "Thin-film compute pipeline created\n";
}

void Application::destroyThinFilmPipeline() {
    VkDevice logicalDevice = device->getDevice();

    vkDestroyPipeline(logicalDevice, thinFilmPipeline, nullptr);
    vkDestroyPipelineLayout(logicalDevice, thinFilmLayout, nullptr);
    vkDestroyDescriptorSetLayout(logicalDevice, thinFilmSetLayout, nullptr);

    thinFilmPipeline = VK_NULL_HANDLE;
    thinFilmLayout = VK_NULL_HANDLE;
    thinFilmSetLayout = VK_NULL_HANDLE;
}

void Application::generateThinFilmCache() {
    VkDevice logicalDevice = device->getDevice();

    auto check = [](VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Thin-film generation failed: " + std::to_string(result));
    };

    std::array<VkDescriptorPoolSize, 3> poolSizes{{
        {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1},
        {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1},
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1}
    }};

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
    poolInfo.pPoolSizes = poolSizes.data();
    poolInfo.maxSets = 1;

    VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
    check(vkCreateDescriptorPool(logicalDevice, &poolInfo, nullptr, &descriptorPool));

    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = descriptorPool;
    allocInfo.descriptorSetCount = 1;
    allocInfo.pSetLayouts = &thinFilmSetLayout;

    VkDescriptorSet descriptorSet;
    check(vkAllocateDescriptorSets(logicalDevice, &allocInfo, &descriptorSet));

    VkDescriptorImageInfo imageInfo{};
    imageInfo.imageView = thinFilmTexture.view;
    imageInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

    VkDescriptorBufferInfo spectralInfo{};
    spectralInfo.buffer = spectralBuffer;
    spectralInfo.range = spectralBufferSize;

    VkDescriptorBufferInfo spectralPoolInfo{};
    spectralPoolInfo.buffer = spectralPoolBuffer;
    spectralPoolInfo.range = SPECTRAL_POOL_SIZE;

    std::array<VkWriteDescriptorSet, 3> writes{};

    for (auto& write : writes) {
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = descriptorSet;
        write.descriptorCount = 1;
    }

    writes[0].dstBinding = 1;
    writes[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    writes[0].pImageInfo = &imageInfo;

    writes[1].dstBinding = 10;
    writes[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    writes[1].pBufferInfo = &spectralInfo;

    writes[2].dstBinding = 16;
    writes[2].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    writes[2].pBufferInfo = &spectralPoolInfo;

    vkUpdateDescriptorSets(logicalDevice, static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);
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
    barrier.image = thinFilmTexture.image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, thinFilmLayerCount};

    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.srcAccessMask = 0;
    barrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;

    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
    if (!thinFilmParameters.empty()) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, thinFilmPipeline);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, thinFilmLayout, 0, 1, &descriptorSet, 0, nullptr);

        uint32_t groups = (thinFilmResolution + 7u) / 8u;

        for (const auto& params : thinFilmParameters) {
            vkCmdPushConstants(cmd, thinFilmLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(ThinFilmParameters), &params);
            vkCmdDispatch(cmd, groups, groups, 1);
        }
    }

    barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    check(vkEndCommandBuffer(cmd));

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &cmd;

    check(vkQueueSubmit(device->getGraphicsQueue(), 1, &submitInfo, VK_NULL_HANDLE));
    check(vkQueueWaitIdle(device->getGraphicsQueue()));

    vkFreeCommandBuffers(logicalDevice, commandPool, 1, &cmd);
    vkDestroyDescriptorPool(logicalDevice, descriptorPool, nullptr);

    std::cout << "Thin-film LUTs generated: " << thinFilmParameters.size() << '\n';
}


