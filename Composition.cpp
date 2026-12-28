#include "Common.h"

static bool boundsIntersect(const glm::vec4& A, const glm::vec4& B) {
    if (A.x >= A.z || A.y >= A.w || B.x >= B.z || B.y >= B.w) return false;
    return A.x < B.z && A.z > B.x && A.y < B.w && A.w > B.y;
}

Texture Application::createCompositionImage(VkImageUsageFlags usage) {
    Texture texture{};
    texture.extent = swapChain->getExtent();

    VkDevice logicalDevice = device->getDevice();

    VkImageCreateInfo imageInfo{};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.extent = {texture.extent.width, texture.extent.height, 1};
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.format = swapChain->getImageFormat();
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageInfo.usage = usage;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateImage(logicalDevice, &imageInfo, nullptr, &texture.image) != VK_SUCCESS) throw std::runtime_error("Failed to create composition image!");

    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(logicalDevice, texture.image, &requirements);

    VkMemoryAllocateInfo allocation{};
    allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocation.allocationSize = requirements.size;
    allocation.memoryTypeIndex = findMemoryType(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

    if (vkAllocateMemory(logicalDevice, &allocation, nullptr, &texture.memory) != VK_SUCCESS) throw std::runtime_error("Failed to allocate composition image memory!");

    if (vkBindImageMemory(logicalDevice, texture.image, texture.memory, 0) != VK_SUCCESS) throw std::runtime_error("Failed to bind composition image memory!");

    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = texture.image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = imageInfo.format;
    viewInfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

    if (vkCreateImageView(logicalDevice, &viewInfo, nullptr, &texture.view) != VK_SUCCESS) throw std::runtime_error("Failed to create composition image view!");

    return texture;
}

void Application::createSceneRenderPass() {
    VkAttachmentDescription attachment{};
    attachment.format = swapChain->getImageFormat();
    attachment.samples = VK_SAMPLE_COUNT_1_BIT;
    attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    attachment.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkAttachmentReference reference{};
    reference.attachment = 0;
    reference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &reference;

    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = 1;
    renderPassInfo.pAttachments = &attachment;
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;
    renderPassInfo.dependencyCount = 1;
    renderPassInfo.pDependencies = &dependency;

    if (vkCreateRenderPass(device->getDevice(), &renderPassInfo, nullptr, &sceneRenderPass) != VK_SUCCESS) throw std::runtime_error("Failed to create scene render pass!");
    attachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    attachment.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    if (vkCreateRenderPass(device->getDevice(), &renderPassInfo, nullptr, &sceneLoadRenderPass) != VK_SUCCESS) throw std::runtime_error("Failed to create scene load render pass!");
}

void Application::createSceneTargets() {
    VkExtent2D extent = swapChain->getExtent();
    VkImageUsageFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    backdropTextures.resize(MAX_FRAMES_IN_FLIGHT * backdropSlotsPerFrame);
    backdropCacheStates.assign(backdropTextures.size(), BackdropCacheState{});
    backdropHistory = {};
    for (auto& texture : backdropTextures) {
        texture = createCompositionImage(VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT);
    }
    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        sceneTextures[i] = createCompositionImage(usage);
        VkFramebufferCreateInfo framebufferInfo{};
        framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass = sceneRenderPass;
        framebufferInfo.attachmentCount = 1;
        framebufferInfo.pAttachments = &sceneTextures[i].view;
        framebufferInfo.width = extent.width;
        framebufferInfo.height = extent.height;
        framebufferInfo.layers = 1;
        if (vkCreateFramebuffer(device->getDevice(), &framebufferInfo, nullptr, &sceneFramebuffers[i]) != VK_SUCCESS) throw std::runtime_error("Failed to create scene framebuffer!");
    }
    std::cout << "Scene targets: " << sceneTextures.size() << " x " << extent.width << " x " << extent.height << '\n';
    std::cout << "Backdrop targets: " << backdropTextures.size() << " x " << extent.width << " x " << extent.height << '\n';
}

void Application::destroySceneTargets() {
    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        vkDestroyFramebuffer(device->getDevice(), sceneFramebuffers[i], nullptr);
        sceneFramebuffers[i] = VK_NULL_HANDLE;
        destroyTexture(sceneTextures[i]);
    }
    for (auto& texture : backdropTextures) destroyTexture(texture);
    backdropTextures.clear();
}

