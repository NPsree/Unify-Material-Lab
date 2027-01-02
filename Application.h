#pragma once

class Application {
public:
#ifdef UNIFY_IOS
    void startIOS(const void* layer, VkExtent2D extent);
    void frameIOS(VkExtent2D extent);
    double consumeGPUTimeIOS() {
        double average = gpuTimeSamples > 0 ? gpuTimeSum / gpuTimeSamples : -1.0;
        gpuTimeSum = 0.0;
        gpuTimeSamples = 0;
        return average;
    }

    void pauseIOS() {
        vkDeviceWaitIdle(device->getDevice());
    }

    void stopIOS() {
        pauseIOS();
        cleanup();
    }
#else
    void run();
#endif
    MaterialID createMaterial(const MaterialProperties& properties = {});
    MatMapID createMatMap(const MatMapProperties& properties);

private:

    // ====================================================================================================================================================//
    // STRUCTS                                                                                                                                             // 
    // ====================================================================================================================================================//

    // Blur Structs
    struct BlurPassWorkload {
        uint64_t dispatches = 0;
        uint64_t pixels = 0;
        uint64_t workgroups = 0;
        uint64_t skipped = 0;
    };

    struct GPUWorkload {
        uint64_t captureRequests = 0;
        uint64_t captures = 0;
        uint64_t capturePixels = 0;

        std::array<BlurPassWorkload, 14> blur{};
    };

    struct BlurPass {
        VkDescriptorSet descriptorSet = VK_NULL_HANDLE;
        VkImage destination = VK_NULL_HANDLE;
        VkExtent2D extent{};
        uint32_t upsample = 0;
        int32_t sourcePass = -1;
    };

    struct BlurTargets {
        std::array<Texture, 4> down{};
        std::array<Texture, 6> intermediate{};
        std::array<Texture, 4> output{};
        std::array<BlurPass, 14> passes{};
    };

    // Field Cache Structs
    struct alignas(16) FieldParameters {
        glm::uvec4 info;
        glm::vec4 pattern;
        glm::vec4 domain;
        glm::vec4 geometry;
        glm::uvec4 target;
        glm::vec4 ripple;
        glm::vec4 profile;
        glm::vec4 bounds;
    };
    static_assert(sizeof(FieldParameters) == 128);
    
    struct FieldCacheState {
        FieldParameters params{};
        float time = 0.0f;
        uint32_t flags = 0;
        bool valid = false;
        uint64_t revision = 0;
        glm::uvec2 extent{0u};
        bool mappingValid = false;
    };

    // Ripple Cache Structs
    struct alignas(16) RippleParameters {
        glm::vec4 domain;
        glm::vec4 geometry;
        glm::vec4 spatial;
        glm::vec4 derived;
        glm::uvec4 target;
        glm::vec4 profile;
        glm::vec4 inverseGeometry;
    };
    static_assert(sizeof(RippleParameters) == 112);

    // Film Thickness Cache Structs
    struct alignas(16) FilmThicknessParameters {
        glm::vec4 domain;
        glm::vec4 geometry;
        glm::uvec4 target;
    };
    static_assert(sizeof(FilmThicknessParameters) == 48);

    struct FilmThicknessCacheState {
        FilmThicknessParameters params{};
        bool valid = false;
    };

    // Element Disturbance Cache Structs
    struct alignas(16) DisturbanceParameters {
        glm::vec4 domain;
        glm::vec4 geometry;
        glm::vec4 pattern;
        glm::uvec4 target;
    };
    static_assert(sizeof(DisturbanceParameters) == 64);
    
    struct DisturbanceCacheState {
        DisturbanceParameters params{};
        bool valid = false;
        uint64_t revision = 0;
    };

    // Blended Material Disturbance Cache Structs
    struct alignas(16) BlendedDisturbanceParameters {
        glm::uvec4 target;
        glm::vec4 coefficients;
        glm::vec4 emboss;
        glm::vec4 boundary;
    };
    static_assert(sizeof(BlendedDisturbanceParameters) == 64);

    struct BlendedDisturbanceCacheState {
        BlendedDisturbanceParameters params{};
        uint64_t fieldRevision = 0;
        uint64_t baseRevision = 0;
        uint64_t patchRevision = 0;
        bool valid = false;
    };

    struct MarblePlanePair {
        std::array<float, 16 * 16 * 8> corners;
        int32_t z = 0;
        uint32_t seed = 0;
        bool valid = false;
    };

    // Thin - Film Fresnel Cache Structs
    struct alignas(16) ThinFilmParameters {
        glm::uvec4 info;
        glm::vec4 optics;
        glm::vec4 coefficients;
    };
    static_assert(sizeof(ThinFilmParameters) == 48);

