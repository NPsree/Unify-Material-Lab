#include "Common.h"

void Application::initVulkan() {
    instance = new VulkanInstance(headless);
    if (!headless) createSurface();
    device = new Device(instance->getInstance(), surface);
    if (headless) {
        swapChain = new SwapChain(device, VkExtent2D{1920, 1080});
    }
    else {
        swapChain = new SwapChain(device, surface, window);
    }
    createDescriptorSetLayout();
    pipeline = new GraphicsPipeline(device, swapChain, descriptorSetLayout);
    swapChain->createFramebuffers(device);
    createCommandPool();
    createVertexBuffers();
    createIndexBuffer();
    createUniformBuffers();
    createDescriptorPool();
    createDescriptorSets();
    createCommandBuffers();
    createSyncObjects();
    createTimestampQueryPool();
}

void Application::createSurface() {
    if (glfwCreateWindowSurface(instance->getInstance(), window->getWindow(), nullptr, &surface) != VK_SUCCESS) {
        throw std::runtime_error("failed to create window surface!");
    }
}

void Application::createCommandPool() {
    QueueFamilyIndices queueFamilyIndices = device->findQueueFamilies(device->getPhysicalDevice(), surface);

    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    poolInfo.queueFamilyIndex = queueFamilyIndices.graphicsFamily.value();

    if (vkCreateCommandPool(device->getDevice(), &poolInfo, nullptr, &commandPool) != VK_SUCCESS) {
        throw std::runtime_error("failed to create command pool!");
    }
}

uint32_t Application::findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties) {
    VkPhysicalDeviceMemoryProperties memProperties;
    vkGetPhysicalDeviceMemoryProperties(device->getPhysicalDevice(), &memProperties);

    for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++) {
        if ((typeFilter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties) {
            return i;
        }
    }

    throw std::runtime_error("failed to find suitable memory type!");
}

void Application::createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, VkBuffer& buffer, VkDeviceMemory& bufferMemory) {
    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = size;
    bufferInfo.usage = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateBuffer(device->getDevice(), &bufferInfo, nullptr, &buffer) != VK_SUCCESS) {
        throw std::runtime_error("failed to create buffer!");
    }

    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(device->getDevice(), buffer, &memRequirements);

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties);

    if (vkAllocateMemory(device->getDevice(), &allocInfo, nullptr, &bufferMemory) != VK_SUCCESS) {
        throw std::runtime_error("failed to allocate buffer memory!");
    }

    vkBindBufferMemory(device->getDevice(), buffer, bufferMemory, 0);
}

void Application::copyBuffer(VkBuffer srcBuffer, VkBuffer dstBuffer, VkDeviceSize size) {
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandPool = commandPool;
    allocInfo.commandBufferCount = 1;

    VkCommandBuffer commandBuffer;
    vkAllocateCommandBuffers(device->getDevice(), &allocInfo, &commandBuffer);

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    vkBeginCommandBuffer(commandBuffer, &beginInfo);

    VkBufferCopy copyRegion{};
    copyRegion.size = size;
    vkCmdCopyBuffer(commandBuffer, srcBuffer, dstBuffer, 1, &copyRegion);

    vkEndCommandBuffer(commandBuffer);

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffer;

    vkQueueSubmit(device->getGraphicsQueue(), 1, &submitInfo, VK_NULL_HANDLE);
    vkQueueWaitIdle(device->getGraphicsQueue());

    vkFreeCommandBuffers(device->getDevice(), commandPool, 1, &commandBuffer);
}

