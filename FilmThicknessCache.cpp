#include "Common.h"

void Application::createFilmThicknessCache() {
    filmThicknessInitialized.fill(false);
    filmThicknessParameters.clear();

    const char* resolution = std::getenv("UNIFY_FILM_THICKNESS_RESOLUTION");

    if (resolution) filmThicknessResolution = static_cast<uint32_t>(std::clamp(std::strtoul(resolution, nullptr, 10), 64ul, 1024ul));

    filmThicknessLayerCount = std::max(1u, static_cast<uint32_t>(EM.count()) * 2u);

    for (auto& history : filmThicknessHistory) history.assign(filmThicknessLayerCount, FilmThicknessCacheState{});
    filmThicknessLayerCount *= filmAnimationPlanes;
    filmThicknessGenerated = 0;
    filmThicknessReused = 0;

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(device->getPhysicalDevice(), &properties);

    if (filmThicknessLayerCount > properties.limits.maxImageArrayLayers) throw std::runtime_error("Insufficient film thickness texture layers!");

    VkExtent2D extent = {filmThicknessResolution, filmThicknessResolution};

    for (auto& texture : filmThicknessTextures) {
        VkFormat format = filmAnimationPlanes > 1u ? VK_FORMAT_R16G16_SFLOAT : VK_FORMAT_R16_SFLOAT;
        texture = createStorageTexture(extent, filmThicknessLayerCount, VK_IMAGE_VIEW_TYPE_2D_ARRAY, format);

        VkSamplerCreateInfo samplerInfo{};
        samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        samplerInfo.magFilter = VK_FILTER_LINEAR;
        samplerInfo.minFilter = VK_FILTER_LINEAR;
        samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.maxLod = 0.0f;

        if (vkCreateSampler(device->getDevice(), &samplerInfo, nullptr, &texture.sampler) != VK_SUCCESS) throw std::runtime_error("Failed to create film thickness sampler!");
    }

    std::cout << "Film thickness cache: " << MAX_FRAMES_IN_FLIGHT << " x " << filmThicknessLayerCount << " layers | " << filmThicknessResolution << " x " << filmThicknessResolution << '\n';
}

void Application::destroyFilmThicknessCache() {
    for (auto& texture : filmThicknessTextures) destroyTexture(texture);

    uint64_t total = filmThicknessGenerated + filmThicknessReused;
    double reuseRate = total > 0 ? 100.0 * static_cast<double>(filmThicknessReused) / total : 0.0;

    std::cout << "\n========== FILM THICKNESS CACHE ==========\n";
    std::cout << "Fields generated: " << filmThicknessGenerated << '\n';
    std::cout << "Fields reused: " << filmThicknessReused << '\n';
    std::cout << "Cache reuse rate: " << reuseRate << "%\n";
    std::cout << "==========================================\n";

    filmThicknessLayerCount = 0;
}

void Application::createFilmThicknessPipeline() {
    VkDevice logicalDevice = device->getDevice();
    auto check = [](VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Vulkan filmThickness operation failed: " + std::to_string(result));
    };

    std::array<VkDescriptorSetLayoutBinding, 1> bindings{};

    bindings[0].binding = 1;
    bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    bindings[0].descriptorCount = 1;
    bindings[0].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = static_cast<uint32_t>(bindings.size());
    layoutInfo.pBindings = bindings.data();

    check(vkCreateDescriptorSetLayout(logicalDevice, &layoutInfo, nullptr, &filmThicknessSetLayout));

    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    pushRange.offset = 0;
    pushRange.size = sizeof(FilmThicknessParameters);

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts = &filmThicknessSetLayout;
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges = &pushRange;

    check(vkCreatePipelineLayout(logicalDevice, &pipelineLayoutInfo, nullptr, &filmThicknessLayout));

    const char* path = filmAnimationPlanes > 1u ? UNIFY_SHADER_DIR "/filmThicknessAnimated.spv" : UNIFY_SHADER_DIR "/filmThickness.spv";
    std::ifstream file(path, std::ios::ate | std::ios::binary);
    if (!file) throw std::runtime_error("Failed to open filmThickness.spv!");

    auto size = static_cast<std::streamsize>(file.tellg());
    if (size <= 0 || size % 4 != 0) throw std::runtime_error("Invalid filmThickness shader size!");

    std::vector<uint32_t> code(static_cast<size_t>(size) / sizeof(uint32_t));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(code.data()), size)) throw std::runtime_error("Failed to read filmThickness shader!");

    VkShaderModuleCreateInfo moduleInfo{};
    moduleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    moduleInfo.codeSize = static_cast<size_t>(size);
    moduleInfo.pCode = code.data();

    VkShaderModule module;
    check(vkCreateShaderModule(logicalDevice, &moduleInfo, nullptr, &module));

    VkComputePipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    pipelineInfo.layout = filmThicknessLayout;
    pipelineInfo.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pipelineInfo.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    pipelineInfo.stage.module = module;
    pipelineInfo.stage.pName = "main";

    VkResult result = vkCreateComputePipelines(logicalDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &filmThicknessPipeline);
    vkDestroyShaderModule(logicalDevice, module, nullptr);
    check(result);

    std::cout << "Film thickness compute pipeline created\n";
}