    // Metallic Fresnel Cache Structs
    struct alignas(16) MetalParameters {
        glm::uvec4 info;
        glm::vec4 opticalA;
        glm::vec4 opticalB;
    };
    static_assert(sizeof(MetalParameters) == 48);

    // Spatial Shape Cache Structs
    struct alignas(16) SpatialShapeParameters {
        glm::uvec4 info;
        glm::vec4 domain;
    };
    static_assert(sizeof(SpatialShapeParameters) == 32);

    // Surface Coordinate Cache Structs
    struct alignas(16) SurfaceCoordinateParameters {
        glm::vec2 halfExtent;
        uint32_t layer;
        uint32_t elementID;
        glm::vec4 profile;
        glm::vec4 inverseGeometry;
        bool operator==(const SurfaceCoordinateParameters&) const = default;
    };
    static_assert(sizeof(SurfaceCoordinateParameters) == 48);
    static_assert(offsetof(SurfaceCoordinateParameters, profile) == 16);
    static_assert(offsetof(SurfaceCoordinateParameters, inverseGeometry) == 32);

    // Composition Structs
    struct RenderLayer {
        std::vector<uint32_t> elements;
        bool needsBackdrop = false;
    };

    struct BackdropCacheState {
        bool initialized = false;
        VkRect2D validRegion{};
        std::array<VkRect2D, 14> validBlurRegions{};
    };

    struct BackdropFrameHistory {
        bool valid = false;
        float time = 0.0f;
        std::vector<RenderLayer> layers;
        std::vector<uint8_t> elementData;
        std::vector<uint8_t> animatedElements;
        std::vector<glm::vec4> drawBounds;
        uint32_t testFlags = 0u;
    };

    struct BackdropPlan {
        uint32_t mask = 0u;
        std::array<VkRect2D, 14> regions{};
        VkRect2D captureRegion{};
        VkRect2D copyRegion{};
    };

    // ====================================================================================================================================================//
    // MEMBERS                                                                                                                                             // 
    // ====================================================================================================================================================//

    bool headless = false;
    bool deferredAcquire = false;
    bool splitSubmit = false;
    bool batchSubmit = false;
    bool earlyWait = false;
    int splitAfter = -1;
    bool stressBenchmark = false;
    uint32_t stressRippleTick = 0;
    double benchmarkDuration = 20.0;
    Window* window = nullptr;
    VulkanInstance* instance;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    Device* device;
    SwapChain* swapChain;

    // Pipelines
    GraphicsPipeline* pipeline = nullptr;
    GraphicsPipeline* presentationPipeline = nullptr;
    static constexpr uint32_t materialTypeCount = 5u;
    static constexpr uint32_t materialMaskCount = 1u << materialTypeCount;
    static constexpr uint32_t coatingMaskCount = 4u;
    static constexpr uint32_t velvetBit = 1u << 7u;
    static constexpr uint32_t pipelineVariantCount = materialMaskCount * coatingMaskCount * 2u;
    bool specializeVelvet = true;
    std::array<GraphicsPipeline*, pipelineVariantCount> materialVariants{};
    std::array<GraphicsPipeline*, pipelineVariantCount> deformedMaterialVariants{};
    bool specializeCoordinates = false;
    uint32_t getMaterialPipelineKey(const ElementGPU& element) const;
    GraphicsPipeline* textureVariant = nullptr;
    std::vector<GraphicsPipeline*> drawPipelines;
    
    VkCommandPool commandPool;
    std::vector<VkBuffer> elementBuffers;
    std::vector<VkDeviceMemory> elementBuffersMemory;
    std::vector<void*> elementBuffersMapped;
    VkDeviceSize elementBufferSize = 0;
    std::vector<VkCommandBuffer> commandBuffers;
    std::vector<VkSemaphore> imageAvailableSemaphores;
    std::vector<VkSemaphore> renderFinishedSemaphores;
    std::vector<VkFence> inFlightFences;
    uint32_t currentFrame = 0;
    uint32_t backdropSlotsPerFrame = 1;
    uint32_t activeBackdropSlot = 0;
    bool framebufferResized = false;

    // Element Pool Buffer Members
    std::array<VkBuffer, MAX_FRAMES_IN_FLIGHT> elementPoolBuffers{};
    std::array<VkDeviceMemory, MAX_FRAMES_IN_FLIGHT> elementPoolMemory{};
    std::array<void*, MAX_FRAMES_IN_FLIGHT> elementPoolMapped{};
    std::array<VkBuffer, MAX_FRAMES_IN_FLIGHT> rippleOverflowBuffers{};
    std::array<VkDeviceMemory, MAX_FRAMES_IN_FLIGHT> rippleOverflowMemory{};
    std::array<void*, MAX_FRAMES_IN_FLIGHT> rippleOverflowMapped{};
    VkDeviceSize rippleOverflowBufferSize = 0;
    size_t elementRenderCount = 0;
    uint32_t elementPoolCapacity = MAX_POOLED_ELEMENTS;
    uint32_t ripplePoolCapacity = MAX_ACTIVE_RIPPLES;