void Application::createVertexBuffers() {
    vertexBufferSize = sizeof(Vertex) * vertices.size();
    if (vertexBufferSize == 0) {
        throw std::runtime_error("No vertex data!");
    }
    vertexBuffers.resize(MAX_FRAMES_IN_FLIGHT);
    vertexBuffersMemory.resize(MAX_FRAMES_IN_FLIGHT);
    vertexBuffersMapped.resize(MAX_FRAMES_IN_FLIGHT);
    vertexBuffersDirty.resize(MAX_FRAMES_IN_FLIGHT, false);
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        createBuffer(vertexBufferSize, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, vertexBuffers[i], vertexBuffersMemory[i]);
        if (vkMapMemory(device->getDevice(), vertexBuffersMemory[i], 0, vertexBufferSize, 0, &vertexBuffersMapped[i]) != VK_SUCCESS) {
            throw std::runtime_error("Failed to map vertex buffer!");
        }
        memcpy(vertexBuffersMapped[i], vertices.data(), vertexBufferSize);
    }
    vertexupdate = false;
    std::cout << "Persistent vertex buffers: " << MAX_FRAMES_IN_FLIGHT << " x " << vertexBufferSize << " bytes\n";
}

void Application::updateVertexBuffer() {
    if (sizeof(Vertex) * vertices.size() != vertexBufferSize) {
        throw std::runtime_error("Vertex buffer size has changed!");
    }

    if (vertexupdate) {
        for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
            vertexBuffersDirty[i] = true;
        }
        vertexupdate = false;
    }

    if (!vertexBuffersDirty[currentFrame])
        return;

    memcpy(vertexBuffersMapped[currentFrame], vertices.data(), vertexBufferSize);
    vertexBuffersDirty[currentFrame] = false;
}

void Application::destroyVertexBuffers() {
    for (size_t i = 0; i < vertexBuffers.size(); i++) {
        vkUnmapMemory(device->getDevice(), vertexBuffersMemory[i]);
        vkDestroyBuffer(device->getDevice(), vertexBuffers[i], nullptr);
        vkFreeMemory(device->getDevice(), vertexBuffersMemory[i], nullptr);
    }
    vertexBuffers.clear();
    vertexBuffersMemory.clear();
    vertexBuffersMapped.clear();
    vertexBuffersDirty.clear();
    vertexBufferSize = 0;
}

void Application::createIndexBuffer() {
    VkDeviceSize bufferSize = sizeof(indices[0]) * indices.size();

    VkBuffer stagingBuffer;
    VkDeviceMemory stagingBufferMemory;
    createBuffer(bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, stagingBuffer, stagingBufferMemory);

    void* data;
    vkMapMemory(device->getDevice(), stagingBufferMemory, 0, bufferSize, 0, &data);
    memcpy(data, indices.data(), (size_t)bufferSize);
    vkUnmapMemory(device->getDevice(), stagingBufferMemory);

    createBuffer(bufferSize, VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, indexBuffer, indexBufferMemory);

    copyBuffer(stagingBuffer, indexBuffer, bufferSize);

    vkDestroyBuffer(device->getDevice(), stagingBuffer, nullptr);
    vkFreeMemory(device->getDevice(), stagingBufferMemory, nullptr);
}

void Application::createCommandBuffers() {
    commandBuffers.resize(MAX_FRAMES_IN_FLIGHT);
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = commandPool;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = (uint32_t)commandBuffers.size();
    if (vkAllocateCommandBuffers(device->getDevice(), &allocInfo, commandBuffers.data()) != VK_SUCCESS) {
        throw std::runtime_error("failed to allocate command buffers!");
    }
}

void Application::createSyncObjects() {
    inFlightFences.resize(MAX_FRAMES_IN_FLIGHT);
    if (!headless) imageAvailableSemaphores.resize(MAX_FRAMES_IN_FLIGHT);
    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        if (vkCreateFence(device->getDevice(), &fenceInfo, nullptr, &inFlightFences[i]) != VK_SUCCESS) {
            throw std::runtime_error("Failed to create frame fence!");
        }
        if (!headless) {
            if (vkCreateSemaphore(device->getDevice(), &semaphoreInfo, nullptr, &imageAvailableSemaphores[i]) != VK_SUCCESS) {
                throw std::runtime_error("Failed to create image semaphore!");
            }
        }
    }
    if (!headless) createRenderFinishedSemaphores();
}

