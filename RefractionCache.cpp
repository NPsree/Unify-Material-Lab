#include "Common.h"

void Application::createRefractionCache() {
    const char* resolutionEnv = std::getenv("UNIFY_REFRACTION_RESOLUTION");
    if (resolutionEnv) refractionResolution = std::clamp(static_cast<uint32_t>(std::strtoul(resolutionEnv, nullptr, 10)), 64u, 2048u);

    uint32_t layers = 1;
    if (opticalCacheEnabled) {
        VkPhysicalDeviceProperties props{};
        vkGetPhysicalDeviceProperties(device->getPhysicalDevice(), &props);
        if (materials.size() > props.limits.maxImageArrayLayers) throw std::runtime_error("Optical cache exceeds array layer limit");
        layers = std::max(1u, static_cast<uint32_t>(materials.size()));
    }
    VkExtent2D extent = {refractionResolution, opticalCacheEnabled ? 1u : refractionResolution};
    refractionTexture = createStorageTexture(extent, layers, VK_IMAGE_VIEW_TYPE_2D_ARRAY);

    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.maxLod = 0.0f;

    if (vkCreateSampler(device->getDevice(), &samplerInfo, nullptr, &refractionTexture.sampler) != VK_SUCCESS) throw std::runtime_error("Failed to create refraction sampler!");
    std::cout << (opticalCacheEnabled ? "Optical LUT: " : "Refraction LUT: ") << extent.width << " x " << extent.height << " x " << layers << '\n';
}

void Application::destroyRefractionCache() {
    destroyTexture(refractionTexture);
}

void Application::createRefractionPipeline() {
    VkDevice logicalDevice = device->getDevice();

    auto check = [](VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Vulkan refraction operation failed: " + std::to_string(result));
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

    check(vkCreateDescriptorSetLayout(logicalDevice, &layoutInfo, nullptr, &refractionSetLayout));

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts = &refractionSetLayout;
    VkPushConstantRange range{VK_SHADER_STAGE_COMPUTE_BIT, 0, 32};
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges = &range;

    check(vkCreatePipelineLayout(logicalDevice, &pipelineLayoutInfo, nullptr, &refractionLayout));

    std::ifstream file(UNIFY_SHADER_DIR "/refraction.spv", std::ios::ate | std::ios::binary);
    if (!file) throw std::runtime_error("Failed to open refraction.spv!");

    auto size = static_cast<std::streamsize>(file.tellg());
    if (size <= 0 || size % 4 != 0) throw std::runtime_error("Invalid refraction shader size!");

    std::vector<uint32_t> code(static_cast<size_t>(size) / sizeof(uint32_t));

    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(code.data()), size)) throw std::runtime_error("Failed to read refraction shader!");

    VkShaderModuleCreateInfo moduleInfo{};
    moduleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    moduleInfo.codeSize = static_cast<size_t>(size);
    moduleInfo.pCode = code.data();

    VkShaderModule module;
    check(vkCreateShaderModule(logicalDevice, &moduleInfo, nullptr, &module));

    VkComputePipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    pipelineInfo.layout = refractionLayout;
    pipelineInfo.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pipelineInfo.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    pipelineInfo.stage.module = module;
    pipelineInfo.stage.pName = "main";

    VkResult result = vkCreateComputePipelines(logicalDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &refractionPipeline);

    vkDestroyShaderModule(logicalDevice, module, nullptr);
    check(result);

    std::cout << "Refraction compute pipeline created\n";
}

void Application::destroyRefractionPipeline() {
    VkDevice logicalDevice = device->getDevice();

    vkDestroyPipeline(logicalDevice, refractionPipeline, nullptr);
    vkDestroyPipelineLayout(logicalDevice, refractionLayout, nullptr);
    vkDestroyDescriptorSetLayout(logicalDevice, refractionSetLayout, nullptr);

    refractionPipeline = VK_NULL_HANDLE;
    refractionLayout = VK_NULL_HANDLE;
    refractionSetLayout = VK_NULL_HANDLE;
}

void Application::generateRefractionCache() {
    VkDevice logicalDevice = device->getDevice();

    auto check = [](VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Refraction cache generation failed: " + std::to_string(result));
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
    allocInfo.pSetLayouts = &refractionSetLayout;

    VkDescriptorSet descriptorSet;
    check(vkAllocateDescriptorSets(logicalDevice, &allocInfo, &descriptorSet));

    VkDescriptorImageInfo imageInfo{};
    imageInfo.imageView = refractionTexture.view;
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
    barrier.image = refractionTexture.image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, VK_REMAINING_ARRAY_LAYERS};

    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.srcAccessMask = 0;
    barrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;

    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, refractionPipeline);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, refractionLayout, 0, 1, &descriptorSet, 0, nullptr);

    uint32_t groups = (refractionResolution + 7u) / 8u;

    if (opticalCacheEnabled) {
        for (const auto& row : opticalRows) {
            vkCmdPushConstants(cmd, refractionLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 32, row.data());
            vkCmdDispatch(cmd, groups, 1, 1);
        }
    }
    else {
        const std::array<float, 8> legacy{};
        vkCmdPushConstants(cmd, refractionLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 32, legacy.data());
        vkCmdDispatch(cmd, groups, groups, 1);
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

    std::cout << (opticalCacheEnabled ? "Optical LUT generated\n" : "Universal refraction LUT generated\n");
}