void Application::updateSceneDescriptors() {
    for (uint32_t i = 0; i < backdropTextures.size(); i++) {
        uint32_t frame = i / backdropSlotsPerFrame;
        VkDescriptorImageInfo imageInfo{};
        imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        imageInfo.sampler = backgroundTexture.sampler;

        VkWriteDescriptorSet write{};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = descriptorSets[i];
        write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        write.descriptorCount = 1;
        write.pImageInfo = &imageInfo;

        // SCENE
        imageInfo.imageView = sceneTextures[frame].view;
        write.dstBinding = 11;
        vkUpdateDescriptorSets(device->getDevice(), 1, &write, 0, nullptr);

        // BACKDROP
        imageInfo.imageView = backdropTextures[i].view;
        write.dstBinding = 12;
        vkUpdateDescriptorSets(device->getDevice(), 1, &write, 0, nullptr);

        // DYNAMIC BLUR LEVELS

        for (uint32_t level = 0; level < 4; level++) {
            imageInfo.imageView = blurTargets[i].output[level].view;
            write.dstBinding = 4 + level;
            vkUpdateDescriptorSets(device->getDevice(), 1, &write, 0, nullptr);
        }
    }
}

void Application::prepareSceneForPresentation(VkCommandBuffer commandBuffer) {
    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;

    barrier.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;

    barrier.image = sceneTextures[currentFrame].image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

    barrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
}

static VkImageMemoryBarrier compositionBarrier(VkImage image, VkImageLayout oldLayout, VkImageLayout newLayout, VkAccessFlags srcAccess, VkAccessFlags dstAccess) {
    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = oldLayout;
    barrier.newLayout = newLayout;
    barrier.srcAccessMask = srcAccess;
    barrier.dstAccessMask = dstAccess;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

    return barrier;
}

void Application::prepareSceneForRegionalRendering(VkCommandBuffer commandBuffer) {
    VkImageMemoryBarrier barrier = compositionBarrier(
        sceneTextures[currentFrame].image,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
        VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT
    );
    VkPipelineStageFlags source = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkPipelineStageFlags destination = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    vkCmdPipelineBarrier(commandBuffer, source, destination, 0, 0, nullptr, 0, nullptr, 1, &barrier);
}

void Application::prepareBackdropForFrame(VkCommandBuffer commandBuffer) {
    std::vector<VkImageMemoryBarrier> barriers;
    for (uint32_t i = 0; i < backdropSlotsPerFrame; i++) {
        uint32_t slot = currentFrame * backdropSlotsPerFrame + i;
        auto& cache = backdropCacheStates[slot];
        if (temporalBackdropCache && cache.initialized) continue;
        cache.initialized = true;
        barriers.push_back(compositionBarrier(backdropTextures[slot].image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, 0, VK_ACCESS_SHADER_READ_BIT));
        for (uint32_t level = 0; level < 4; level++) {
            barriers.push_back(compositionBarrier(blurTargets[slot].output[level].image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, 0, VK_ACCESS_SHADER_READ_BIT));
        }
    }
    if (barriers.empty()) return;
    vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, static_cast<uint32_t>(barriers.size()), barriers.data());
}