void Application::createRenderFinishedSemaphores() {
    size_t imageCount = swapChain->getSwapChainFrameBuffers().size();
    renderFinishedSemaphores.resize(imageCount, VK_NULL_HANDLE);
    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    for (size_t i = 0; i < imageCount; i++) {
        if (vkCreateSemaphore(device->getDevice(), &semaphoreInfo, nullptr, &renderFinishedSemaphores[i]) != VK_SUCCESS) {
            destroyRenderFinishedSemaphores();
            throw std::runtime_error("Failed to create render-finished semaphore!");
        }
    }
    std::cout << "Render-finished semaphores: " << imageCount << '\n';
}

void Application::destroyRenderFinishedSemaphores() {
    for (VkSemaphore semaphore : renderFinishedSemaphores) {
        vkDestroySemaphore(device->getDevice(), semaphore, nullptr);
    }
    renderFinishedSemaphores.clear();
}

void Application::recreateSwapChain() {
    swapChain->recreateSwapChain(window, surface, device);
    destroyRenderFinishedSemaphores();
    createRenderFinishedSemaphores();
}

void Application::recordCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex) {
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = 0; // Optional
    beginInfo.pInheritanceInfo = nullptr; // Optional

    if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
        throw std::runtime_error("failed to begin recording command buffer!");
    }

    uint32_t queryIndex = currentFrame * 2;
    if (timestampQueryPool != VK_NULL_HANDLE) {
        vkCmdResetQueryPool(commandBuffer, timestampQueryPool, queryIndex, 2);
        vkCmdWriteTimestamp(commandBuffer, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, timestampQueryPool, queryIndex);
    }

    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = swapChain->getRenderPass();
    renderPassInfo.framebuffer = swapChain->getSwapChainFrameBuffers()[imageIndex];   //swapChainFramebuffers[imageIndex];
    renderPassInfo.renderArea.offset = { 0, 0 };
    renderPassInfo.renderArea.extent = swapChain->getExtent();

    VkClearValue clearColor = { {{0.0f, 0.0f, 0.0f, 1.0f}} };
    renderPassInfo.clearValueCount = 1;
    renderPassInfo.pClearValues = &clearColor;

    vkCmdBeginRenderPass(commandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);

    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->getGraphicsPipeline());
    VkViewport viewport{};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = static_cast<float>(swapChain->getExtent().width);
    viewport.height = static_cast<float>(swapChain->getExtent().height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

    VkRect2D scissor{};
    scissor.offset = { 0, 0 };
    scissor.extent = swapChain->getExtent();
    vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
    VkDeviceSize offsets[] = { 0 };
    vkCmdBindVertexBuffers(commandBuffer, 0, 1, &vertexBuffers[currentFrame], offsets);
    vkCmdBindIndexBuffer(commandBuffer, indexBuffer, 0, VK_INDEX_TYPE_UINT16);
    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->getPipelineLayout(), 0, 1, &descriptorSets[currentFrame], 0, nullptr);
    vkCmdDrawIndexed(commandBuffer, static_cast<uint32_t>(indices.size()), 1, 0, 0, 0);
    vkCmdEndRenderPass(commandBuffer);
    if (timestampQueryPool != VK_NULL_HANDLE) {
        vkCmdWriteTimestamp(commandBuffer, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, timestampQueryPool, queryIndex + 1);
    }
    if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS) {
        throw std::runtime_error("failed to record command buffer!");
    }
}