    // GPU Timestamp Members for GPU Profiling
    VkQueryPool timestampQueryPool = VK_NULL_HANDLE;
    double timestampPeriod = 0.0;
    uint32_t timestampValidBits = 0;
    std::vector<bool> timestampPending;
    double gpuTimeSum = 0.0;
    uint64_t gpuTimeSamples = 0;
    bool detailedGPUProfile = false;
    uint32_t timestampStride = 2;
    std::array<std::vector<std::string>, MAX_FRAMES_IN_FLIGHT> gpuStageLabels{};
    std::map<std::string, double> gpuStageTotals;
    uint64_t profileFrameCount = 0;
    std::array<GPUWorkload, MAX_FRAMES_IN_FLIGHT> frameWorkloads{};
    GPUWorkload workloadTotals{};

    // Descriptor Resources
    VkDescriptorSetLayout descriptorSetLayout = VK_NULL_HANDLE;
    VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
    std::vector<VkDescriptorSet> descriptorSets;
#ifdef UNIFY_SHARED_SAMPLERS
    static constexpr VkDescriptorType sceneImageType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
#else
    static constexpr VkDescriptorType sceneImageType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
#endif

    // Uniform Buffer Resources
    std::vector<VkBuffer> uniformBuffers;
    std::vector<VkDeviceMemory> uniformBuffersMemory;
    std::vector<void*> uniformBuffersMapped;
    FrameUniforms frameUniforms{};
    std::array<VkBuffer, MAX_FRAMES_IN_FLIGHT> ripplePoolBuffers{};
    std::array<VkDeviceMemory, MAX_FRAMES_IN_FLIGHT> ripplePoolMemory{};
    std::array<void*, MAX_FRAMES_IN_FLIGHT> ripplePoolMapped{};

    // Media Textures
    Texture backgroundTexture;
    Texture environmentTexture; 
    Texture irradianceTexture{};
    Texture fibreTexture{};
    std::vector<Texture> backdropTextures;
    VkDescriptorSetLayout blurSetLayout = VK_NULL_HANDLE;
    VkPipelineLayout blurLayout = VK_NULL_HANDLE;
    VkPipeline blurPipeline = VK_NULL_HANDLE;
    std::vector<BlurTargets> blurTargets;
    VkDescriptorPool blurDescriptorPool = VK_NULL_HANDLE;

    // Procedural Field Cache
    std::array<std::vector<FieldCacheState>, MAX_FRAMES_IN_FLIGHT> fieldHistory;
    uint64_t fieldsGenerated = 0;
    uint64_t fieldsReused = 0;
    std::vector<FieldParameters> fieldParameters;
    std::array<bool, MAX_FRAMES_IN_FLIGHT> fieldInitialized{};
    bool anchorMatMaps = false;
    bool freezeMatMaps = false;
    uint32_t fieldResolution = 256;
    uint32_t fieldLayerCount = 0;
    bool spatialEmbossCacheEnabled = false;
    std::array<Texture, MAX_FRAMES_IN_FLIGHT> fieldTextures{};
    VkDescriptorSetLayout fieldSetLayout = VK_NULL_HANDLE;
    VkPipelineLayout fieldLayout = VK_NULL_HANDLE;
    VkPipeline fieldPipeline = VK_NULL_HANDLE;
    VkDescriptorPool fieldDescriptorPool = VK_NULL_HANDLE;
    std::array<VkDescriptorSet, MAX_FRAMES_IN_FLIGHT> fieldDescriptorSets{};
    bool aspectMatMapFields = false;
    bool matMapMappingCache = false;
    std::vector<glm::uvec2> fieldExtents;

    // MatMap Animation Lattice
    uint32_t matMapLatticeMode = 0;
    VkBuffer matMapLatticeBuffer = VK_NULL_HANDLE;
    VkDeviceMemory matMapLatticeMemory = VK_NULL_HANDLE;
    VkDeviceSize matMapLatticeBytes = 0;
    std::vector<glm::uvec2> matMapLatticeOffsets;

