#pragma once

class Application {
public:
	void run();

private:
    bool headless = false;
    double benchmarkDuration = 20.0;
    Window* window = nullptr;
    VulkanInstance* instance;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    Device* device;
    SwapChain* swapChain;
    GraphicsPipeline* pipeline;
    VkCommandPool commandPool;
    std::vector<VkBuffer> vertexBuffers;
    std::vector<VkDeviceMemory> vertexBuffersMemory;
    std::vector<void*> vertexBuffersMapped;
    std::vector<bool> vertexBuffersDirty;
    VkDeviceSize vertexBufferSize = 0;
    VkBuffer indexBuffer;
    VkDeviceMemory indexBufferMemory;
    std::vector<VkCommandBuffer> commandBuffers;
    std::vector<VkSemaphore> imageAvailableSemaphores;
    std::vector<VkSemaphore> renderFinishedSemaphores;
    std::vector<VkFence> inFlightFences;
    uint32_t currentFrame = 0;
    bool framebufferResized = false;

    // GPU Timestamp members for GPU Profiling
    VkQueryPool timestampQueryPool = VK_NULL_HANDLE;
    double timestampPeriod = 0.0;
    uint32_t timestampValidBits = 0;
    std::vector<bool> timestampPending;
    double gpuTimeSum = 0.0;
    uint64_t gpuTimeSamples = 0;

    // Descriptor resources
    VkDescriptorSetLayout descriptorSetLayout = VK_NULL_HANDLE;
    VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
    std::vector<VkDescriptorSet> descriptorSets;

    // Uniform buffer resources
    std::vector<VkBuffer> uniformBuffers;
    std::vector<VkDeviceMemory> uniformBuffersMemory;
    std::vector<void*> uniformBuffersMapped;
    FrameUniforms frameUniforms{};

    std::chrono::steady_clock::time_point uniformStartTime;

    void initVulkan();
    void createSurface();

    void createCommandPool();

    uint32_t findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties);
    void createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, VkBuffer& buffer, VkDeviceMemory& bufferMemory);
    void copyBuffer(VkBuffer srcBuffer, VkBuffer dstBuffer, VkDeviceSize size);
    void createVertexBuffers();
    void updateVertexBuffer();
    void destroyVertexBuffers();
    void createIndexBuffer();
    void createCommandBuffers();
    void createSyncObjects();
    void createRenderFinishedSemaphores();
    void destroyRenderFinishedSemaphores();
    void recreateSwapChain();

    void recordCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex);
    void drawFrame();
    void drawOffscreenFrame();
    void mainLoop();

    // GPU Timestamp methods for GPU Profiling
    void createTimestampQueryPool();
    void readGPUTimestamps();

    // Descriptor Methods
    void createDescriptorSetLayout();
    void createDescriptorPool();
    void createDescriptorSets();

    // Frame Uniform Methods
    void createUniformBuffers();
    void updateUniformBuffer();
    void destroyUniformResources();

    void cleanup();

};