void Application::drawOffscreenFrame() {
    VkDevice logicalDevice = device->getDevice();
    vkWaitForFences(logicalDevice, 1, &inFlightFences[currentFrame], VK_TRUE, UINT64_MAX);
    readGPUTimestamps();
    updateVertexBuffer();
    updateUniformBuffer();
    vkResetFences(logicalDevice, 1, &inFlightFences[currentFrame]);
    vkResetCommandBuffer(commandBuffers[currentFrame], 0);
    recordCommandBuffer(commandBuffers[currentFrame], currentFrame);
    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffers[currentFrame];
    if (vkQueueSubmit(device->getGraphicsQueue(), 1, &submitInfo, inFlightFences[currentFrame]) != VK_SUCCESS) {
        throw std::runtime_error("Failed to submit offscreen frame!");
    }
    if (timestampQueryPool != VK_NULL_HANDLE) timestampPending[currentFrame] = true;
    currentFrame = (currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
}

void Application::drawFrame() {
    if (headless) {
        drawOffscreenFrame();
        return;
    }
    vkWaitForFences(device->getDevice(), 1, &inFlightFences[currentFrame], VK_TRUE, UINT64_MAX);
    readGPUTimestamps();
    uint32_t imageIndex;
    VkResult result = vkAcquireNextImageKHR(device->getDevice(), swapChain->getSwapchain(), UINT64_MAX, imageAvailableSemaphores[currentFrame], VK_NULL_HANDLE, &imageIndex);
    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        recreateSwapChain();
        return;
    }
    else if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
        throw std::runtime_error("failed to acquire swap chain image!");
    }

    updateVertexBuffer();
    updateUniformBuffer();
    vkResetFences(device->getDevice(), 1, &inFlightFences[currentFrame]);

    vkResetCommandBuffer(commandBuffers[currentFrame], 0);
    recordCommandBuffer(commandBuffers[currentFrame], imageIndex);

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

    VkSemaphore waitSemaphores[] = { imageAvailableSemaphores[currentFrame] };
    VkPipelineStageFlags waitStages[] = { VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = waitSemaphores;
    submitInfo.pWaitDstStageMask = waitStages;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffers[currentFrame];

    VkSemaphore signalSemaphores[] = { renderFinishedSemaphores[imageIndex] };
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = signalSemaphores;

    if (vkQueueSubmit(device->getGraphicsQueue(), 1, &submitInfo, inFlightFences[currentFrame]) != VK_SUCCESS) {
        throw std::runtime_error("failed to submit draw command buffer!");
    }

    if (timestampQueryPool != VK_NULL_HANDLE) {
        timestampPending[currentFrame] = true;
    }

    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;

    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = signalSemaphores;

    VkSwapchainKHR swapChains[] = { swapChain->getSwapchain() };
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = swapChains;
    presentInfo.pImageIndices = &imageIndex;

    result = vkQueuePresentKHR(device->getPresentQueue(), &presentInfo);

    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || framebufferResized) {
        framebufferResized = false;
        recreateSwapChain();
    }
    else if (result != VK_SUCCESS) {
        throw std::runtime_error("failed to present swap chain image!");
    }

    currentFrame = (currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
}

void Application::mainLoop() {
    using Clock = std::chrono::steady_clock;
    uint64_t frames = 0;
    uint64_t totalFrames = 0;
    auto start = Clock::now();
    auto lastReport = start;
    while (headless || !glfwWindowShouldClose(window->getWindow())) {
        if (headless) {
            double duration = std::chrono::duration<double>(Clock::now() - start).count();
            if (duration >= benchmarkDuration) break;
        }
        else {
            glfwPollEvents();
        }
        drawFrame();
        frames++;
        totalFrames++;
        auto now = Clock::now();
        double elapsed = std::chrono::duration<double>(now - lastReport).count();
        if (elapsed >= 1.0) {
            double fps = frames / elapsed;
            double frameTime = 1000.0 * elapsed / frames;
            std::cout << "FPS: " << fps << " | Frame time: " << frameTime << " ms";
            if (gpuTimeSamples > 0) {
                double avgGPUTime = gpuTimeSum / gpuTimeSamples;
                std::cout << " | GPU: " << avgGPUTime << " ms";
            }
            std::cout << '\n';
            gpuTimeSum = 0.0;
            gpuTimeSamples = 0;
            frames = 0;
            lastReport = now;
        }
    }
    vkDeviceWaitIdle(device->getDevice());
    double duration = std::chrono::duration<double>(Clock::now() - start).count();
    std::cout << "Average FPS: " << totalFrames / duration << '\n';
}

void Application::run() {
    const char* env = std::getenv("UNIFY_HEADLESS");
    headless = env && std::strcmp(env, "1") == 0;
    if (!headless) {
        window = new Window("Vulkan");
        window->setFramebufferResizeCallback(
            [this](int width, int height) {
                framebufferResized = true;
            }
        );
    }
    else {
        std::cout << "Native offscreen mode\n";
    }

    initVulkan();
    mainLoop();
    cleanup();
}