    // Ripple Field Cache
    uint32_t rippleResolution = 256;
    uint32_t rippleLayerCount = 0;
    bool rippleCacheEnabled = true;
    std::vector<RippleParameters> rippleParameters;
    std::array<Texture, MAX_FRAMES_IN_FLIGHT> rippleTextures{};
    std::array<bool, MAX_FRAMES_IN_FLIGHT> rippleInitialized{};
    VkDescriptorSetLayout rippleSetLayout = VK_NULL_HANDLE;
    VkPipelineLayout rippleLayout = VK_NULL_HANDLE;
    VkPipeline ripplePipeline = VK_NULL_HANDLE;
    VkDescriptorPool rippleDescriptorPool = VK_NULL_HANDLE;
    std::array<VkDescriptorSet, MAX_FRAMES_IN_FLIGHT> rippleDescriptorSets{};

    // Film Thickness Cache
    uint32_t filmThicknessResolution = 256;
    uint32_t filmThicknessLayerCount = 0;
    uint32_t filmAnimationPlanes = 1u;
    std::vector<glm::vec4> filmPlayback;
    bool filmThicknessCacheEnabled = true;
    std::vector<FilmThicknessParameters> filmThicknessParameters;
    std::array<Texture, MAX_FRAMES_IN_FLIGHT> filmThicknessTextures{};
    std::array<bool, MAX_FRAMES_IN_FLIGHT> filmThicknessInitialized{};
    VkDescriptorSetLayout filmThicknessSetLayout = VK_NULL_HANDLE;
    VkPipelineLayout filmThicknessLayout = VK_NULL_HANDLE;
    VkPipeline filmThicknessPipeline = VK_NULL_HANDLE;
    VkDescriptorPool filmThicknessDescriptorPool = VK_NULL_HANDLE;
    std::array<VkDescriptorSet, MAX_FRAMES_IN_FLIGHT> filmThicknessDescriptorSets{};
    std::array<std::vector<FilmThicknessCacheState>, MAX_FRAMES_IN_FLIGHT> filmThicknessHistory;
    uint64_t filmThicknessGenerated = 0;
    uint64_t filmThicknessReused = 0;

    // Element Disturbance Cache
    uint32_t elementDisturbanceResolution = 256;
    uint32_t elementDisturbanceLayerCount = 0;
    bool elementDisturbanceCacheEnabled = true;
    std::vector<DisturbanceParameters> elementDisturbanceParameters;
    std::array<Texture, MAX_FRAMES_IN_FLIGHT> elementDisturbanceTextures{};
    std::array<bool, MAX_FRAMES_IN_FLIGHT> elementDisturbanceInitialized{};
    std::array<std::vector<DisturbanceCacheState>, MAX_FRAMES_IN_FLIGHT> elementDisturbanceHistory;
    uint64_t elementDisturbancesGenerated = 0;
    uint64_t elementDisturbancesReused = 0;
    VkDescriptorSetLayout elementDisturbanceSetLayout = VK_NULL_HANDLE;
    VkPipelineLayout elementDisturbanceLayout = VK_NULL_HANDLE;
    VkPipeline elementDisturbancePipeline = VK_NULL_HANDLE;
    VkDescriptorPool elementDisturbanceDescriptorPool = VK_NULL_HANDLE;
    std::array<VkDescriptorSet, MAX_FRAMES_IN_FLIGHT> elementDisturbanceDescriptorSets{};

    // Material Disturbance Cache
    uint32_t materialDisturbanceResolution = 256;
    uint32_t materialDisturbanceLayerCount = 0;
    bool materialDisturbanceCacheEnabled = true;
    std::vector<DisturbanceParameters> materialDisturbanceParameters;
    std::array<Texture, MAX_FRAMES_IN_FLIGHT> materialDisturbanceTextures{};
    std::array<bool, MAX_FRAMES_IN_FLIGHT> materialDisturbanceInitialized{};
    std::array<std::vector<DisturbanceCacheState>, MAX_FRAMES_IN_FLIGHT> materialDisturbanceHistory;
    uint64_t materialDisturbancesGenerated = 0;
    uint64_t materialDisturbancesReused = 0;
    VkDescriptorSetLayout materialDisturbanceSetLayout = VK_NULL_HANDLE;
    VkPipelineLayout materialDisturbanceLayout = VK_NULL_HANDLE;
    VkPipeline materialDisturbancePipeline = VK_NULL_HANDLE;
    VkDescriptorPool materialDisturbanceDescriptorPool = VK_NULL_HANDLE;
    std::array<VkDescriptorSet, MAX_FRAMES_IN_FLIGHT> materialDisturbanceDescriptorSets{};