void Application::destroyFilmThicknessPipeline() {
    VkDevice logicalDevice = device->getDevice();

    vkDestroyPipeline(logicalDevice, filmThicknessPipeline, nullptr);
    vkDestroyPipelineLayout(logicalDevice, filmThicknessLayout, nullptr);
    vkDestroyDescriptorSetLayout(logicalDevice, filmThicknessSetLayout, nullptr);

    filmThicknessPipeline = VK_NULL_HANDLE;
    filmThicknessLayout = VK_NULL_HANDLE;
    filmThicknessSetLayout = VK_NULL_HANDLE;
}

void Application::createFilmThicknessDescriptors() {
    VkDevice logicalDevice = device->getDevice();

    VkDescriptorPoolSize poolSize{};
    poolSize.type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    poolSize.descriptorCount = MAX_FRAMES_IN_FLIGHT;

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = 1;
    poolInfo.pPoolSizes = &poolSize;
    poolInfo.maxSets = MAX_FRAMES_IN_FLIGHT;

    if (vkCreateDescriptorPool(logicalDevice, &poolInfo, nullptr, &filmThicknessDescriptorPool) != VK_SUCCESS) throw std::runtime_error("Failed to create film thickness descriptor pool!");

    std::array<VkDescriptorSetLayout, MAX_FRAMES_IN_FLIGHT> layouts;
    layouts.fill(filmThicknessSetLayout);

    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = filmThicknessDescriptorPool;
    allocInfo.descriptorSetCount = MAX_FRAMES_IN_FLIGHT;
    allocInfo.pSetLayouts = layouts.data();

    if (vkAllocateDescriptorSets(logicalDevice, &allocInfo, filmThicknessDescriptorSets.data()) != VK_SUCCESS) throw std::runtime_error("Failed to allocate film thickness descriptor sets!");

    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        VkDescriptorImageInfo imageInfo{};
        imageInfo.imageView = filmThicknessTextures[i].view;
        imageInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

        VkWriteDescriptorSet write{};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = filmThicknessDescriptorSets[i];
        write.dstBinding = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        write.descriptorCount = 1;
        write.pImageInfo = &imageInfo;

        vkUpdateDescriptorSets(logicalDevice, 1, &write, 0, nullptr);
    }

    std::cout << "Film thickness descriptor sets: " << MAX_FRAMES_IN_FLIGHT << '\n';
}

void Application::destroyFilmThicknessDescriptors() {
    vkDestroyDescriptorPool(device->getDevice(), filmThicknessDescriptorPool, nullptr);
    filmThicknessDescriptorPool = VK_NULL_HANDLE;
    filmThicknessDescriptorSets.fill(VK_NULL_HANDLE);
}

void Application::recordFilmThicknessGeneration(VkCommandBuffer commandBuffer) {
    static const char* reuse = std::getenv("UNIFY_FILM_THICKNESS_REUSE");
    static const bool reuseEnabled = !reuse || std::strcmp(reuse, "0") != 0;

    auto& history = filmThicknessHistory[currentFrame];
    std::vector<const FilmThicknessParameters*> dirtyFields;

    for (const auto& params : filmThicknessParameters) {
        auto& cached = history.at(params.target.x);

        bool valid = cached.valid
            && cached.params.domain == params.domain
            && cached.params.geometry == params.geometry
            && cached.params.target == params.target;

        if (valid && reuseEnabled) {
            filmThicknessReused++;
            continue;
        }

        dirtyFields.push_back(&params);
        cached = {params, true};
        filmThicknessGenerated++;
    }

    bool initialized = filmThicknessInitialized[currentFrame];

    if (dirtyFields.empty() && initialized) return;

    Texture& texture = filmThicknessTextures[currentFrame];

    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = texture.image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, filmThicknessLayerCount};

    // Prepare texture for compute writes
    barrier.oldLayout = initialized ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.srcAccessMask = initialized ? VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT : 0;
    barrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;

    VkPipelineStageFlags sourceStage = initialized ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;

    vkCmdPipelineBarrier(commandBuffer, sourceStage, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    // Generate dirty film noise fields
    if (!dirtyFields.empty()) {
        vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, filmThicknessPipeline);
        vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, filmThicknessLayout, 0, 1, &filmThicknessDescriptorSets[currentFrame], 0, nullptr);

        uint32_t groups = (filmThicknessResolution + 7u) / 8u;

        VkMemoryBarrier writeBarrier{};
        writeBarrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        writeBarrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        writeBarrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;

        for (size_t i = 0; i < dirtyFields.size(); i++) {
            if (i > 0) vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &writeBarrier, 0, nullptr, 0, nullptr);

            vkCmdPushConstants(commandBuffer, filmThicknessLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(FilmThicknessParameters), dirtyFields[i]);
            vkCmdDispatch(commandBuffer, groups, groups, dirtyFields[i]->target.z);
        }
    }

    // Make generated fields available to consumers
    barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    filmThicknessInitialized[currentFrame] = true;
}