void Application::captureBackdrop(VkCommandBuffer commandBuffer, VkRect2D captureRegion) {
    VkImage scene = sceneTextures[currentFrame].image;
    VkImage backdrop = backdropTextures[activeBackdropSlot].image;

    // Barrier
    std::array<VkImageMemoryBarrier, 2> barriers{};
    barriers[0] = compositionBarrier(scene, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT);
    barriers[1] = compositionBarrier(backdrop, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
    vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, static_cast<uint32_t>(barriers.size()), barriers.data());

    // Image Copy
    VkImageCopy region{};
    region.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.srcOffset = {captureRegion.offset.x, captureRegion.offset.y, 0};
    region.dstOffset = region.srcOffset;
    region.extent = {captureRegion.extent.width, captureRegion.extent.height, 1};

    // Record Command Image Copy
    vkCmdCopyImage(commandBuffer, scene, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, backdrop, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    barriers[0] = compositionBarrier(scene, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
    barriers[1] = compositionBarrier(backdrop, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT);
    vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, static_cast<uint32_t>(barriers.size()), barriers.data());
}

bool Application::requiresBackdrop(const ElementGPU& element) const {
    auto requiresSampling = [&](MaterialID id) {
        const auto& material = materials[id];
        if (material.type == MaterialType::Plastic) return material.plastic.translucency > 0.0f;
        return material.type != MaterialType::Metal && material.type != MaterialType::Paper;
    };

    if (element.surfaceType == static_cast<uint32_t>(SurfaceType::Material)) {
        return requiresSampling(element.surfaceID);
    }

    const auto& map = matMaps[element.surfaceID];

    return requiresSampling(map.baseMaterial) || requiresSampling(map.patchMaterial);
}

float Application::getDrawPadding(const ElementGPU& E, const PreparedGeometry& G, float rippleBound, bool rippleActive) const {
    auto disturbanceBound = [](const DisturbanceGPU& D) {
        return D.type != 0u ? std::abs(D.params.x) : 0.0f;
    };
    float deformationBound = disturbanceBound(E.disturbance);
    if (E.surfaceType == static_cast<uint32_t>(SurfaceType::Material)) {
        deformationBound += disturbanceBound(packDisturbance(materials[E.surfaceID].disturbance));
    }
    else {
        const auto& map = matMaps[E.surfaceID];
        float baseBound = disturbanceBound(packDisturbance(materials[map.baseMaterial].disturbance));
        float patchBound = disturbanceBound(packDisturbance(materials[map.patchMaterial].disturbance));
        deformationBound += std::max(baseBound, patchBound);
        if (map.emboss.enabled) deformationBound += std::max(map.emboss.e_f, 0.0f);
    }

    // Fuzz
    auto hasFuzz = [&](MaterialID id) {
        const auto& material = materials[id];
        return material.type == MaterialType::Paper && material.paper.sheen > 0.0f && material.paper.fibres > 0.0f;
    };
    bool fuzzy = false;
    if (E.surfaceType == static_cast<uint32_t>(SurfaceType::Material)) {
        fuzzy = hasFuzz(E.surfaceID);
    }
    else {
        const auto& map = matMaps[E.surfaceID];
        fuzzy = hasFuzz(map.baseMaterial) || hasFuzz(map.patchMaterial);
    }
    float fuzzPadding = fuzzy ? 52.0f : 0.0f;

    if (!rippleActive && deformationBound <= 0.0f) return fuzzPadding;
    float expansionFactor = 1.0f + (std::max(E.rippleDamping.w, 0.0f) * E.geometryLens.y * rippleBound + deformationBound) / GEOMETRY_F;
    expansionFactor = std::max(expansionFactor, 1.0f);
    float k = E.geometryProfile.w;
    glm::vec2 maxExtent = G.halfExtent * glm::pow(glm::vec2(expansionFactor), glm::vec2(1.0f) / (k * G.exponents));
    glm::vec2 expansion = maxExtent - G.panelSize * 0.5f;
    return fuzzPadding + std::max(0.0f, std::ceil(std::max(expansion.x, expansion.y)) + 1.0f);
}

glm::vec4 Application::getDrawBounds(const ElementGPU& E) const {
    const glm::vec2 resolution(frameUniforms.width, frameUniforms.height);
    const PreparedGeometry G = prepareGeometry(E, resolution);
    const glm::vec2 panelSize = G.panelSize;
    const glm::vec2 exponents = G.exponents;
    const glm::vec2 position = (E.position * 0.5f + 0.5f) * resolution;

    // RIPPLE BOUND
    float rippleBound = 0.0f;
    bool rippleActive = false;
    if (E.rippleTiming.w > 0.0f) {
        float timeScale = E.rippleTiming.x;
        float t_m = E.rippleTiming.y;
        float t_e = E.rippleTiming.z;

        for (const auto& event : E.ripples) {
            if (event.z < 0.0f) continue;

            float age = std::max(frameUniforms.time - event.z, 0.0f);
            float td = std::clamp(age * timeScale, 0.0f, t_m);

            float peakAt = event.z + t_m / timeScale;
            float waveStart = std::max(peakAt, event.w);
            float tw = event.w >= 0.0f ? std::max((frameUniforms.time - waveStart) * timeScale, 0.0f) : 0.0f;

            if (tw >= t_e) continue;

            float dropMax = E.rippleStrength.z * std::exp(-E.rippleDamping.y * tw * tw);
            float waveMax = E.rippleStrength.y * (1.0f - std::exp(-E.rippleEnvelope.x * tw)) * std::exp(-E.rippleDamping.x * tw);
            float timeFactor = 1.0f - std::exp(-E.rippleEnvelope.y * td);

            rippleBound += E.rippleStrength.x * timeFactor * std::pow(dropMax + waveMax, E.rippleStrength.w);
            rippleActive = true;
        }
    }

    float padding = getDrawPadding(E, G, rippleBound, rippleActive);

    // CONSERVATIVE PIXEL BOUNDS
    padding += 2.0f;
    glm::vec2 lower = glm::floor(position - glm::vec2(padding));
    glm::vec2 upper = glm::ceil(position + panelSize + glm::vec2(padding));
    if (!std::isfinite(padding) || exponents.x <= 0.0f || exponents.y <= 0.0f) return glm::vec4(0.0f, 0.0f, resolution.x, resolution.y);
    lower = glm::clamp(lower, glm::vec2(0.0f), resolution);
    upper = glm::clamp(upper, glm::vec2(0.0f), resolution);
    return glm::vec4(lower, upper);
}

std::vector<VkRect2D> Application::buildDamageRegions(const std::vector<glm::vec4>& bounds) const {
    std::vector<VkRect2D> regions;
    std::vector<glm::ivec4> rectangles;
    std::vector<int32_t> edges;

    const auto extent = swapChain->getExtent();
    const int32_t width = static_cast<int32_t>(extent.width);
    const int32_t height = static_cast<int32_t>(extent.height);

    rectangles.reserve(bounds.size());
    edges.reserve(bounds.size() * 2);

    // COLLECT RECTANGLES
    for (const auto& B : bounds) {
        int32_t x0 = std::clamp(static_cast<int32_t>(std::floor(B.x)), 0, width);
        int32_t y0 = std::clamp(static_cast<int32_t>(std::floor(B.y)), 0, height);
        int32_t x1 = std::clamp(static_cast<int32_t>(std::ceil(B.z)), 0, width);
        int32_t y1 = std::clamp(static_cast<int32_t>(std::ceil(B.w)), 0, height);

        if (x1 <= x0 || y1 <= y0) continue;

        rectangles.emplace_back(x0, y0, x1, y1);
        edges.push_back(y0);
        edges.push_back(y1);
    }

    if (rectangles.empty()) return regions;

    // SORT HORIZONTAL BOUNDARIES
    std::sort(edges.begin(), edges.end());
    edges.erase(std::unique(edges.begin(), edges.end()), edges.end());

    // SORT RECTANGLES BY LEFT EDGE
    std::sort(rectangles.begin(), rectangles.end(), [](const auto& A, const auto& B) {
        return A.x < B.x;
    });

    // SWEEP HORIZONTAL BANDS
    for (size_t i = 1; i < edges.size(); i++) {
        int32_t y0 = edges[i - 1];
        int32_t y1 = edges[i];

        int32_t x0 = -1;
        int32_t x1 = -1;

        auto emit = [&]() {
            if (x1 <= x0) return;

            VkRect2D region{};
            region.offset = {x0, y0};
            region.extent = {static_cast<uint32_t>(x1 - x0), static_cast<uint32_t>(y1 - y0)};

            // MERGE VERTICALLY ADJACENT REGIONS
            for (auto& previous : regions) {
                if (previous.offset.x != x0) continue;
                if (previous.extent.width != region.extent.width) continue;
                if (previous.offset.y + static_cast<int32_t>(previous.extent.height) != y0) continue;

                previous.extent.height += region.extent.height;
                return;
            }

            regions.push_back(region);
        };

        for (const auto& R : rectangles) {
            if (R.y >= y1 || R.w <= y0) continue;

            if (x0 < 0) {
                x0 = R.x;
                x1 = R.z;
            }
            else if (R.x <= x1) {
                x1 = std::max(x1, R.z);
            }
            else {
                emit();
                x0 = R.x;
                x1 = R.z;
            }
        }

        emit();
    }

    return regions;
}

float Application::getRippleMagnitudeBound(const ElementGPU& E) const {
    if (E.rippleTiming.w <= 0.0f) return 0.0f;

    const float timeScale = E.rippleTiming.x;
    const float t_m = E.rippleTiming.y;
    const float t_e = E.rippleTiming.z;
    const float n_r = E.rippleStrength.w;

    float bound = 0.0f;

    for (const auto& event : E.ripples) {
        if (event.z < 0.0f) continue;

        if (timeScale <= 0.0f || t_m < 0.0f || n_r < 1.0f) return std::numeric_limits<float>::infinity();

        float age = std::max(frameUniforms.time - event.z, 0.0f);
        float td = std::clamp(age * timeScale, 0.0f, t_m);

        float peakAt = event.z + t_m / timeScale;
        float waveStart = std::max(peakAt, event.w);
        float tw = event.w >= 0.0f ? std::max((frameUniforms.time - waveStart) * timeScale, 0.0f) : 0.0f;

        if (tw >= t_e + 0.001f) continue;

        if (E.rippleSpatial.z < 0.0f || E.rippleSpatial.w < 0.0f) return std::numeric_limits<float>::infinity();

        float dropMax = std::abs(E.rippleStrength.z * std::exp(-E.rippleDamping.y * tw * tw));
        float waveMax = std::abs(E.rippleStrength.y * (1.0f - std::exp(-E.rippleEnvelope.x * tw)) * std::exp(-E.rippleDamping.x * tw));
        float timeFactor = std::abs(1.0f - std::exp(-E.rippleEnvelope.y * td));

        bound += std::abs(E.rippleStrength.x) * timeFactor * std::pow(dropMax + waveMax, n_r);
    }

    return bound;
}

float Application::getMaximumSurfaceHeight(const ElementGPU& E, float b) const {
    const float infinity = std::numeric_limits<float>::infinity();
    const float n_z = E.geometryLens.y;

    if (!std::isfinite(b) || b <= 0.0f || !std::isfinite(n_z) || n_z <= 0.0f) return infinity;
    float R_max = getRippleMagnitudeBound(E);

    if (!std::isfinite(R_max)) return infinity;
    auto disturbanceBound = [](const DisturbanceGPU& D) {
        if (D.type == 0u) return glm::vec2(0.0f);
        return glm::abs(glm::vec2(D.params.x, D.params.y));
    };

    glm::vec2 D = disturbanceBound(E.disturbance);

    float e_f = 0.0f;
    float e_o = 0.0f;

    MaterialID baseMaterial = E.surfaceID;
    MaterialID patchMaterial = E.surfaceID;

    if (E.surfaceType == static_cast<uint32_t>(SurfaceType::MatMap)) {
        const auto& map = matMaps[E.surfaceID];
        baseMaterial = map.baseMaterial;
        patchMaterial = map.patchMaterial;

        if (map.emboss.enabled) {
            e_f = std::abs(map.emboss.e_f);
            e_o = std::abs(map.emboss.e_o);
        }
    }
    glm::vec2 baseDisturbance = disturbanceBound(packDisturbance(materials[baseMaterial].disturbance));
    glm::vec2 patchDisturbance = disturbanceBound(packDisturbance(materials[patchMaterial].disturbance));
    D += glm::max(baseDisturbance, patchDisturbance);

    constexpr float f = 1.67f;
    float F_max = f + std::abs(E.rippleDamping.w) * n_z * R_max + e_f + D.x;
    float H_max = b * (std::pow(F_max, 1.0f / n_z) + std::abs(E.rippleDamping.z) * R_max + e_o + D.y);

    return std::isfinite(H_max) ? H_max : infinity;
}

float Application::getMaximumGlassBlurLevel(const GlassProperties& glass, float b, float H_max) const {
    if (glass.blurStrength == 0.0f) return 0.0f;
    if (!std::isfinite(glass.blurStrength) || glass.blurStrength < 0.0f) return 4.0f;
    if (!std::isfinite(glass.blurPower) || glass.blurPower < 0.0f) return 4.0f;
    if (glass.blurPower == 0.0f) return std::clamp(glass.blurStrength, 0.0f, 4.0f);
    if (!std::isfinite(b) || b <= 0.0f || !std::isfinite(H_max)) return 4.0f;
    
    float mu380 = glass.refractiveIndex + glass.dispersion * 1000000.0f / (380.0f * 380.0f);
    float mu750 = glass.refractiveIndex + glass.dispersion * 1000000.0f / (750.0f * 750.0f);
    if (!std::isfinite(mu380) || !std::isfinite(mu750)) return 4.0f;
    if (std::min(mu380, mu750) <= 1.0001f) return 4.0f;

    float mu_max = std::max(mu380, mu750);
    float pathMax = (H_max + b) * mu_max;
    float ratio = pathMax / std::max(2.0f * b, 0.001f);
    float level = glass.blurStrength * std::pow(ratio * 1.001f, glass.blurPower);

    if (!std::isfinite(level)) return 4.0f;
    return std::clamp(level + 0.001f, 0.0f, 4.0f);
}

glm::vec4 Application::getSampleBounds(const ElementGPU& E, bool includeBlur) const {
    const glm::vec2 resolution(frameUniforms.width, frameUniforms.height);
    const glm::vec4 fullScreen(0.0f, 0.0f, resolution.x, resolution.y);

    if (!requiresBackdrop(E)) return glm::vec4(0.0f);

    const glm::vec4 drawBounds = getDrawBounds(E);

    // GEOMETRY
    const glm::vec2 size = E.opened != 0u ? E.size * E.scale : E.size;
    const glm::vec2 panelSize = size * resolution * 0.5f;
    const float lensScale = std::sqrt(panelSize.x * panelSize.y / 150000.0f);
    const float b = E.geometryLens.x * lensScale;

    float H_max = getMaximumSurfaceHeight(E, b);

    if (!std::isfinite(H_max)) return fullScreen;

    // MATERIAL AND MATMAP
    MaterialID baseMaterial = E.surfaceID;
    MaterialID patchMaterial = E.surfaceID;

    if (E.surfaceType == static_cast<uint32_t>(SurfaceType::MatMap)) {
        const auto& map = matMaps[E.surfaceID];

        baseMaterial = map.baseMaterial;
        patchMaterial = map.patchMaterial;
    }

    // MATERIAL OPTICAL DISPLACEMENT AND BLUR
    auto materialPadding = [&](MaterialID id) -> glm::vec2 {
        const auto& material = materials[id];
        const float infinity = std::numeric_limits<float>::infinity();

        float mu_max = 1.0f;
        float gap = 0.0f;
        float blurLevel = 0.0f;

        if (material.type == MaterialType::Metal || material.type == MaterialType::Paper) return glm::vec2(0.0f);

        if (material.type == MaterialType::Plastic) {
            if (material.plastic.translucency <= 0.0f) return glm::vec2(0.0f);
            uint32_t level = static_cast<uint32_t>(std::ceil(material.plastic.blurLevel));
            glm::vec2 blurRadius = includeBlur ? getBlurFootprint(level) : glm::vec2(0.0f);
            return glm::vec2(2.0f) + blurRadius;
        }

        if (material.type == MaterialType::Glass) {
            const auto& glass = material.glass;

            float mu380 = glass.refractiveIndex + glass.dispersion * 1000000.0f / (380.0f * 380.0f);
            float mu750 = glass.refractiveIndex + glass.dispersion * 1000000.0f / (750.0f * 750.0f);

            if (std::min(mu380, mu750) <= 1.0001f) return glm::vec2(infinity);

            mu_max = std::max(mu380, mu750);
            gap = glass.backgroundGap;
            blurLevel = getMaximumGlassBlurLevel(glass, b, H_max);
        }
        else if (material.type == MaterialType::Iridescent) {
            mu_max = material.iridescent.substrateMu;
            gap = material.iridescent.backgroundGap;
            blurLevel = material.iridescent.blurLevel;
        }

        if (!std::isfinite(mu_max) || mu_max <= 1.0001f || !std::isfinite(gap) || !std::isfinite(blurLevel)) return glm::vec2(infinity);

        // REFRACTION FOOTPRINT
        float L_max = H_max + b + std::abs(gap);
        float displacement = L_max * std::sqrt(mu_max * mu_max - 1.0f);

        // BLUR FOOTPRINT
        uint32_t level = static_cast<uint32_t>(std::ceil(std::clamp(blurLevel, 0.0f, 4.0f)));
        glm::vec2 blurRadius = includeBlur ? getBlurFootprint(level) : glm::vec2(0.0f);

        return glm::vec2(std::ceil(displacement * 1.001f) + 2.0f) + blurRadius;
    };

    // COMBINE MATERIAL SAMPLING BOUNDS
    glm::vec2 basePadding = materialPadding(baseMaterial);
    glm::vec2 patchPadding = materialPadding(patchMaterial);

    if (!std::isfinite(basePadding.x) || !std::isfinite(basePadding.y) || !std::isfinite(patchPadding.x) || !std::isfinite(patchPadding.y)) return fullScreen;

    glm::vec2 padding = glm::max(basePadding, patchPadding);

    glm::vec2 lower(drawBounds.x, drawBounds.y);
    glm::vec2 upper(drawBounds.z, drawBounds.w);

    lower = glm::max(glm::floor(lower - padding), glm::vec2(0.0f));
    upper = glm::min(glm::ceil(upper + padding), resolution);

    return glm::vec4(lower, upper);
}

std::vector<Application::RenderLayer> Application::buildRenderLayers() const {
    const uint32_t count = static_cast<uint32_t>(EM.count());
    struct ElementBounds {
        glm::vec4 draw;
        glm::vec4 sample;
        bool needsBackdrop;
    };
    std::vector<ElementBounds> bounds(count);
    std::vector<uint32_t> layerIndices(count, 0);
    std::vector<RenderLayer> layers;

    // CALCULATE ELEMENT BOUNDS
    for (uint32_t i = 0; i < count; i++) {
        const ElementGPU E = EM.gpuData(i);

        bounds[i].draw = getDrawBounds(E);
        bounds[i].needsBackdrop = requiresBackdrop(E);
        bounds[i].sample = bounds[i].needsBackdrop ? getSampleBounds(E) : glm::vec4(0.0f);
    }

    // RESOLVE DEPENDENCIES
    const auto& order = EM.getDrawOrder();
    for (uint32_t p = 0; p < count; p++) {
        uint32_t i = order[p];
        uint32_t layer = 0;
        const auto& B = bounds[i];
        for (uint32_t q = 0; q < p; q++) {
            uint32_t j = order[q];
            const auto& A = bounds[j];

            // READ AFTER WRITE
            bool RAW = B.needsBackdrop && boundsIntersect(A.draw, B.sample);

            // WRITE AFTER READ
            bool WAR = A.needsBackdrop && boundsIntersect(A.sample, B.draw);

            // WRITE AFTER WRITE
            bool WAW = boundsIntersect(A.draw, B.draw);

            if (RAW) {
                layer = std::max(layer, layerIndices[j] + 1);
            }
            else if (WAR || WAW) {
                layer = std::max(layer, layerIndices[j]);
            }
        }
        layerIndices[i] = layer;

        // ASSIGN ELEMENT TO LAYER
        if (layers.size() <= layer) layers.resize(layer + 1);
        layers[layer].elements.push_back(i);
        layers[layer].needsBackdrop |= B.needsBackdrop;
    }
    return layers;
}

glm::vec2 Application::getBlurFootprint(uint32_t level) const {
    level = std::min(level, 4u);
    const glm::vec2 resolution(frameUniforms.width, frameUniforms.height);
    const auto& targets = blurTargets[0];
    std::array<glm::vec2, 5> texelSize{};
    texelSize[0] = glm::vec2(1.0f);
    for (uint32_t i = 1; i <= level; i++) {
        const auto& extent = targets.down[i - 1].extent;
        texelSize[i] = resolution / glm::vec2(extent.width, extent.height);
    }
    glm::vec2 radius(0.0f);

    // DOWNSAMPLE FOOTPRINT
    for (uint32_t i = 0; i < level; i++) {
        radius += 1.5f * texelSize[i];
    }

    // UPSAMPLE FOOTPRINT
    for (uint32_t i = level; i > 0; i--) {
        radius += 2.0f * texelSize[i];
    }

    if (level > 0u) {
        const auto& outputExtent = targets.output[level - 1].extent;
        glm::vec2 outputTexelSize = resolution / glm::vec2(outputExtent.width, outputExtent.height);
        radius += glm::max(outputTexelSize - glm::vec2(1.0f), glm::vec2(0.0f));
    }
    return glm::ceil(radius);
}

uint32_t Application::getRequiredBlurMask(const RenderLayer& layer) const {
    uint32_t mask = 0u;
    auto materialMask = [&](MaterialID id, const ElementGPU& E) -> uint32_t {
        const auto& material = materials[id];
        if (material.type == MaterialType::Metal || material.type == MaterialType::Paper) return 0u;
        if (material.type == MaterialType::Plastic && material.plastic.translucency <= 0.0f) return 0u;
        if (material.type == MaterialType::Glass) {
            glm::vec2 resolution(frameUniforms.width, frameUniforms.height);
            glm::vec2 size = E.opened != 0u ? E.size * E.scale : E.size;
            glm::vec2 panelSize = size * resolution * 0.5f;
            float b = E.geometryLens.x * std::sqrt(panelSize.x * panelSize.y / 150000.0f);
            float H_max = getMaximumSurfaceHeight(E, b);
            float level = getMaximumGlassBlurLevel(material.glass, b, H_max);
            uint32_t upper = static_cast<uint32_t>(std::ceil(level));
            return (1u << upper) - 1u;
        }

        if (material.type == MaterialType::Plastic) {
            float level = material.plastic.blurLevel;
            if (!std::isfinite(level)) return 0b1111u;
            uint32_t upper = static_cast<uint32_t>(std::ceil(std::clamp(level, 0.0f, 4.0f)));
            return (1u << upper) - 1u;
        }

        if (material.type == MaterialType::Iridescent) {
            float level = material.iridescent.blurLevel;
            if (!std::isfinite(level)) return 0b1111u;
            level = std::clamp(level, 0.0f, 4.0f);
            uint32_t lower = static_cast<uint32_t>(std::floor(level));
            uint32_t upper = static_cast<uint32_t>(std::ceil(level));
            uint32_t result = 0u;
            if (lower > 0u) result |= 1u << (lower - 1u);
            if (upper > 0u) result |= 1u << (upper - 1u);
            return result;
        }
        return 0b1111u;
    };

    for (uint32_t index : layer.elements) {
        const ElementGPU E = EM.gpuData(index);
        if (E.surfaceType == static_cast<uint32_t>(SurfaceType::MatMap)) {
            const auto& map = matMaps[E.surfaceID];
            mask |= materialMask(map.baseMaterial, E);
            mask |= materialMask(map.patchMaterial, E);
        }
        else {
            mask |= materialMask(E.surfaceID, E);
        }
    }
    return mask;
}

VkRect2D Application::getBlurOutputRegion(const RenderLayer& layer) const {
    const VkExtent2D extent = swapChain->getExtent();
    const glm::vec2 resolution(extent.width, extent.height);
    glm::vec2 lower = resolution;
    glm::vec2 upper(0.0f);
    bool found = false;
    for (uint32_t index : layer.elements) {
        const ElementGPU E = EM.gpuData(index);
        if (!requiresBackdrop(E)) continue;
        glm::vec4 bounds = getSampleBounds(E, false);
        lower = glm::min(lower, glm::vec2(bounds.x, bounds.y));
        upper = glm::max(upper, glm::vec2(bounds.z, bounds.w));
        found = true;
    }
    lower = glm::clamp(glm::floor(lower), glm::vec2(0.0f), resolution);
    upper = glm::clamp(glm::ceil(upper), glm::vec2(0.0f), resolution);
    if (!found || upper.x <= lower.x || upper.y <= lower.y) return {{0, 0}, extent};
    VkRect2D region{};
    region.offset = {static_cast<int32_t>(lower.x), static_cast<int32_t>(lower.y)};
    region.extent = {static_cast<uint32_t>(upper.x - lower.x), static_cast<uint32_t>(upper.y - lower.y)};
    return region;
}

bool Application::isBackdropContributorAnimated(const ElementGPU& E) const {
    // RIPPLE ANIMATION
    if (E.rippleTiming.w > 0.0f) {
        float timeScale = E.rippleTiming.x;
        float t_m = E.rippleTiming.y;
        float t_e = E.rippleTiming.z;
        for (const auto& event : E.ripples) {
            if (event.z < 0.0f) continue;
            if (event.w < 0.0f || timeScale <= 0.0f) return true;
            float waveStart = std::max(event.z + t_m / timeScale, event.w);
            float tw = std::max((frameUniforms.time - waveStart) * timeScale, 0.0f);
            if (tw < t_e + 0.001f) return true;
        }
    }

    // DISTURBANCE ANIMATION
    auto animatedDisturbance = [](const DisturbanceGPU& D) {
        return D.type != 0u && D.speed != 0.0f;
    };
    if (animatedDisturbance(E.disturbance)) return true;
    auto animatedMaterial = [&](MaterialID id) {
        const auto& M = materials[id];
        if (animatedDisturbance(packDisturbance(M.disturbance))) return true;
        if (M.type == MaterialType::Iridescent) {
            const auto& film = M.iridescent.film;
            if (film.amplitude != 0.0f && film.speed != 0.0f) return true;
        }
        if (M.coating.type == CoatingType::ThinFilm && M.coating.coverage > 0.0f) {
            const auto& film = M.coating.film;
            if (film.amplitude != 0.0f && film.speed != 0.0f) return true;
        }
        if (M.type == MaterialType::Paper) {
            if (M.paper.fibres > 0.0f && M.paper.sheen > 0.0f) return true;
        }
        return false;
    };
    if (E.surfaceType == static_cast<uint32_t>(SurfaceType::Material)) {
        return animatedMaterial(E.surfaceID);
    }

    // MATMAP ANIMATION
    const auto& map = matMaps[E.surfaceID];
    if (animatedMaterial(map.baseMaterial) || animatedMaterial(map.patchMaterial)) return true;
    switch (map.type) {
        case MatMapType::Cow: return map.cow.speed != 0.0f;
        case MatMapType::Ladybug: return map.ladybug.speed != 0.0f;
        case MatMapType::Marble: return map.marble.speed != 0.0f;
        default: return true;
    }
}