    // Blended Material Disturbance Cache
    uint32_t blendedDisturbanceResolution = 256;
    uint32_t blendedDisturbanceLayerCount = 0;
    bool blendedDisturbanceCacheEnabled = true;
    std::vector<BlendedDisturbanceParameters> blendedDisturbanceParameters;
    std::array<Texture, MAX_FRAMES_IN_FLIGHT> blendedDisturbanceTextures{};
    std::array<bool, MAX_FRAMES_IN_FLIGHT> blendedDisturbanceInitialized{};
    VkDescriptorSetLayout blendedDisturbanceSetLayout = VK_NULL_HANDLE;
    VkPipelineLayout blendedDisturbanceLayout = VK_NULL_HANDLE;
    VkPipeline blendedDisturbancePipeline = VK_NULL_HANDLE;
    VkDescriptorPool blendedDisturbanceDescriptorPool = VK_NULL_HANDLE;
    std::array<VkDescriptorSet, MAX_FRAMES_IN_FLIGHT> blendedDisturbanceDescriptorSets{};
    std::array<std::vector<BlendedDisturbanceCacheState>, MAX_FRAMES_IN_FLIGHT> blendedDisturbanceHistory;
    uint64_t blendedDisturbancesGenerated = 0;
    uint64_t blendedDisturbancesReused = 0;

    // Marble Disturbance Cache
    static constexpr size_t marbleFieldBytes = 2 * 16 * 16 * 4 * sizeof(float);
    std::vector<std::array<MarblePlanePair, 2>> marblePairs;
    std::array<VkBuffer, MAX_FRAMES_IN_FLIGHT> marbleBuffers{};
    std::array<VkDeviceMemory, MAX_FRAMES_IN_FLIGHT> marbleMemory{};
    std::array<void*, MAX_FRAMES_IN_FLIGHT> marbleMapped{};

    // Thin-film Fresnel Cache
    uint32_t thinFilmResolution = 256;
    uint32_t thinFilmLayerCount = 0;
    Texture thinFilmTexture{};
    std::vector<ThinFilmParameters> thinFilmParameters;
    VkDescriptorSetLayout thinFilmSetLayout = VK_NULL_HANDLE;
    VkPipelineLayout thinFilmLayout = VK_NULL_HANDLE;
    VkPipeline thinFilmPipeline = VK_NULL_HANDLE;

    // Metallic Fresnel Cache
    uint32_t metalResolution = 256;
    uint32_t metalLayerCount = 0;
    uint32_t metalCacheHeight = 1;
    Texture metalTexture{};
    std::vector<MetalParameters> metalParameters;
    VkDescriptorSetLayout metalSetLayout = VK_NULL_HANDLE;
    VkPipelineLayout metalLayout = VK_NULL_HANDLE;
    VkPipeline metalPipeline = VK_NULL_HANDLE;

    // Universal Refraction Cache
    bool opticalCacheEnabled = false;
    std::vector<std::array<float, 8>> opticalRows;
    uint32_t refractionResolution = 256;
    Texture refractionTexture{};
    VkDescriptorSetLayout refractionSetLayout = VK_NULL_HANDLE;
    VkPipelineLayout refractionLayout = VK_NULL_HANDLE;
    VkPipeline refractionPipeline = VK_NULL_HANDLE;

    // Separable Shape Cache
    uint32_t shapeResolution = 512;
    static constexpr uint32_t shapeExponentCount = 32;
    Texture shapeTexture{};
    VkDescriptorSetLayout shapeSetLayout = VK_NULL_HANDLE;
    VkPipelineLayout shapeLayout = VK_NULL_HANDLE;
    VkPipeline shapePipeline = VK_NULL_HANDLE;

    // Spatial Shape Cache
    uint32_t spatialShapeResolution = 512;
    uint32_t spatialShapeLayerCount = 0;
    Texture spatialShapeTexture{};
    std::vector<SpatialShapeParameters> spatialShapeParameters;
    VkDescriptorSetLayout spatialShapeSetLayout = VK_NULL_HANDLE;
    VkPipelineLayout spatialShapeLayout = VK_NULL_HANDLE;
    VkPipeline spatialShapePipeline = VK_NULL_HANDLE;

    // Surface Coordinate Cache
    bool surfaceCoordinateCacheEnabled = true;
    bool surfaceCoordinateCompare = false;
    uint32_t surfaceCoordinateResolution = 64;
    uint32_t surfaceCoordinateLayerCount = 0;
    uint32_t surfaceCoordinateBanks = 1;
    bool dynamicSurfaceCoordinates = false;
    Texture surfaceCoordinateTexture{};
    VkDescriptorSetLayout surfaceCoordinateSetLayout = VK_NULL_HANDLE;
    VkPipelineLayout surfaceCoordinateLayout = VK_NULL_HANDLE;
    VkPipeline surfaceCoordinatePipeline = VK_NULL_HANDLE;
    VkDescriptorPool surfaceCoordinateDescriptorPool = VK_NULL_HANDLE;
    VkDescriptorSet surfaceCoordinateDescriptorSet = VK_NULL_HANDLE;
    std::vector<SurfaceCoordinateParameters> surfaceCoordinateParameters;
    std::vector<SurfaceCoordinateParameters> surfaceCoordinateHistory;
    bool surfaceCoordinatePending = false;