void Application::createTimestampQueryPool() {
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(device->getPhysicalDevice(), &properties);
    timestampPeriod = properties.limits.timestampPeriod;
    auto queueFamilies = device->findQueueFamilies(device->getPhysicalDevice(), surface);
    uint32_t queueCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device->getPhysicalDevice(), &queueCount, nullptr);
    std::vector<VkQueueFamilyProperties> queues(queueCount);
    vkGetPhysicalDeviceQueueFamilyProperties(device->getPhysicalDevice(), &queueCount, queues.data());
    timestampValidBits = queues[queueFamilies.graphicsFamily.value()].timestampValidBits;
    if (timestampPeriod <= 0 || timestampValidBits == 0) {
        std::cout << "GPU timestamps unsupported\n";
        return;
    }
    VkQueryPoolCreateInfo queryInfo{};
    queryInfo.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
    queryInfo.queryType = VK_QUERY_TYPE_TIMESTAMP;
    queryInfo.queryCount = MAX_FRAMES_IN_FLIGHT * 2;
    if (vkCreateQueryPool(device->getDevice(), &queryInfo, nullptr, &timestampQueryPool) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create timestamp query pool!");
    }
    timestampPending.resize(MAX_FRAMES_IN_FLIGHT, false);
    std::cout << "GPU timestamp period: " << timestampPeriod << " ns\n";
    std::cout << "GPU timestamp valid bits: " << timestampValidBits << '\n';
}

void Application::readGPUTimestamps() {
    if (timestampQueryPool == VK_NULL_HANDLE)
        return;

    if (!timestampPending[currentFrame])
        return;

    uint64_t timestamps[2]{};
    VkResult result = vkGetQueryPoolResults(device->getDevice(), timestampQueryPool, currentFrame * 2, 2, sizeof(timestamps), timestamps, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT);
    timestampPending[currentFrame] = false;
    if (result != VK_SUCCESS)
        return;

    uint64_t ticks = timestamps[1] - timestamps[0];
    if (timestampValidBits < 64) {
        uint64_t mask = (uint64_t(1) << timestampValidBits) - 1;
        ticks &= mask;
    }

    double gpuTimeMs = static_cast<double>(ticks) * timestampPeriod / 1e6;
    gpuTimeSum += gpuTimeMs;
    gpuTimeSamples++;
}

void Application::createDescriptorSetLayout() {
    VkDescriptorSetLayoutBinding uniformBinding{};
    uniformBinding.binding = 0;
    uniformBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    uniformBinding.descriptorCount = 1;
    uniformBinding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    uniformBinding.pImmutableSamplers = nullptr;
    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = 1;
    layoutInfo.pBindings = &uniformBinding;
    if (vkCreateDescriptorSetLayout(device->getDevice(), &layoutInfo, nullptr, &descriptorSetLayout) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create descriptor set layout!");
    }
}

void Application::createDescriptorPool() {
    VkDescriptorPoolSize poolSize{};
    poolSize.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    poolSize.descriptorCount = MAX_FRAMES_IN_FLIGHT;
    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = 1;
    poolInfo.pPoolSizes = &poolSize;
    poolInfo.maxSets = MAX_FRAMES_IN_FLIGHT;
    if (vkCreateDescriptorPool(device->getDevice(), &poolInfo, nullptr, &descriptorPool) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create descriptor pool!");
    }
}