    // Universal Emboss Cache
    uint32_t embossResolution = 256;
    Texture embossTexture{};
    VkDescriptorSetLayout embossSetLayout = VK_NULL_HANDLE;
    VkPipelineLayout embossLayout = VK_NULL_HANDLE;
    VkPipeline embossPipeline = VK_NULL_HANDLE;

    // Cumulative Surface Geometry Cache
    bool surfaceCacheEnabled = false;
    uint32_t surfaceResolution = 256;
    uint32_t surfaceLayers = 0;
    std::array<Texture, MAX_FRAMES_IN_FLIGHT> surfaceTextures{};
    VkPipeline surfacePipeline = VK_NULL_HANDLE;
    void createSurfaceCache(const VkSpecializationInfo& specialization);
    void recordSurfaceGeneration(VkCommandBuffer commandBuffer);
    void destroySurfaceCache();

    // Composition Resources
    bool temporalBackdropCache = false;
    bool retainedScene = false;
    bool regionalScene = false;
    uint64_t damageFrames = 0;
    uint64_t damagePixels = 0;
    uint64_t damageRectangles = 0;
    uint64_t scenesReused = 0;
    uint64_t scenesRendered = 0;
    std::vector<BackdropCacheState> backdropCacheStates;
    std::array<BackdropFrameHistory, MAX_FRAMES_IN_FLIGHT> backdropHistory{};
    VkRect2D validBackdropRegion{};
    VkRect2D dirtyBackdropRegion{};
    std::array<VkRect2D, 14> validBlurRegions{};

    VkRenderPass sceneRenderPass = VK_NULL_HANDLE;
    VkRenderPass sceneLoadRenderPass = VK_NULL_HANDLE;
    std::array<Texture, MAX_FRAMES_IN_FLIGHT> sceneTextures{};
    std::array<VkFramebuffer, MAX_FRAMES_IN_FLIGHT> sceneFramebuffers{};

    // Spectral Properties
    VkBuffer spectralBuffer = VK_NULL_HANDLE;
    VkDeviceMemory spectralBufferMemory = VK_NULL_HANDLE;
    VkDeviceSize spectralBufferSize = 0;
    VkBuffer spectralPoolBuffer = VK_NULL_HANDLE;
    VkDeviceMemory spectralPoolMemory = VK_NULL_HANDLE;
    uint32_t spectralMode = 1;
    uint32_t spectralMaximum = 64;

    // Material Properties
    std::vector<MaterialProperties> materials{MaterialProperties{}};
    VkBuffer materialBuffer = VK_NULL_HANDLE;
    VkDeviceMemory materialBufferMemory = VK_NULL_HANDLE;
    VkDeviceSize materialBufferSize = 0;
    VkBuffer materialPoolBuffer = VK_NULL_HANDLE;
    VkDeviceMemory materialPoolMemory = VK_NULL_HANDLE;
    uint32_t materialPoolCapacity = MAX_MATERIALS;

    // MatMap Properties
    std::vector<MatMapProperties> matMaps;
    std::vector<MatMapGPU> gpuMatMaps;
    VkBuffer matMapBuffer = VK_NULL_HANDLE;
    VkDeviceMemory matMapBufferMemory = VK_NULL_HANDLE;
    VkDeviceSize matMapBufferSize = 0;
    VkBuffer matMapPoolBuffer = VK_NULL_HANDLE;
    VkDeviceMemory matMapPoolMemory = VK_NULL_HANDLE;
    uint32_t matMapPoolCapacity = MAX_MATMAPS;

    // Visibility Analysis Resources
    int visLayer = -1;
    VkExtent2D visSize{};
    std::vector<RenderLayer> visLayers;
    std::vector<uint32_t> visHeat;
    std::vector<uint32_t> visReplay;

    // Shader Profiling Resources
    VkDeviceSize shaderProfileBytes = 0;
    std::array<VkBuffer, MAX_FRAMES_IN_FLIGHT> shaderProfileBuffers{};
    std::array<VkDeviceMemory, MAX_FRAMES_IN_FLIGHT> shaderProfileMemory{};
    std::array<void*, MAX_FRAMES_IN_FLIGHT> shaderProfileMapped{};
    std::vector<uint64_t> shaderProfileTotals;
    std::vector<uint64_t> shaderProfileCounts;
    bool spectralBudget = false;

    // Noise Lattice Cache
    VkDeviceSize noiseCacheBytes = 0;
    std::array<VkBuffer, MAX_FRAMES_IN_FLIGHT> noiseCacheBuffers{};
    std::array<VkDeviceMemory, MAX_FRAMES_IN_FLIGHT> noiseCacheMemory{};
    std::array<void*, MAX_FRAMES_IN_FLIGHT> noiseCacheMapped{};

    // ====================================================================================================================================================//
    // METHODS                                                                                                                                             // 
    // ====================================================================================================================================================//

    void initVulkan();
    void createSurface();

    void createCommandPool();

    uint32_t findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties);
    void createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, VkBuffer& buffer, VkDeviceMemory& bufferMemory);
    void copyBuffer(VkBuffer srcBuffer, VkBuffer dstBuffer, VkDeviceSize size);
    void createElementBuffers();
    void updateElementBuffer();
    void prepareRipples(ElementGPU& E) const;
    void destroyElementBuffers();
    void createCommandBuffers();
    void createSyncObjects();
    void createRenderFinishedSemaphores();
    void destroyRenderFinishedSemaphores();
    void recreateSwapChain();

    void recordScene(VkCommandBuffer commandBuffer, const std::function<VkCommandBuffer()>& splitHere = {});
    void recordPresentation(VkCommandBuffer commandBuffer, uint32_t imageIndex);
    void drawFrame();
    void drawOffscreenFrame();
    void mainLoop();

    // GPU Timestamp Methods for GPU Profiling
    void createTimestampQueryPool();
    void readGPUTimestamps();
    void markGPUStage(VkCommandBuffer commandBuffer, const std::string& label);
    void printWorkloadProfile() const;

    // Descriptor Methods
    void createDescriptorSetLayout();
    void createDescriptorPool();
    void createDescriptorSets();

    // Frame Uniform Methods
    void createUniformBuffers();
    void updateUniformBuffer();
    void destroyUniformResources();

    // Media Texture Methods
    Texture loadTexture(const char* path, bool environment = false);
    void destroyTexture(Texture& texture);
    Texture createStorageTexture(VkExtent2D extent, uint32_t layers = 1, VkImageViewType viewType = VK_IMAGE_VIEW_TYPE_2D, VkFormat format = VK_FORMAT_R16G16B16A16_SFLOAT);
    void createBlurPipeline();
    void destroyBlurPipeline();
    void createBlurTargets();
    void destroyBlurTargets();
    void createBlurDescriptors();
    void destroyBlurDescriptors();
    BackdropPlan planBackdropBlur(uint32_t slot, uint32_t mask, VkRect2D outputRegion, VkRect2D validRegion, VkRect2D dirtyRegion) const;
    bool recordBackdropBlur(VkCommandBuffer commandBuffer, const BackdropPlan& plan);
    void prepareSceneForRegionalRendering(VkCommandBuffer commandBuffer);
    uint32_t getRequiredBlurMask(const RenderLayer& layer) const;
    void bakeMaterialMap(Texture& target, VkExtent2D extent, VkPipeline pipeline, VkSamplerAddressMode addressV);

    // Procedural Field Cache Methods
    void createFieldCache();
    void destroyFieldCache();
    void createFieldPipeline();
    void destroyFieldPipeline();
    void createFieldDescriptors();
    void destroyFieldDescriptors();
    void recordFieldGeneration(VkCommandBuffer commandBuffer);
    bool isFieldAnimated(const FieldParameters& params) const;
    glm::uvec2 getFieldExtent(glm::vec2 size) const;

    // MatMap Animation Lattice Methods
    void createMatMapLattice();
    void destroyMatMapLattice();

    // Ripple Field Cache Methods
    void createRippleCache();
    void destroyRippleCache();
    void createRipplePipeline();
    void destroyRipplePipeline();
    void createRippleDescriptors();
    void destroyRippleDescriptors();
    void recordRippleGeneration(VkCommandBuffer commandBuffer);

    // Film Thickness Cache Methods
    void createFilmThicknessCache();
    void destroyFilmThicknessCache();
    void createFilmThicknessPipeline();
    void destroyFilmThicknessPipeline();
    void createFilmThicknessDescriptors();
    void destroyFilmThicknessDescriptors();
    void recordFilmThicknessGeneration(VkCommandBuffer commandBuffer);

    // Element Disturbance Cache Methods
    void createElementDisturbanceCache();
    void destroyElementDisturbanceCache();
    void createElementDisturbancePipeline();
    void destroyElementDisturbancePipeline();
    void createElementDisturbanceDescriptors();
    void destroyElementDisturbanceDescriptors();
    void recordElementDisturbanceGeneration(VkCommandBuffer commandBuffer);

    // Material Disturbance Cache Methods
    void createMaterialDisturbanceCache();
    void destroyMaterialDisturbanceCache();
    void createMaterialDisturbancePipeline();
    void destroyMaterialDisturbancePipeline();
    void createMaterialDisturbanceDescriptors();
    void destroyMaterialDisturbanceDescriptors();
    void recordMaterialDisturbanceGeneration(VkCommandBuffer commandBuffer);

    // Blended Material Disturbance Cache Methods
    void createBlendedDisturbanceCache();
    void destroyBlendedDisturbanceCache();
    void createBlendedDisturbancePipeline();
    void destroyBlendedDisturbancePipeline();
    void createBlendedDisturbanceDescriptors();
    void destroyBlendedDisturbanceDescriptors();
    void recordBlendedDisturbanceGeneration(VkCommandBuffer commandBuffer);

    // Thin-film Fresnel Cache Methods
    void createThinFilmCache();
    void destroyThinFilmCache();
    void createThinFilmPipeline();
    void destroyThinFilmPipeline();
    void generateThinFilmCache();

    // Metal Fresnel Cache Methods
    void createMetalCache();
    void destroyMetalCache();
    void createMetalPipeline();
    void destroyMetalPipeline();
    void generateMetalCache();

    // Universal Refraction Cache Methods
    void createRefractionCache();
    void destroyRefractionCache();
    void createRefractionPipeline();
    void destroyRefractionPipeline();
    void generateRefractionCache();

    // Separable Shape Cache Methods
    void createShapeCache();
    void destroyShapeCache();
    void createShapePipeline();
    void destroyShapePipeline();
    void generateShapeCache();

    // Spatial Shape Cache Methods
    void createSpatialShapeCache();
    void destroySpatialShapeCache();
    void createSpatialShapePipeline();
    void destroySpatialShapePipeline();
    void generateSpatialShapeCache();

    // Surface Coordinate Cache Methods
    void createSurfaceCoordinateCache();
    void destroySurfaceCoordinateCache();
    void createSurfaceCoordinatePipeline();
    void destroySurfaceCoordinatePipeline();
    void createSurfaceCoordinateDescriptors();
    void recordSurfaceCoordinateGeneration(VkCommandBuffer commandBuffer);
    void commitSurfaceCoordinateGeneration();

    // Universal Emboss Cache Methods
    void createEmbossCache();
    void destroyEmbossCache();
    void createEmbossPipeline();
    void destroyEmbossPipeline();
    void generateEmbossCache();

    // Composition Methods
    Texture createCompositionImage(VkImageUsageFlags usage);
    void createSceneRenderPass();
    void createSceneTargets();
    void destroySceneTargets();
    void updateSceneDescriptors();
    void prepareSceneForPresentation(VkCommandBuffer commandBuffer);
    void captureBackdrop(VkCommandBuffer commandBuffer, VkRect2D captureRegion);
    void prepareBackdropForFrame(VkCommandBuffer commandBuffer);
    bool requiresBackdrop(const ElementGPU& element) const;
    glm::vec4 getDrawBounds(const ElementGPU& E) const;
    float getDrawPadding(const ElementGPU& E, const PreparedGeometry& G, float rippleBound, bool rippleActive) const;
    float getRippleMagnitudeBound(const ElementGPU& E) const;
    glm::vec4 getSampleBounds(const ElementGPU& E, bool includeBlur = true) const;
    float getMaximumSurfaceHeight(const ElementGPU& E, float b) const;
    float getMaximumGlassBlurLevel(const GlassProperties& glass, float b, float H_max) const;
    std::vector<RenderLayer> buildRenderLayers() const;
    glm::vec2 getBlurFootprint(uint32_t level) const;
    VkRect2D getBlurOutputRegion(const RenderLayer& layer) const;
    void markBackdropDirty(const RenderLayer& layer);
    bool isBackdropContributorAnimated(const ElementGPU& E) const;
    std::vector<VkRect2D> buildDamageRegions(const std::vector<glm::vec4>& bounds) const;

    // Material Methods
    void createMaterialBuffer();
    void destroyMaterialBuffer();

    // MatMap Methods
    void createMatMapBuffer();
    void destroyMatMapBuffer();

    // Visibility Analysis Methods
    void analyseVisibility(const uint32_t* data);
    void replayVisibility(int s, bool includeOverlay, bool expandBlur);

    // Shader Profiling Methods
    void createShaderProfileBuffers();
    void readShaderProfile(uint32_t frameIndex);
    void printShaderProfile();
    void destroyShaderProfileBuffers();

    // Noise Lattice Cache Methods
    void createNoiseCache();
    void updateNoiseCache();
    void destroyNoiseCache();
    bool prepareMarbleLattice(const DisturbanceParameters& params);

    void cleanup();

};