void Application::createDescriptorSets() {
    std::vector<VkDescriptorSetLayout> layouts(MAX_FRAMES_IN_FLIGHT, descriptorSetLayout);
    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = descriptorPool;
    allocInfo.descriptorSetCount = MAX_FRAMES_IN_FLIGHT;
    allocInfo.pSetLayouts = layouts.data();
    descriptorSets.resize(MAX_FRAMES_IN_FLIGHT);
    if (vkAllocateDescriptorSets(device->getDevice(), &allocInfo, descriptorSets.data()) != VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate descriptor sets!");
    }
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        VkDescriptorBufferInfo bufferInfo{};
        bufferInfo.buffer = uniformBuffers[i];
        bufferInfo.offset = 0;
        bufferInfo.range = sizeof(FrameUniforms);
        VkWriteDescriptorSet descriptorWrite{};
        descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        descriptorWrite.dstSet = descriptorSets[i];
        descriptorWrite.dstBinding = 0;
        descriptorWrite.dstArrayElement = 0;
        descriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        descriptorWrite.descriptorCount = 1;
        descriptorWrite.pBufferInfo = &bufferInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &descriptorWrite, 0, nullptr);
    }
    std::cout << "Descriptor sets: " << descriptorSets.size() << '\n';
}

void Application::createUniformBuffers() {
    VkDeviceSize bufferSize = sizeof(FrameUniforms);
    uniformBuffers.resize(MAX_FRAMES_IN_FLIGHT);
    uniformBuffersMemory.resize(MAX_FRAMES_IN_FLIGHT);
    uniformBuffersMapped.resize(MAX_FRAMES_IN_FLIGHT);
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        createBuffer(bufferSize, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, uniformBuffers[i], uniformBuffersMemory[i]);
        if (vkMapMemory(device->getDevice(), uniformBuffersMemory[i], 0, bufferSize, 0, &uniformBuffersMapped[i]) != VK_SUCCESS) {
            throw std::runtime_error("Failed to map uniform buffer!");
        }
    }
    uniformStartTime = std::chrono::steady_clock::now();
    std::cout << "Uniform buffers: " << MAX_FRAMES_IN_FLIGHT << " x " << bufferSize << " bytes\n";
}

void Application::updateUniformBuffer() {
    VkExtent2D extent = swapChain->getExtent();
    frameUniforms.width = static_cast<float>(extent.width);
    frameUniforms.height = static_cast<float>(extent.height);
    frameUniforms.time = std::chrono::duration<float>(std::chrono::steady_clock::now() - uniformStartTime).count();
    frameUniforms.brightness = 1.0f;
    memcpy(uniformBuffersMapped[currentFrame], &frameUniforms, sizeof(FrameUniforms));
}

void Application::destroyUniformResources() {
    VkDevice logicalDevice = device->getDevice();
    vkDestroyDescriptorPool(logicalDevice, descriptorPool, nullptr);
    for (size_t i = 0; i < uniformBuffers.size(); i++) {
        vkUnmapMemory(logicalDevice, uniformBuffersMemory[i]);
        vkDestroyBuffer(logicalDevice, uniformBuffers[i], nullptr);
        vkFreeMemory(logicalDevice, uniformBuffersMemory[i], nullptr);
    }
    vkDestroyDescriptorSetLayout(logicalDevice, descriptorSetLayout, nullptr);
}

void Application::cleanup() {
    swapChain->cleanupSwapChain(device);
    vkDestroyBuffer(device->getDevice(), indexBuffer, nullptr);
    vkFreeMemory(device->getDevice(), indexBufferMemory, nullptr);
    destroyVertexBuffers();
    destroyRenderFinishedSemaphores();
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        if(!headless) vkDestroySemaphore(device->getDevice(), imageAvailableSemaphores[i], nullptr);
        vkDestroyFence(device->getDevice(), inFlightFences[i], nullptr);
    }
    if (timestampQueryPool != VK_NULL_HANDLE) {
        vkDestroyQueryPool(device->getDevice(), timestampQueryPool, nullptr);
    }
    vkDestroyCommandPool(device->getDevice(), commandPool, nullptr);
    pipeline->DeletePipeline(device);
    destroyUniformResources();
    delete pipeline;
    vkDestroyRenderPass(device->getDevice(), swapChain->getRenderPass(), nullptr);
    delete device;
    if (surface != VK_NULL_HANDLE) vkDestroySurfaceKHR(instance->getInstance(), surface, nullptr);
    delete swapChain;
    delete instance;
    delete window;
}
