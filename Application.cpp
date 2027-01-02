#include "Common.h"
#define STB_IMAGE_IMPLEMENTATION
#include "External/stb_image.h"

namespace {
    using ProfileClock = std::chrono::steady_clock;

    double fenceTime = 0.0;
    double acquireTime = 0.0;
    double presentTime = 0.0;

    double elapsedMs(ProfileClock::time_point start) {
        return std::chrono::duration<double, std::milli>(ProfileClock::now() - start).count();
    }
}

uint32_t Application::getMaterialPipelineKey(const ElementGPU& element) const {
    auto materialKey = [&](uint32_t id) {
        const auto& material = materials.at(id);
        const auto& coating = material.coating;
        uint32_t type = static_cast<uint32_t>(material.type);
        if (type >= materialTypeCount)
            throw std::runtime_error("Invalid material type!");
        uint32_t mask = 1u << type;
        uint32_t coat = coating.coverage > 0.0f ? static_cast<uint32_t>(coating.type) : 0u;
        bool paper = material.type == MaterialType::Paper;
        bool velvet = paper && (!specializeVelvet || material.paper.sheen > 0.0f);
        return mask | (coat << materialTypeCount) | (velvet ? velvetBit : 0u);
    };

    if (element.surfaceType == static_cast<uint32_t>(SurfaceType::MatMap)) {
        const auto& map = matMaps.at(element.surfaceID);
        return materialKey(map.baseMaterial) | materialKey(map.patchMaterial);
    }

    return materialKey(element.surfaceID);
}

void Application::initVulkan() {
    const char* deferredEnv = std::getenv("UNIFY_DEFERRED_ACQUIRE");
    deferredAcquire = !headless && deferredEnv && std::strcmp(deferredEnv, "1") == 0;
    std::cout << "Deferred acquisition: " << (deferredAcquire ? "ON" : "OFF") << '\n';
    const char* splitEnv = std::getenv("UNIFY_SPLIT_SUBMIT");
    splitSubmit = deferredAcquire || (splitEnv && std::strcmp(splitEnv, "1") == 0);
    std::cout << "Split submission: " << (splitSubmit ? "ON" : "OFF") << '\n';
    const char* batchEnv = std::getenv("UNIFY_BATCH_SUBMIT");
    batchSubmit = splitSubmit && !deferredAcquire && batchEnv && std::strcmp(batchEnv, "1") == 0;
    std::cout << "Batched submission: " << (batchSubmit ? "ON" : "OFF") << '\n';
    const char* earlyWaitEnv = std::getenv("UNIFY_EARLY_WAIT");
    earlyWait = !headless && splitSubmit && !deferredAcquire && earlyWaitEnv && std::strcmp(earlyWaitEnv, "1") == 0;
    std::cout << "Early acquisition wait: " << (earlyWait ? "ON" : "OFF") << '\n';
    const char* splitAfterEnv = std::getenv("UNIFY_SPLIT_AFTER");
    if (!headless && splitSubmit && !earlyWait && !batchSubmit && splitAfterEnv) {
        char* end = nullptr;
        long value = std::strtol(splitAfterEnv, &end, 10);
        if (end != splitAfterEnv && *end == '\0' && value >= 0 && value <= 3) {
            splitAfter = static_cast<int>(value);
        }
    }
    std::cout << "Split after layers: " << splitAfter << '\n';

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
    swapChain->createFramebuffers(device);
    createSceneRenderPass();
    backdropSlotsPerFrame = std::max(1u, static_cast<uint32_t>(EM.count()));
    temporalBackdropCache = true;
    const char* retainedSceneEnv = std::getenv("UNIFY_RETAINED_SCENE");
    retainedScene = retainedSceneEnv && std::strcmp(retainedSceneEnv, "1") == 0;
    std::cout << "Retained scene: " << (retainedScene ? "ON" : "OFF") << '\n';
    const char* regionalSceneEnv = std::getenv("UNIFY_REGIONAL_SCENE");
    regionalScene = retainedScene && regionalSceneEnv && std::strcmp(regionalSceneEnv, "1") == 0;
    std::cout << "Regional scene: " << (regionalScene ? "ON" : "OFF") << '\n';
    createSceneTargets();

    // Pool Capacity Configuration and Specialisation
    const char* materialLimitEnv = std::getenv("UNIFY_MATERIAL_UBO_LIMIT");
    const char* matMapLimitEnv = std::getenv("UNIFY_MATMAP_UBO_LIMIT");
    const char* elementLimitEnv = std::getenv("UNIFY_ELEMENT_UBO_LIMIT");
    const char* rippleLimitEnv = std::getenv("UNIFY_RIPPLE_UBO_LIMIT");
    const char* spectralModeEnv = std::getenv("UNIFY_SPECTRAL_MODE");
    const char* spectralMaxEnv = std::getenv("UNIFY_SPECTRAL_MAX");
    materialPoolCapacity = materialLimitEnv ? static_cast<uint32_t>(std::min(std::strtoul(materialLimitEnv, nullptr, 10), static_cast<unsigned long>(MAX_MATERIALS)))       : MAX_MATERIALS;
    matMapPoolCapacity   = matMapLimitEnv   ? static_cast<uint32_t>(std::min(std::strtoul(matMapLimitEnv  , nullptr, 10), static_cast<unsigned long>(MAX_MATMAPS)))         : MAX_MATMAPS;
    elementPoolCapacity  = elementLimitEnv  ? static_cast<uint32_t>(std::min(std::strtoul(elementLimitEnv , nullptr, 10), static_cast<unsigned long>(MAX_POOLED_ELEMENTS))) : MAX_POOLED_ELEMENTS;
    ripplePoolCapacity   = rippleLimitEnv   ? static_cast<uint32_t>(std::min(std::strtoul(rippleLimitEnv  , nullptr, 10), static_cast<unsigned long>(MAX_ACTIVE_RIPPLES)))  : MAX_ACTIVE_RIPPLES;
    
    if (spectralModeEnv) {
        if (std::strcmp(spectralModeEnv, "fixed") == 0) spectralMode = 0u;
        else if (std::strcmp(spectralModeEnv, "specialized") == 0) spectralMode = 1u;
        else if (std::strcmp(spectralModeEnv, "dynamic") == 0) spectralMode = 2u;
        else throw std::runtime_error("Invalid spectral sampling mode!");
    }

    if (spectralMaxEnv) {
        spectralMaximum = static_cast<uint32_t>(std::clamp(std::strtol(spectralMaxEnv, nullptr, 10), 1L, 64L));
    }

    std::cout << "Spectral sampling: ";

    if (spectralMode == 0u) std::cout << "Fixed\n";
    else if (spectralMode == 1u) std::cout << "Adaptive specialised | Maximum: " << spectralMaximum << '\n';
    else std::cout << "Adaptive dynamic | Per-material maximum\n";
    
    uint32_t glassSamples = 0u;
    const char* spectralSpecEnv = std::getenv("UNIFY_SPECTRAL_SPECIALIZE");
    bool specializeSpectral = spectralSpecEnv && std::strcmp(spectralSpecEnv, "1") == 0;
    if (specializeSpectral && spectralMode == 0u) {
        for (const auto& material : materials) {
            if (material.type != MaterialType::Glass) continue;
            uint32_t count = static_cast<uint32_t>(std::max(material.glass.spectralSamples, 2));
            if (glassSamples == 0u) {
                glassSamples = count;
            }
            else if (glassSamples != count) {
                glassSamples = 0u;
                break;
            }
        }
    }
    std::cout << "Glass spectral specialisation: ";
    if (glassSamples > 0u) std::cout << glassSamples << " samples\n";
    else std::cout << "Dynamic\n";

    // MatMap preview controls
    const char* anchorEnv = std::getenv("UNIFY_MATMAP_ANCHOR");
    const char* freezeEnv = std::getenv("UNIFY_MATMAP_FREEZE");
    anchorMatMaps = anchorEnv && std::strcmp(anchorEnv, "1") == 0;
    freezeMatMaps = freezeEnv && std::strcmp(freezeEnv, "1") == 0;

    // Cache Enable Checks
    const char* rippleCacheEnv = std::getenv("UNIFY_RIPPLE_CACHE");
    uint32_t rippleCacheMode = rippleCacheEnv ? static_cast<uint32_t>(std::clamp(std::atoi(rippleCacheEnv), 0, 3)) : 3u;
    rippleCacheEnabled = rippleCacheMode != 0u;
    const char* rippleModes[] = {"OFF", "Bicubic", "Bilinear", "Biquadratic"};
    std::cout << "Ripple cache: " << rippleModes[rippleCacheMode] << '\n';
    const char* thinFilmCacheEnv = std::getenv("UNIFY_THIN_FILM_CACHE");
    bool thinFilmCacheEnabled = !thinFilmCacheEnv || std::strcmp(thinFilmCacheEnv, "0") != 0;
    std::cout << "Thin-film Fresnel cache: " << (thinFilmCacheEnabled ? "ON" : "OFF") << '\n';
    const char* metalCacheEnv = std::getenv("UNIFY_METAL_CACHE");
    bool metalCacheEnabled = !metalCacheEnv || std::strcmp(metalCacheEnv, "0") != 0;
    std::cout << "Metallic Fresnel cache: " << (metalCacheEnabled ? "ON" : "OFF") << '\n';
    const char* refractionCacheEnv = std::getenv("UNIFY_REFRACTION_CACHE");
    bool refractionCacheEnabled = refractionCacheEnv && std::strcmp(refractionCacheEnv, "1") == 0;
    std::cout << "Refraction cache: " << (refractionCacheEnabled ? "ON" : "OFF") << '\n';
    const char* opticalEnv = std::getenv("UNIFY_OPTICAL_CACHE");
    opticalCacheEnabled = opticalEnv && std::strcmp(opticalEnv, "1") == 0;
    if (opticalCacheEnabled && refractionCacheEnabled) throw std::runtime_error("Choose only one refraction cache");
    if (opticalCacheEnabled && spectralMode == 0u) throw std::runtime_error("Optical cache requires adaptive spectral sampling");
    std::cout << "Optical cache: " << (opticalCacheEnabled ? "ON" : "OFF") << '\n';
    const char* shapeCacheEnv = std::getenv("UNIFY_SHAPE_CACHE");
    bool shapeCacheEnabled = shapeCacheEnv && std::strcmp(shapeCacheEnv, "1") == 0;
    std::cout << "Shape cache: " << (shapeCacheEnabled ? "ON" : "OFF") << '\n';
    const char* spatialShapeCacheEnv = std::getenv("UNIFY_SPATIAL_SHAPE_CACHE");
    bool spatialShapeCacheEnabled = spatialShapeCacheEnv && std::strcmp(spatialShapeCacheEnv, "1") == 0;
    std::cout << "Spatial shape cache: " << (spatialShapeCacheEnabled ? "ON" : "OFF") << '\n';
    const char* filmThicknessCacheEnv = std::getenv("UNIFY_FILM_THICKNESS_CACHE");
    filmThicknessCacheEnabled = !filmThicknessCacheEnv || std::strcmp(filmThicknessCacheEnv, "0") != 0;
    std::cout << "Film thickness cache: " << (filmThicknessCacheEnabled ? "ON" : "OFF") << '\n';
    const char* animationEnv = std::getenv("UNIFY_ANIMATION_CACHE");
    bool animationCache = animationEnv && std::strcmp(animationEnv, "1") == 0;
    if (filmThicknessCacheEnabled && animationCache) {
        filmAnimationPlanes = 8u;
        if (const char* planes = std::getenv("UNIFY_ANIMATION_PLANES")) {
            unsigned long value = std::strtoul(planes, nullptr, 10);
            filmAnimationPlanes = static_cast<uint32_t>(std::clamp(value, 2ul, 32ul));
        }
    }
    std::cout << "Film animation planes: " << filmAnimationPlanes << '\n';
    const char* elementDisturbanceCacheEnv = std::getenv("UNIFY_ELEMENT_DISTURBANCE_CACHE");
    elementDisturbanceCacheEnabled = !elementDisturbanceCacheEnv || std::strcmp(elementDisturbanceCacheEnv, "0") != 0;
    std::cout << "Element disturbance cache: " << (elementDisturbanceCacheEnabled ? "ON" : "OFF") << '\n';
    const char* materialDisturbanceCacheEnv = std::getenv("UNIFY_MATERIAL_DISTURBANCE_CACHE");
    materialDisturbanceCacheEnabled = !materialDisturbanceCacheEnv || std::strcmp(materialDisturbanceCacheEnv, "0") != 0;
    std::cout << "Material disturbance cache: " << (materialDisturbanceCacheEnabled ? "ON" : "OFF") << '\n';
    const char* blendedDisturbanceCacheEnv = std::getenv("UNIFY_BLENDED_DISTURBANCE_CACHE");
    blendedDisturbanceCacheEnabled = materialDisturbanceCacheEnabled && (!blendedDisturbanceCacheEnv || std::strcmp(blendedDisturbanceCacheEnv, "0") != 0);
    bool adaptiveBlendedDisturbance = blendedDisturbanceCacheEnabled && blendedDisturbanceCacheEnv && std::strcmp(blendedDisturbanceCacheEnv, "2") == 0;
    std::cout << "Adaptive blended disturbance: " << (adaptiveBlendedDisturbance ? "ON" : "OFF") << '\n';
    std::cout << "Blended disturbance cache: " << (blendedDisturbanceCacheEnabled ? "ON" : "OFF") << '\n';
    const char* embossCacheEnv = std::getenv("UNIFY_EMBOSS_CACHE");
    bool embossCacheEnabled = embossCacheEnv && std::strcmp(embossCacheEnv, "1") == 0;
    const char* spatialEmbossCacheEnv = std::getenv("UNIFY_SPATIAL_EMBOSS_CACHE");
    spatialEmbossCacheEnabled = spatialEmbossCacheEnv && std::strcmp(spatialEmbossCacheEnv, "1") == 0;
    uint32_t embossMode = spatialEmbossCacheEnabled ? 2u : (embossCacheEnabled ? 1u : 0u);
    const char* heatmapEnv = std::getenv("UNIFY_SPECTRAL_HEATMAP_PX");
    uint32_t spectralHeatmap = heatmapEnv ? static_cast<uint32_t>(std::clamp(std::strtol(heatmapEnv, nullptr, 10), 0L, 65535L)) : 0u;
    if (spectralHeatmap > 0u) std::cout << "Spectral heatmap: 0 - " << spectralHeatmap << " px\n";
    const char* budgetEnv = std::getenv("UNIFY_SPECTRAL_BUDGET");
    spectralBudget = budgetEnv && std::strcmp(budgetEnv, "1") == 0;
    if (spectralBudget) std::cout << "Spectral sample budget: ON\n";
    const char* spectralBlurEnv = std::getenv("UNIFY_SPECTRAL_BLUR");
    bool spectralBlur = spectralBlurEnv && std::strcmp(spectralBlurEnv, "1") == 0;
    std::cout << "Blur-aware spectral sampling: " << (spectralBlur ? "ON" : "OFF") << '\n';
    const char* surfaceEnv = std::getenv("UNIFY_SURFACE_CACHE");
    surfaceCacheEnabled = surfaceEnv && std::strcmp(surfaceEnv, "1") == 0;
    const char* coordinateEnv = std::getenv("UNIFY_SURFACE_COORDINATE_CACHE");
    surfaceCoordinateCacheEnabled = !coordinateEnv || std::strcmp(coordinateEnv, "0") != 0;
    surfaceCoordinateCompare = coordinateEnv && std::strcmp(coordinateEnv, "2") == 0;
    bool projected = coordinateEnv && std::strcmp(coordinateEnv, "3") == 0;
    bool splitCoordinates = coordinateEnv && std::strcmp(coordinateEnv, "5") == 0;
    bool dynamic = splitCoordinates || (coordinateEnv && std::strcmp(coordinateEnv, "4") == 0);
    surfaceCoordinateBanks = projected || dynamic ? 2u : 1u;
    if (surfaceCoordinateCacheEnabled) createSurfaceCoordinateCache();
    dynamicSurfaceCoordinates = dynamic && surfaceCoordinateCacheEnabled && rippleCacheEnabled;
    specializeCoordinates = splitCoordinates && dynamicSurfaceCoordinates;
    std::cout << "Coordinate specialisation: " << (specializeCoordinates ? "ON" : "OFF") << '\n';
    std::cout << "Dynamic surface coordinates: " << (dynamicSurfaceCoordinates ? "ON" : "OFF") << '\n';
    if (surfaceCacheEnabled) {
        const char* test = std::getenv("UNIFY_FEATURE_TEST");
        bool hardDisturbance = test && (std::strtoul(test, nullptr, 10) & 128ul);
        if (!rippleCacheEnabled || !elementDisturbanceCacheEnabled || !blendedDisturbanceCacheEnabled || hardDisturbance || shapeCacheEnabled || spatialShapeCacheEnabled || embossMode != 0u) {
            throw std::runtime_error("Surface test requires cached ripples and disturbances, standard blending, and analytic shape and emboss.");
        }
        if (const char* res = std::getenv("UNIFY_SURFACE_RESOLUTION")) {
            char* end = nullptr;
            unsigned long value = std::strtoul(res, &end, 10);
            if (*end || (value != 128 && value != 256 && value != 512 && value != 1024)) throw std::runtime_error("Choose surface resolution 128, 256, 512 or 1024.");
            surfaceResolution = static_cast<uint32_t>(value);
        }
    }
    std::cout << "Cumulative surface cache: " << (surfaceCacheEnabled ? "ON" : "OFF") << '\n';
    std::cout << "Emboss cache: " << (embossMode == 2u ? "Spatial" : embossMode == 1u ? "Functional" : "OFF") << '\n';
    uint32_t coordinateMode = 0u;
    if (surfaceCoordinateCacheEnabled) {
        if (dynamicSurfaceCoordinates) coordinateMode = 4u;
        else if (surfaceCoordinateBanks == 2u) coordinateMode = 3u;
        else if (surfaceCoordinateCompare) coordinateMode = 2u;
        else coordinateMode = 1u;
    }
    std::array<uint32_t, 23> capacities = {
        materialPoolCapacity, 
        matMapPoolCapacity, 
        elementPoolCapacity, 
        glassSamples, 
        rippleCacheMode, 
        static_cast<uint32_t>(thinFilmCacheEnabled), 
        static_cast<uint32_t>(metalCacheEnabled), 
        opticalCacheEnabled ? 2u : static_cast<uint32_t>(refractionCacheEnabled), 
        static_cast<uint32_t>(shapeCacheEnabled), 
        static_cast<uint32_t>(spatialShapeCacheEnabled),
        filmThicknessCacheEnabled ? filmAnimationPlanes : 0u,
        static_cast<uint32_t>(elementDisturbanceCacheEnabled),
        static_cast<uint32_t>(materialDisturbanceCacheEnabled),
        adaptiveBlendedDisturbance ? 2u : static_cast<uint32_t>(blendedDisturbanceCacheEnabled),
        static_cast<uint32_t>(embossMode),
        spectralHeatmap,
        static_cast<uint32_t>(spectralBudget),
        spectralMode,
        spectralMaximum,
        static_cast<uint32_t>(spectralBlur),
        static_cast<uint32_t>(surfaceCacheEnabled),
        0xffffffffu,
        coordinateMode
    };
    std::array<VkSpecializationMapEntry, 23> capacityEntries = {{
        {  0,  0, sizeof(uint32_t)},
        {  1,  sizeof(uint32_t), sizeof(uint32_t)},
        {  2,  2 * sizeof(uint32_t), sizeof(uint32_t)},
        {  3,  3 * sizeof(uint32_t), sizeof(uint32_t)},
        {  4,  4 * sizeof(uint32_t), sizeof(uint32_t)},
        {  5,  5 * sizeof(uint32_t), sizeof(uint32_t)},
        {  6,  6 * sizeof(uint32_t), sizeof(uint32_t)},
        {  7,  7 * sizeof(uint32_t), sizeof(uint32_t)},
        {  8,  8 * sizeof(uint32_t), sizeof(uint32_t)},
        {  9,  9 * sizeof(uint32_t), sizeof(uint32_t)},
        {10, 10 * sizeof(uint32_t), sizeof(uint32_t)},
        {11, 11 * sizeof(uint32_t), sizeof(uint32_t)},
        {12, 12 * sizeof(uint32_t), sizeof(uint32_t)},
        {13, 13 * sizeof(uint32_t), sizeof(uint32_t)},
        {14, 14 * sizeof(uint32_t), sizeof(uint32_t)},
        {15, 15 * sizeof(uint32_t), sizeof(uint32_t)},
        {16, 16 * sizeof(uint32_t), sizeof(uint32_t)},
        {17, 17 * sizeof(uint32_t), sizeof(uint32_t)},
        {18, 18 * sizeof(uint32_t), sizeof(uint32_t)},
        {19, 19 * sizeof(uint32_t), sizeof(uint32_t)},
        {20, 20 * sizeof(uint32_t), sizeof(uint32_t)},
        {21, 21 * sizeof(uint32_t), sizeof(uint32_t)},
        {22, 22 * sizeof(uint32_t), sizeof(uint32_t)}
    }};

    VkSpecializationInfo poolSpecialization{};
    poolSpecialization.mapEntryCount = static_cast<uint32_t>(capacityEntries.size());
    poolSpecialization.pMapEntries = capacityEntries.data();
    poolSpecialization.dataSize = capacities.size() * sizeof(uint32_t);
    poolSpecialization.pData = capacities.data();

    // Pipeline Initialisation
    auto enabled = [](const char* name, bool defaultValue = false) {
        const char* value = std::getenv(name);
        return value ? std::strcmp(value, "1") == 0 : defaultValue;
    };
    auto createVariant = [&](uint32_t mask) {
        capacities[21] = mask;
        return new GraphicsPipeline(device, sceneRenderPass, descriptorSetLayout, UNIFY_SHADER_DIR "/vert.spv", UNIFY_SHADER_DIR "/frag.spv", true, &poolSpecialization);
    };
    bool specializeMaterials = enabled("UNIFY_MATERIAL_SPECIALIZE", true);
bool specializeTexture = enabled("UNIFY_TEXTURE_SPECIALIZE", true);
    const char* velvetEnv = std::getenv("UNIFY_VELVET_SPECIALIZE");
    specializeVelvet = !velvetEnv || std::strcmp(velvetEnv, "0") != 0;
    
    // Universal pipeline
    pipeline = createVariant(0xffffffffu);

    // Material-specific pipelines
    bool specializeCombinations = enabled("UNIFY_MATERIAL_COMBINATIONS");
    if (specializeMaterials) {
        for (size_t i = 0; i < EM.count(); ++i) {
            uint32_t key = getMaterialPipelineKey(EM.gpuData(i));
            uint32_t mask = key & (materialMaskCount - 1u);
            uint32_t coating = (key >> materialTypeCount) & (coatingMaskCount - 1u);
            bool velvet = (key & velvetBit) != 0u;
            bool combination = (mask & (mask - 1u)) != 0u;
            if (combination && !specializeCombinations) continue;
            if (materialVariants[key]) continue;
            bool paper = (mask & (1u << static_cast<uint32_t>(MaterialType::Paper))) != 0u;
            if (specializeCoordinates && paper) {
                capacities[22] = 5u;
                std::cout << "Creating material pipeline: " << mask << " | Coating: " << coating << " | Velvet: " << velvet << " | Static coordinates\n";
                materialVariants[key] = createVariant(key);
                capacities[22] = 6u;
                std::cout << "Creating material pipeline: " << mask << " | Coating: " << coating << " | Velvet: " << velvet << " | Dynamic coordinates\n";
                deformedMaterialVariants[key] = createVariant(key);
                capacities[22] = coordinateMode;
            }
            else {
                std::cout << "Creating material pipeline: " << mask << " | Coating: " << coating << " | Velvet: " << velvet << '\n';
                materialVariants[key] = createVariant(key);
            }
        }
    }

    // Texture pipeline
    if (specializeTexture) {
        std::cout << "Creating texture pipeline\n";
        textureVariant = createVariant(0u);
    }

    // Restore default specialization
    capacities[21] = 0xffffffffu;

    // Presentation pipeline
    presentationPipeline = new GraphicsPipeline(device, swapChain->getRenderPass(), descriptorSetLayout, UNIFY_SHADER_DIR "/present_vert.spv", UNIFY_SHADER_DIR "/present_frag.spv", false);
    std::cout << "Material specialisation: " << (specializeMaterials ? "ON" : "OFF") << '\n';
    std::cout << "Texture specialisation: " << (specializeTexture ? "ON" : "OFF") << '\n';
    
    createCommandPool();
    createElementBuffers();
    createMaterialBuffer();

    // Thin-Film Fresnel Cache
    createThinFilmCache();
    createThinFilmPipeline();
    generateThinFilmCache();

    // Metal Fresnel Cache
    createMetalCache();
    createMetalPipeline();
    generateMetalCache();

    // Refraction Cache
    if (refractionCacheEnabled || opticalCacheEnabled) {
        createRefractionCache();
        createRefractionPipeline();
        generateRefractionCache();
    }

    // Universal Emboss Cache
    if (embossMode == 1u) {
        createEmbossCache();
        createEmbossPipeline();
        generateEmbossCache();
    }

    // Separable Shape Cache
    if (shapeCacheEnabled) {
        createShapeCache();
        createShapePipeline();
        generateShapeCache();
    }

    // Spatial Shape Cache
    if (spatialShapeCacheEnabled) {
        createSpatialShapeCache();
        createSpatialShapePipeline();
        generateSpatialShapeCache();
    }

    // Surface Coordinate Cache
    if (surfaceCoordinateCacheEnabled) {
        createSurfaceCoordinatePipeline();
        createSurfaceCoordinateDescriptors();
    }

    createMatMapBuffer();
    createUniformBuffers();
    createShaderProfileBuffers();
    createNoiseCache();
    backgroundTexture = loadTexture("Assets/test.jpg");
    environmentTexture = loadTexture("Assets/back.jpg", true);
    createBlurPipeline();
    createBlurTargets();

    // Ripple Field Cache
    createRippleCache();
    createRipplePipeline();
    createRippleDescriptors();

    // MatMap Field Cache
    createMatMapLattice();
    createFieldCache();
    createFieldPipeline();
    createFieldDescriptors();

    // Film Thickness Cache
    createFilmThicknessCache();
    createFilmThicknessPipeline();
    createFilmThicknessDescriptors();

    // Element Disturbance Cache
    createElementDisturbanceCache();
    createElementDisturbancePipeline();
    createElementDisturbanceDescriptors();

    // Material Disturbance Cache
    createMaterialDisturbanceCache();
    createMaterialDisturbancePipeline();
    createMaterialDisturbanceDescriptors();

    // Blended Material Disturbance Cache
    createBlendedDisturbanceCache();
    createBlendedDisturbancePipeline();
    createBlendedDisturbanceDescriptors();

    // Cumulative Surface Cache
    if (surfaceCacheEnabled) createSurfaceCache(poolSpecialization);

    createBlurDescriptors();
    createDescriptorPool();
    createDescriptorSets();
    updateSceneDescriptors();
    createCommandBuffers();
    createSyncObjects();
    createTimestampQueryPool();
}

void Application::createSurface() {
#ifdef UNIFY_IOS
    VkMetalSurfaceCreateInfoEXT createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_METAL_SURFACE_CREATE_INFO_EXT;
    createInfo.pLayer = window->layer;
    auto createMetalSurface = reinterpret_cast<PFN_vkCreateMetalSurfaceEXT>(vkGetInstanceProcAddr(instance->getInstance(), "vkCreateMetalSurfaceEXT"));

    if (!createMetalSurface) {
        throw std::runtime_error("VK_EXT_metal_surface unavailable!");
    }

    if (createMetalSurface(instance->getInstance(), &createInfo, nullptr, &surface) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create Metal surface!");
    }
#else
    if (glfwCreateWindowSurface(instance->getInstance(), window->getWindow(), nullptr, &surface) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create window surface!");
    }
#endif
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

// ================================================
// BUFFERS
// ================================================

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

// ================================================
// ELEMENT BUFFERS
// ================================================

void Application::createElementBuffers() {
    elementRenderCount = EM.count();
    if (elementRenderCount == 0) throw std::runtime_error("No element data!");
    if (elementRenderCount > (std::numeric_limits<uint32_t>::max() - MAX_ACTIVE_RIPPLES) / 10u) throw std::runtime_error("Too many element ripple records!");

    size_t poolCount = std::min<size_t>(elementRenderCount, elementPoolCapacity);
    size_t overflowCount = elementRenderCount - poolCount;

    elementBufferSize = std::max<size_t>(overflowCount, 1) * sizeof(ElementRenderGPU);

    size_t maximumRippleCount = elementRenderCount * 10;
    size_t maximumOverflowCount = maximumRippleCount > ripplePoolCapacity ? maximumRippleCount : 0;

    rippleOverflowBufferSize = std::max<size_t>(maximumOverflowCount, 1) * sizeof(PreparedRippleEvent);

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(device->getPhysicalDevice(), &properties);

    if (elementBufferSize > properties.limits.maxStorageBufferRange || rippleOverflowBufferSize > properties.limits.maxStorageBufferRange) throw std::runtime_error("Element storage buffer range exceeded!");

    elementBuffers.resize(MAX_FRAMES_IN_FLIGHT);
    elementBuffersMemory.resize(MAX_FRAMES_IN_FLIGHT);
    elementBuffersMapped.resize(MAX_FRAMES_IN_FLIGHT);

    auto createMappedBuffer = [&](VkDeviceSize size, VkBufferUsageFlags usage, VkBuffer& buffer, VkDeviceMemory& memory, void*& mapped) {
        createBuffer(size, usage, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, buffer, memory);
        if (vkMapMemory(device->getDevice(), memory, 0, size, 0, &mapped) != VK_SUCCESS) throw std::runtime_error("Failed to map element resource!");
        memset(mapped, 0, size);
    };

    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        createMappedBuffer(ELEMENT_POOL_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, elementPoolBuffers[i], elementPoolMemory[i], elementPoolMapped[i]);
        createMappedBuffer(elementBufferSize, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, elementBuffers[i], elementBuffersMemory[i], elementBuffersMapped[i]);
        createMappedBuffer(rippleOverflowBufferSize, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, rippleOverflowBuffers[i], rippleOverflowMemory[i], rippleOverflowMapped[i]);
    }

    std::cout << "Element UBO: " << poolCount << " / " << elementPoolCapacity << " elements | " << ELEMENT_POOL_SIZE << " bytes/frame\n";
    std::cout << "Element SSBO: " << overflowCount << " overflow elements | " << elementBufferSize << " bytes/frame\n";
    std::cout << "Ripple overflow SSBO: " << rippleOverflowBufferSize << " bytes/frame\n";
}

void Application::prepareRipples(ElementGPU& E) const {
    E.preparedRippleInfo = glm::vec4(0.0f);
    E.preparedRipples.fill(glm::vec4(0.0f));
    E.preparedRippleFactors.fill(glm::vec2(0.0f));

    if (E.rippleTiming.w <= 0.0f) return;

    glm::vec2 resolution(frameUniforms.width, frameUniforms.height);
    glm::vec2 size = E.opened != 0u ? E.size * E.scale : E.size;
    glm::vec2 panelSize = size * 0.5f * resolution;

    float lensScale = std::sqrt(panelSize.x * panelSize.y / 150000.0f);

    float amplitude = E.rippleStrength.x;
    float amp_w = E.rippleStrength.y;
    float amp_d = E.rippleStrength.z;
    float n_r = E.rippleStrength.w;

    float v_wave = E.rippleSpatial.x * lensScale;
    float rate_exp = E.rippleSpatial.y;

    float d_w = E.rippleDamping.x;
    float d_d = E.rippleDamping.y;

    float timeScale = E.rippleTiming.x;
    float t_m = E.rippleTiming.y;
    float t_e = E.rippleTiming.z;

    float onsetRate = E.rippleEnvelope.x;
    float chargeRate = E.rippleEnvelope.y;

    uint32_t count = 0;
    float rippleBound = 0.0f;

    for (const auto& event : E.ripples) {
        if (event.z < 0.0f) continue;

        float age = std::max(frameUniforms.time - event.z, 0.0f);
        float td = std::clamp(age * timeScale, 0.0f, t_m);
        float peakAt = event.z + t_m / timeScale;
        float waveStart = std::max(peakAt, event.w);
        float tw = event.w >= 0.0f ? std::max((frameUniforms.time - waveStart) * timeScale, 0.0f) : 0.0f;

        if (tw >= t_e) continue;

        glm::vec2 origin = (glm::vec2(event) - 0.5f) * size * resolution * 0.5f;

        float radius = tw > 0.0f ? v_wave * std::pow(tw, rate_exp) : 0.0f;
        // JELLY
        // float dropFactor = amp_d * std::sin(6.0f * tw * tw) * std::exp(-0.1f * d_d * tw * tw);
        float dropFactor = amp_d * std::exp(-d_d * tw * tw);
        float waveFactor = tw > 0.0f ? amp_w * (1.0f - std::exp(-onsetRate * tw)) * std::exp(-d_w * tw) : 0.0f;
        float chargeFactor = amplitude * (1.0f - std::exp(-chargeRate * td));

        E.preparedRipples[count] = glm::vec4(origin, radius, chargeFactor);
        E.preparedRippleFactors[count] = glm::vec2(dropFactor, waveFactor);

        rippleBound += chargeFactor * std::pow(dropFactor + waveFactor, n_r);

        count++;
    }

    E.preparedRippleInfo = glm::vec4(float(count), rippleBound, 0.0f, 0.0f);
}

void Application::updateElementBuffer() {
    if (EM.count() != elementRenderCount) throw std::runtime_error("Element count has changed!");

    auto* elementDst = static_cast<char*>(elementBuffersMapped[currentFrame]);
    auto* elementPoolDst = static_cast<char*>(elementPoolMapped[currentFrame]);

    auto* rippleDst = static_cast<char*>(ripplePoolMapped[currentFrame]);
    auto* rippleOverflowDst = static_cast<char*>(rippleOverflowMapped[currentFrame]);

    uint32_t ripplePoolOffset = 0;
    uint32_t rippleOverflowOffset = 0;

    static bool reportedOverflow = false;

    fieldParameters.clear();
    rippleParameters.clear();
    filmThicknessParameters.clear();
    elementDisturbanceParameters.clear();
    materialDisturbanceParameters.clear();
    blendedDisturbanceParameters.clear();

    drawPipelines.resize(EM.count());
    filmPlayback.assign(EM.count() + 1u, glm::vec4(0.0f));
    fieldExtents.assign(EM.count() + 1u, glm::uvec2(fieldResolution));

    for (size_t i = 0; i < EM.count(); i++) {
        ElementGPU data = EM.gpuData(i);

        if (data.surfaceType == static_cast<uint32_t>(SurfaceType::Material)) {
            if (data.surfaceID >= materials.size()) throw std::runtime_error("Element references an invalid material!");
        }
        else if (data.surfaceType == static_cast<uint32_t>(SurfaceType::MatMap)) {
            if (data.surfaceID >= matMaps.size()) throw std::runtime_error("Element references an invalid MatMap!");
        }
        else {
            throw std::runtime_error("Invalid element surface type!");
        }

        // Resolve material pipeline
        uint32_t key = getMaterialPipelineKey(data);
        GraphicsPipeline* variant = materialVariants[key];
        drawPipelines[i] = variant ? variant : pipeline;

        prepareRipples(data);

        uint32_t count = static_cast<uint32_t>(data.preparedRippleInfo.x);
        bool useRipplePool = ripplePoolOffset + count <= ripplePoolCapacity;

        uint32_t& cursor = useRipplePool ? ripplePoolOffset : rippleOverflowOffset;
        char* eventDst = useRipplePool ? rippleDst : rippleOverflowDst;

        uint32_t offset = count == 0 ? 0u : (useRipplePool ? cursor : MAX_ACTIVE_RIPPLES + cursor);

        for (uint32_t j = 0; j < count; j++) {
            PreparedRippleEvent event{};
            event.parameters = data.preparedRipples[j];
            event.factors = glm::vec4(data.preparedRippleFactors[j], 0.0f, 0.0f);
            memcpy(eventDst + cursor * sizeof(PreparedRippleEvent), &event, sizeof(PreparedRippleEvent));
            cursor++;
        }

        if (!useRipplePool && !reportedOverflow) {
            std::cout << "Ripple pool overflow | Element: " << i << " | Active: " << count << '\n';
            reportedOverflow = true;
        }

        const glm::vec2 resolution(frameUniforms.width, frameUniforms.height);
        const PreparedGeometry G = prepareGeometry(data, resolution);
        glm::vec2 axes = G.halfExtent / glm::pow(glm::vec2(GEOMETRY_F), glm::vec2(1.0f) / G.exponents);
        float drawPadding = getDrawPadding(data, G, data.preparedRippleInfo.y, count > 0);
        glm::vec2 padding = glm::vec2(drawPadding) * 2.0f / resolution;
        float lensScale2 = G.lensScale * G.lensScale;
        float c_w = data.rippleSpatial.z / lensScale2;
        float c_d = data.rippleSpatial.w / lensScale2;
        float n_r = data.rippleStrength.w;
        float c_o = G.thickness * data.rippleDamping.z;
        float c_f = data.geometryLens.y * data.rippleDamping.w;
        float invA = 1.0f / axes.x;
        float invG = 1.0f / axes.y;
        float invNz = 1.0f / data.geometryLens.y;
        float invAbsorptionLength = 1.0f / (1.3f * G.thickness);
        float invBlurLength = 1.0f / std::max(2.0f * G.thickness, 0.001f);
        float invPanelLength = 1.0f / std::sqrt(G.panelSize.x * G.panelSize.y);

        // ElementRenderGPU Assignment
        ElementRenderGPU render{};
        render.rect = glm::vec4(data.position, G.size);
        render.drawRect = glm::vec4(data.position - padding, G.size + 2.0f * padding);
        float coordinateMode = surfaceCoordinateCacheEnabled ? (surfaceCoordinateCompare ? 2.0f : 1.0f) : 0.0f;
        render.geometryLens = glm::vec4(data.geometryProfile.w, coordinateMode, G.thickness, invBlurLength);
        render.geometryProfile = glm::vec4(G.exponents - glm::vec2(1.0f), data.geometryLens.w, invPanelLength);
        render.surface = glm::uvec2(data.surfaceID, data.surfaceType);
        render.rippleRange = glm::uvec2(offset, count);
        render.rippleSpatial = glm::vec4(c_w, c_d, -2.0f * c_w, -2.0f * c_d);
        render.rippleDerived = glm::vec4(n_r, n_r - 1.0f, c_o, c_f);
        render.geometryInverse = glm::vec4(invA, invG, invNz, invAbsorptionLength);
        if (surfaceCoordinateCacheEnabled) {
            SurfaceCoordinateParameters& params = surfaceCoordinateParameters[i];
            params.halfExtent = G.halfExtent;
            params.layer = static_cast<uint32_t>(i);
            params.elementID = static_cast<uint32_t>(i);
            params.profile = glm::vec4(G.exponents - glm::vec2(1.0f), render.geometryLens.x, G.thickness);
            params.inverseGeometry = glm::vec4(invA, invG, invNz, 0.0f);
        }
        render.spatialShape = glm::vec4(0.0f, 0.0f, -1.0f, 0.0f);
        for (const auto& params : spatialShapeParameters) {
            if (float(params.info.y) != G.exponents.x || float(params.info.z) != G.exponents.y) continue;
            render.spatialShape = glm::vec4(1.0f / params.domain.x, 1.0f / params.domain.y, float(params.info.x), 1.0f / float(spatialShapeResolution));
            break;
        }
        render.disturbance = data.disturbance;
        if (data.surfaceType == static_cast<uint32_t>(SurfaceType::MatMap)) {
            glm::vec2 drawSize = G.panelSize + glm::vec2(2.0f * drawPadding);
            fieldExtents[i + 1u] = getFieldExtent(drawSize);
        }
        const DisturbanceGPU& D = data.disturbance;
        if (elementDisturbanceCacheEnabled && (frameUniforms.testFlags & 4u) == 0u && D.type != static_cast<uint32_t>(DisturbanceType::None) && (D.params.x != 0.0f || D.params.y != 0.0f)) {
            glm::vec2 origin = (glm::vec2(render.drawRect) - glm::vec2(render.rect)) / G.size;
            glm::vec2 span = glm::vec2(render.drawRect.z, render.drawRect.w) / G.size;

            bool animated = D.speed != 0.0f;
            if (D.type == static_cast<uint32_t>(DisturbanceType::Marble) && D.params.w == 0.0f) animated = false;

            DisturbanceParameters params{};
            params.domain = glm::vec4(origin, span);
            params.geometry = glm::vec4(G.panelSize, invPanelLength, 0.0f);
            params.pattern = glm::vec4(D.params.z, D.params.w, D.speed, animated ? frameUniforms.time * D.speed : 0.0f);
            params.target = glm::uvec4(static_cast<uint32_t>(i), D.type, D.seed, 0u);

            elementDisturbanceParameters.push_back(params);
        }
        if (materialDisturbanceCacheEnabled && (frameUniforms.testFlags & 2u) == 0u) {
            glm::vec2 origin = (glm::vec2(render.drawRect) - glm::vec2(render.rect)) / G.size;
            glm::vec2 span = glm::vec2(render.drawRect.z, render.drawRect.w) / G.size;
            auto prepareMaterialDisturbance = [&](uint32_t materialID, uint32_t slot) {
                const DisturbanceProperties& properties = materials.at(materialID).disturbance;
                DisturbanceGPU D = packDisturbance(properties);
                if (D.type == static_cast<uint32_t>(DisturbanceType::None)) return;
                if (D.params.x == 0.0f && D.params.y == 0.0f) return;
                bool animated = D.speed != 0.0f;
                if (D.type == static_cast<uint32_t>(DisturbanceType::Marble) && D.params.w <= 0.0f) animated = false;
                DisturbanceParameters params{};
                params.domain = glm::vec4(origin, span);
                params.geometry = glm::vec4(G.panelSize, invPanelLength, 0.0f);
                params.pattern = glm::vec4(D.params.z, D.params.w, D.speed, animated ? frameUniforms.time * D.speed : 0.0f);
                params.target = glm::uvec4(static_cast<uint32_t>(i) * 2u + slot, D.type, D.seed, 0u);
                materialDisturbanceParameters.push_back(params);
            };
            if (data.surfaceType == static_cast<uint32_t>(SurfaceType::MatMap)) {
                const MatMapGPU& map = gpuMatMaps[data.surfaceID];
                prepareMaterialDisturbance(map.info.y, 0u);
                if (map.info.y != map.info.z) prepareMaterialDisturbance(map.info.z, 1u);
            }
            else {
                prepareMaterialDisturbance(data.surfaceID, 0u);
            }
        }
        if (blendedDisturbanceCacheEnabled && materialDisturbanceCacheEnabled && (frameUniforms.testFlags & (2u | 128u)) == 0u) {
            uint32_t baseMaterial = data.surfaceID;
            uint32_t patchMaterial = data.surfaceID;
            glm::vec4 emboss(0.0f);
            float blendWidth = 0.0f;
            if (data.surfaceType == static_cast<uint32_t>(SurfaceType::MatMap)) {
                const MatMapGPU& map = gpuMatMaps[data.surfaceID];
                baseMaterial = map.info.y;
                patchMaterial = map.info.z;
                emboss = map.emboss;
                blendWidth = map.boundary.y;
            }
            DisturbanceGPU A = packDisturbance(materials.at(baseMaterial).disturbance);
            DisturbanceGPU B = packDisturbance(materials.at(patchMaterial).disturbance);
            bool mixedMaterials = baseMaterial != patchMaterial;
            bool activeA = A.type != static_cast<uint32_t>(DisturbanceType::None) && (A.params.x != 0.0f || A.params.y != 0.0f);
            bool activeB = mixedMaterials && B.type != static_cast<uint32_t>(DisturbanceType::None) && (B.params.x != 0.0f || B.params.y != 0.0f);
            if (activeA || activeB) {
                uint32_t activeMask = (activeA ? 1u : 0u) | (activeB ? 2u : 0u);
                BlendedDisturbanceParameters params{};
                params.target = glm::uvec4(static_cast<uint32_t>(i), mixedMaterials ? 1u : 0u, activeMask, (frameUniforms.testFlags & 128u) != 0u ? 1u : 0u);
                params.coefficients = glm::vec4(glm::vec2(A.params), glm::vec2(B.params));
                params.emboss = emboss;
                params.boundary = glm::vec4(blendWidth, glm::vec2(fieldExtents[i + 1u]), 0.0f);
                blendedDisturbanceParameters.push_back(params);
            }
        }
        if (rippleCacheEnabled && count > 0u) {
            glm::vec2 origin = (glm::vec2(render.drawRect) - glm::vec2(render.rect)) / G.size;
            glm::vec2 span = glm::vec2(render.drawRect.z, render.drawRect.w) / G.size;
            bool paper = (key & (1u << static_cast<uint32_t>(MaterialType::Paper))) != 0u;
            bool compose = dynamicSurfaceCoordinates && paper && c_f != 0.0f && render.geometryLens.x > 0.0f;
            if (compose && deformedMaterialVariants[key]) {
                drawPipelines[i] = deformedMaterialVariants[key];
            }
            RippleParameters params{};
            params.domain = glm::vec4(origin, span);
            params.geometry = glm::vec4(G.panelSize, G.halfExtent);
            params.spatial = render.rippleSpatial;
            params.derived = render.rippleDerived;
            params.target = glm::uvec4(static_cast<uint32_t>(i), offset, count, compose ? 1u : 0u);
            params.profile = glm::vec4(G.exponents - glm::vec2(1.0f), render.geometryLens.x, G.thickness);
            params.inverseGeometry = render.geometryInverse;
            rippleParameters.push_back(params);
        }
        if (data.surfaceType == static_cast<uint32_t>(SurfaceType::MatMap)) {
            const MatMapGPU& map = gpuMatMaps[data.surfaceID];

            glm::vec2 origin = (glm::vec2(render.drawRect) - glm::vec2(render.rect)) / G.size;
            glm::vec2 span = glm::vec2(render.drawRect.z, render.drawRect.w) / G.size;

            FieldParameters params{};
            params.info = map.info;
            params.pattern = map.pattern;

            if (freezeMatMaps) params.pattern.w = 0.0f;

            params.domain = glm::vec4(origin, span);
            bool embossActive = map.emboss.x > 0.0f && (map.emboss.y != 0.0f || map.emboss.z != 0.0f);
            float embossWidth = spatialEmbossCacheEnabled && embossActive ? map.emboss.w : 0.0f;
            params.geometry = glm::vec4(G.panelSize, invPanelLength, embossWidth);
            params.target = glm::uvec4(static_cast<uint32_t>(i), 0u, 0u, 0u);
            bool mapped = anchorMatMaps && surfaceCoordinateCacheEnabled;
            params.ripple = glm::vec4(c_w, c_d, n_r, c_f);
            params.profile = glm::vec4(render.geometryProfile.x, render.geometryProfile.y, render.geometryLens.x, mapped ? 1.0f : 0.0f);
            params.bounds = glm::vec4(G.halfExtent, invA, invG);
            if (anchorMatMaps && count > 0u && c_f != 0.0f && render.geometryLens.x > 0.0f) {
                params.target = glm::uvec4(static_cast<uint32_t>(i), offset, count, rippleCacheEnabled ? 1u : 0u);
            }
            fieldParameters.push_back(params);
        }
        if (filmThicknessCacheEnabled && (frameUniforms.testFlags & 32u) == 0u) {
            glm::vec2 origin = (glm::vec2(render.drawRect) - glm::vec2(render.rect)) / G.size;
            glm::vec2 span = glm::vec2(render.drawRect.z, render.drawRect.w) / G.size;
            auto prepareFilm = [&](uint32_t materialID, uint32_t slot) {
                const MaterialProperties& material = materials.at(materialID);
                bool legacy = material.type == MaterialType::Iridescent;
                bool coated = material.coating.type == CoatingType::ThinFilm && material.coating.coverage > 0.0f;
                if (!legacy && !coated) return;
                const FilmThicknessProperties& film = legacy ? material.iridescent.film : material.coating.film;
                if (film.amplitude == 0.0f) return;
                FilmThicknessParameters params{};
                params.domain = glm::vec4(origin, span);
                bool animated = filmAnimationPlanes > 1u && film.speed != 0.0f;
                float phase = animated ? std::floor(film.phase) : film.phase + frameUniforms.time * film.speed;
                uint32_t field = static_cast<uint32_t>(i) * 2u + slot;
                uint32_t planes = animated ? filmAnimationPlanes : 1u;
                params.geometry = glm::vec4(G.panelSize, film.frequency * invPanelLength, phase);
                params.target = glm::uvec4(field, film.seed, planes, field * filmAnimationPlanes);
                if (animated) {
                    float position = (film.phase - std::floor(film.phase)) + frameUniforms.time * film.speed;
                    float period = static_cast<float>(filmAnimationPlanes);
                    float t = position - period * std::floor(position / period);
                    float plane = std::floor(t);
                    float u = t - plane;
                    float weight = u * u * (3.0f - 2.0f * u);
                    filmPlayback[i + 1u][slot * 2u] = static_cast<float>(params.target.w) + plane;
                    filmPlayback[i + 1u][slot * 2u + 1u] = weight;
                }
                filmThicknessParameters.push_back(params);
            };

            if (data.surfaceType == static_cast<uint32_t>(SurfaceType::MatMap)) {
                const MatMapGPU& map = gpuMatMaps[data.surfaceID];
                prepareFilm(map.info.y, 0u);
                if (map.info.y != map.info.z) prepareFilm(map.info.z, 1u);
            }
            else {
                prepareFilm(data.surfaceID, 0u);
            }
        }
        if (i < elementPoolCapacity) {
            memcpy(elementPoolDst + i * sizeof(ElementRenderGPU), &render, sizeof(ElementRenderGPU));
        }
        else {
            memcpy(elementDst + (i - elementPoolCapacity) * sizeof(ElementRenderGPU), &render, sizeof(ElementRenderGPU));
        }
    }

    // Field Extent Debugging
    static bool printedFieldExtents = false;
    if (!printedFieldExtents) {
        for (size_t i = 0; i < EM.count(); ++i) {
            if (EM.gpuData(i).surfaceType != static_cast<uint32_t>(SurfaceType::MatMap)) continue;
            const auto extent = fieldExtents[i + 1u];
            std::cout << "MatMap field " << i << ": " << extent.x << " x " << extent.y << '\n';
        }
        printedFieldExtents = true;
    }

    if (stressBenchmark) {
        uint32_t activeRipples = ripplePoolOffset + rippleOverflowOffset;
        if (activeRipples != EM.count() * 10u) {
            throw std::runtime_error("Stress benchmark failed to maintain maximum ripples!");
        }
        static bool reported = false;
        if (!reported) {
            std::cout << "\n========== STRESS WORKLOAD ==========\n";
            std::cout << "Active ripples: " << activeRipples << '\n';
            std::cout << "Ripple fields: " << rippleParameters.size() << '\n';
            std::cout << "MatMap fields: " << fieldParameters.size() << '\n';
            std::cout << "Element disturbances: " << elementDisturbanceParameters.size() << '\n';
            std::cout << "Material disturbances: " << materialDisturbanceParameters.size() << '\n';
            std::cout << "Blended disturbances: " << blendedDisturbanceParameters.size() << '\n';
            std::cout << "Film thickness fields: " << filmThicknessParameters.size() << '\n';
            std::cout << "=====================================\n";
            reported = true;
        }
    }
}

void Application::destroyElementBuffers() {
    auto destroyMappedBuffer = [&](VkBuffer& buffer, VkDeviceMemory& memory, void*& mapped) {
        if (mapped) vkUnmapMemory(device->getDevice(), memory);
        vkDestroyBuffer(device->getDevice(), buffer, nullptr);
        vkFreeMemory(device->getDevice(), memory, nullptr);
        buffer = VK_NULL_HANDLE;
        memory = VK_NULL_HANDLE;
        mapped = nullptr;
    };

    for (size_t i = 0; i < elementBuffers.size(); i++) {
        destroyMappedBuffer(elementBuffers[i],        elementBuffersMemory[i], elementBuffersMapped[i]);
        destroyMappedBuffer(elementPoolBuffers[i],    elementPoolMemory[i],    elementPoolMapped[i]);
        destroyMappedBuffer(rippleOverflowBuffers[i], rippleOverflowMemory[i], rippleOverflowMapped[i]);
    }

    elementBuffers.clear();
    elementBuffersMemory.clear();
    elementBuffersMapped.clear();

    elementBufferSize = 0;
    rippleOverflowBufferSize = 0;
    elementRenderCount = 0;
}

void Application::createCommandBuffers() {
    commandBuffers.resize(MAX_FRAMES_IN_FLIGHT * (splitSubmit ? 2 : 1));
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

// ================================================
// SEMAPHORES
// ================================================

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
    destroyBlurDescriptors();
    destroyBlurTargets();
    destroySceneTargets();
    createSceneTargets();
    createBlurTargets();
    createBlurDescriptors();
    updateSceneDescriptors();
    destroyRenderFinishedSemaphores();
    createRenderFinishedSemaphores();
}

void Application::recordScene(VkCommandBuffer commandBuffer, const std::function<VkCommandBuffer()>& splitHere) {
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = 0; // Optional
    beginInfo.pInheritanceInfo = nullptr; // Optional

    if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
        throw std::runtime_error("failed to begin recording command buffer!");
    }

    uint32_t queryIndex = currentFrame * timestampStride;
    if (timestampQueryPool != VK_NULL_HANDLE) {
        gpuStageLabels[currentFrame].clear();
        if (detailedGPUProfile) frameWorkloads[currentFrame] = {};
        vkCmdResetQueryPool(commandBuffer, timestampQueryPool, queryIndex, timestampStride);
        vkCmdWriteTimestamp(commandBuffer, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, timestampQueryPool, queryIndex);
    }

    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = sceneRenderPass;
    renderPassInfo.framebuffer = sceneFramebuffers[currentFrame];
    renderPassInfo.renderArea.offset = { 0, 0 };
    renderPassInfo.renderArea.extent = swapChain->getExtent();

    VkClearValue clearColor = { {{0.0f, 0.0f, 0.0f, 1.0f}} };
    renderPassInfo.clearValueCount = 1;
    renderPassInfo.pClearValues = &clearColor;

    VkViewport viewport{};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = static_cast<float>(swapChain->getExtent().width);
    viewport.height = static_cast<float>(swapChain->getExtent().height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;

    VkRect2D scissor{};
    scissor.offset = {0, 0};
    scissor.extent = swapChain->getExtent();

    activeBackdropSlot = currentFrame * backdropSlotsPerFrame;
    auto bindMaterialPipeline = [&](GraphicsPipeline* selected) {
        vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, selected->getGraphicsPipeline());
        vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
        vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
        vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, selected->getPipelineLayout(), 0, 1, &descriptorSets[activeBackdropSlot], 0, nullptr);
    };

    // AUTOMATIC LAYER COMPOSITION
    static const char* mode = std::getenv("UNIFY_SEQUENTIAL");
    static const bool sequential = mode && std::strcmp(mode, "1") == 0;
    std::vector<RenderLayer> layers;
    if (sequential) {
        for (uint32_t i : EM.getDrawOrder()) {
            layers.push_back({{i}, true});
        }
    }
    else {
        layers = buildRenderLayers();
    }

    if (visLayer >= 0 && visHeat.empty()) visLayers = layers;

    // DEBUG INFORMATION
    static bool printed = false;
    if (!printed) {
        uint32_t captures = 0;
        for (const auto& layer : layers) {
            if (layer.needsBackdrop) captures++;
        }
        std::cout << "\nComposition mode: " << (sequential ? "Sequential" : "Automatic") << '\n';
        std::cout << "Composition layers: " << layers.size() << '\n';
        std::cout << "Backdrop captures: " << captures << '\n';
        for (uint32_t i = 0; i < layers.size(); i++) {
            std::cout << "Layer " << i << " | Backdrop: " << layers[i].needsBackdrop << " | Elements: ";
            for (uint32_t index : layers[i].elements) std::cout << index << ' ';
            std::cout << '\n';
        }
        printed = true;
    }

    // TEMPORAL BACKDROP INVALIDATION
    constexpr bool regionalTemporal = true;
    auto& previous = backdropHistory[currentFrame];
    BackdropFrameHistory nextHistory{};
    std::vector<uint8_t> elementChanged(EM.count(), 1u);
    bool sourceChanged = true;
    if (temporalBackdropCache) {
        nextHistory.valid = true;
        nextHistory.time = frameUniforms.time;
        nextHistory.testFlags = frameUniforms.testFlags;
        nextHistory.layers = layers;
        nextHistory.elementData.resize(EM.count() * sizeof(ElementGPU));
        nextHistory.animatedElements.resize(EM.count());
        nextHistory.drawBounds.resize(EM.count());
        bool sameLayout = previous.valid && previous.layers.size() == layers.size() && previous.testFlags == frameUniforms.testFlags;
        if (sameLayout) {
            for (uint32_t i = 0; i < layers.size(); i++) {
                if (previous.layers[i].elements != layers[i].elements || previous.layers[i].needsBackdrop != layers[i].needsBackdrop) {
                    sameLayout = false;
                    break;
                }
            }
        }

        sourceChanged = !sameLayout;
        bool comparable = previous.valid && previous.elementData.size() == nextHistory.elementData.size() && previous.animatedElements.size() == EM.count();
        for (uint32_t i = 0; i < EM.count(); i++) {
            ElementGPU E = EM.gpuData(i);
            nextHistory.animatedElements[i] = isBackdropContributorAnimated(E);
            nextHistory.drawBounds[i] = getDrawBounds(E);

            size_t offset = i * sizeof(ElementGPU);
            constexpr size_t headSize = offsetof(ElementGPU, surfaceType) + sizeof(uint32_t);
            constexpr size_t tailOffset = offsetof(ElementGPU, rippleStrength);
            constexpr size_t tailEnd = offsetof(ElementGPU, disturbance) + offsetof(DisturbanceGPU, seed) + sizeof(uint32_t);
            const auto* source = reinterpret_cast<const uint8_t*>(&E);
            auto* data = nextHistory.elementData.data() + offset;
            memcpy(data, source, headSize);
            memcpy(data + tailOffset, source + tailOffset, tailEnd - tailOffset);

            if (!comparable) continue;
            bool dataChanged = std::memcmp(previous.elementData.data() + offset, data, headSize) != 0 ||
                            std::memcmp(previous.elementData.data() + offset + tailOffset, data + tailOffset, tailEnd - tailOffset) != 0;
            bool timeChanged = previous.time != frameUniforms.time;
            bool animated = previous.animatedElements[i] || nextHistory.animatedElements[i];
            elementChanged[i] = dataChanged || (timeChanged && animated);
        }
    }

    // RETAINED SCENE
    if (retainedScene && temporalBackdropCache && !sourceChanged && shaderProfileBytes == 0 && visLayer < 0) {
        bool unchanged = std::none_of(elementChanged.begin(), elementChanged.end(), [](uint8_t changed) {
            return changed != 0u;
        });
        if (unchanged) {
            scenesReused++;
            markGPUStage(commandBuffer, "Scene reuse");
            return;
        }
    }
    scenesRendered++;

    recordSurfaceCoordinateGeneration(commandBuffer);
    markGPUStage(commandBuffer, "Surface coordinate generation");
    recordRippleGeneration(commandBuffer);
    markGPUStage(commandBuffer, "Ripple field generation");
    recordFieldGeneration(commandBuffer);
    markGPUStage(commandBuffer, "MatMap field generation");
    recordFilmThicknessGeneration(commandBuffer);
    markGPUStage(commandBuffer, "Film thickness generation");
    recordElementDisturbanceGeneration(commandBuffer);
    markGPUStage(commandBuffer, "Element disturbance generation");
    prepareBackdropForFrame(commandBuffer);
    markGPUStage(commandBuffer, "Backdrop preparation");
    recordMaterialDisturbanceGeneration(commandBuffer);
    markGPUStage(commandBuffer, "Material disturbance generation");
    recordBlendedDisturbanceGeneration(commandBuffer);
    markGPUStage(commandBuffer, "Blended disturbance generation");
    if (surfaceCacheEnabled) {
        recordSurfaceGeneration(commandBuffer);
        markGPUStage(commandBuffer, "Surface generation");
    }

    // Temporal Damage
    bool layoutChanged = sourceChanged;
    VkRect2D temporalDamage{};
    std::vector<glm::vec4> sceneDamage;
    bool collectDamage = regionalScene && temporalBackdropCache && !layoutChanged && shaderProfileBytes == 0 && visLayer < 0;
    if (collectDamage) sceneDamage.reserve(EM.count() * 2);
    auto addTemporalDamage = [&](const glm::vec4& bounds) {
        if (bounds.z <= bounds.x || bounds.w <= bounds.y) return;
        if (collectDamage) sceneDamage.push_back(bounds);
        int32_t x0 = static_cast<int32_t>(bounds.x);
        int32_t y0 = static_cast<int32_t>(bounds.y);
        int32_t x1 = static_cast<int32_t>(bounds.z);
        int32_t y1 = static_cast<int32_t>(bounds.w);

        if (temporalDamage.extent.width > 0 && temporalDamage.extent.height > 0) {
            x0 = std::min(x0, temporalDamage.offset.x);
            y0 = std::min(y0, temporalDamage.offset.y);
            x1 = std::max(x1, temporalDamage.offset.x + static_cast<int32_t>(temporalDamage.extent.width));
            y1 = std::max(y1, temporalDamage.offset.y + static_cast<int32_t>(temporalDamage.extent.height));
        }

        temporalDamage = {{x0, y0}, {static_cast<uint32_t>(x1 - x0), static_cast<uint32_t>(y1 - y0)}};
    };

    // PLAN BACKDROPS AND SCENE DAMAGE
    std::vector<BackdropPlan> plans(layers.size());
    for (uint32_t i = 0; i < layers.size(); i++) {
        const auto& layer = layers[i];
        bool backdropUpdated = false;

        if (layer.needsBackdrop) {
            uint32_t slot = currentFrame * backdropSlotsPerFrame + i;
            uint32_t mask = getRequiredBlurMask(layer);
            VkRect2D output = getBlurOutputRegion(layer);

            VkRect2D valid{};
            VkRect2D dirty{};

            if (temporalBackdropCache && !layoutChanged && regionalTemporal) {
                valid = backdropCacheStates[slot].validRegion;
                dirty = temporalDamage;
            }

            plans[i] = planBackdropBlur(slot, mask, output, valid, dirty);

            const auto& copy = plans[i].copyRegion;
            backdropUpdated = copy.extent.width > 0 && copy.extent.height > 0;

            if (collectDamage && backdropUpdated) {
                float x = static_cast<float>(copy.offset.x);
                float y = static_cast<float>(copy.offset.y);

                sceneDamage.emplace_back(x, y, x + copy.extent.width, y + copy.extent.height);
            }
        }

        if (temporalBackdropCache) {
            for (uint32_t index : layer.elements) {
                bool changed = elementChanged[index] != 0u;
                bool affected = backdropUpdated && requiresBackdrop(EM.gpuData(index));

                if (!changed && !affected) continue;

                addTemporalDamage(nextHistory.drawBounds[index]);

                if (previous.drawBounds.size() == EM.count()) {
                    addTemporalDamage(previous.drawBounds[index]);
                }
            }
        }
    }

    // BUILD REGIONAL SCISSORS
    std::vector<VkRect2D> regions;
    bool partial = false;

    if (collectDamage) {
        regions = buildDamageRegions(sceneDamage);

        uint64_t pixels = 0;

        for (const auto& region : regions) {
            pixels += uint64_t(region.extent.width) * region.extent.height;
        }

        uint64_t screenPixels = uint64_t(scissor.extent.width) * scissor.extent.height;

        partial = !regions.empty() && pixels < screenPixels;

        damageFrames++;
        damagePixels += pixels;
        damageRectangles += regions.size();
    }

    if (!partial) {
        regions.clear();
        regions.push_back(scissor);
    }

    // REGIONAL DRAW
    auto drawRegional = [&](uint32_t instance) {
        std::array<glm::vec4, 3> playback{};
        playback[0] = filmPlayback[instance];
        playback[1] = glm::vec4(glm::vec2(fieldExtents[instance]), 0.0f, 0.0f);
        if (specializeCoordinates && instance > 0u) {
            const auto& params = surfaceCoordinateParameters[instance - 1u];
            constexpr float projectionPadding = 50.0f;
            glm::vec2 extent = params.halfExtent + glm::vec2(projectionPadding);
            float invResolution = 1.0f / float(surfaceCoordinateResolution);
            float bias = 0.5f * invResolution;
            glm::vec2 scale = glm::vec2(1.0f - invResolution) / extent;
            uint32_t layer = params.layer + surfaceCoordinateLayerCount / 2u;
            playback[1].z = extent.x;
            playback[1].w = extent.y;
            playback[2] = glm::vec4(scale, bias, float(layer));
        }
        vkCmdPushConstants(commandBuffer, pipeline->getPipelineLayout(), VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(playback), playback.data());
        if (!partial) {
            vkCmdDraw(commandBuffer, 4, 1, 0, instance);
            return;
        }

        for (const auto& region : regions) {
            if (instance > 0u) {
                const auto& B = nextHistory.drawBounds[instance - 1u];

                float x0 = static_cast<float>(region.offset.x);
                float y0 = static_cast<float>(region.offset.y);
                float x1 = x0 + region.extent.width;
                float y1 = y0 + region.extent.height;

                if (B.z <= x0 || B.w <= y0 || B.x >= x1 || B.y >= y1) continue;
            }

            vkCmdSetScissor(commandBuffer, 0, 1, &region);
            vkCmdDraw(commandBuffer, 4, 1, 0, instance);
        }
    };

    // RENDER BACKGROUND
    if (partial) {
        prepareSceneForRegionalRendering(commandBuffer);

        renderPassInfo.renderPass = sceneLoadRenderPass;
        renderPassInfo.clearValueCount = 0;
        renderPassInfo.pClearValues = nullptr;
    }

    vkCmdBeginRenderPass(commandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);

    if (partial) {
        VkClearAttachment attachment{};
        attachment.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        attachment.colorAttachment = 0;
        attachment.clearValue = clearColor;

        for (const auto& region : regions) {
            VkClearRect rect{};
            rect.rect = region;
            rect.baseArrayLayer = 0;
            rect.layerCount = 1;

            vkCmdClearAttachments(commandBuffer, 1, &attachment, 1, &rect);
        }
    }

    bindMaterialPipeline(textureVariant ? textureVariant : pipeline);
    drawRegional(0);

    vkCmdEndRenderPass(commandBuffer);
    markGPUStage(commandBuffer, "Background rendering");

    // RENDER LAYERS
    renderPassInfo.renderPass = sceneLoadRenderPass;
    renderPassInfo.clearValueCount = 0;
    renderPassInfo.pClearValues = nullptr;

    for (uint32_t i = 0; i < layers.size(); i++) {
        if (splitHere && static_cast<int>(i) == splitAfter) {
            commandBuffer = splitHere();
        }

        const auto& layer = layers[i];

        activeBackdropSlot = currentFrame * backdropSlotsPerFrame + i;

        validBackdropRegion = {};
        dirtyBackdropRegion = {};
        validBlurRegions = {};

        if (layer.needsBackdrop) {
            auto& cache = backdropCacheStates[activeBackdropSlot];

            if (temporalBackdropCache && !layoutChanged && regionalTemporal) {
                validBackdropRegion = cache.validRegion;
                validBlurRegions = cache.validBlurRegions;
            }

            recordBackdropBlur(commandBuffer, plans[i]);

            if (temporalBackdropCache) {
                cache.validRegion = validBackdropRegion;
                cache.validBlurRegions = validBlurRegions;
            }
        }

        vkCmdBeginRenderPass(commandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);

        GraphicsPipeline* boundPipeline = nullptr;

        for (uint32_t index : layer.elements) {
            GraphicsPipeline* selected = drawPipelines[index];

            if (selected != boundPipeline) {
                bindMaterialPipeline(selected);
                boundPipeline = selected;
            }

            drawRegional(index + 1);
        }

        vkCmdEndRenderPass(commandBuffer);

        if (detailedGPUProfile) {
            markGPUStage(commandBuffer, "Layer " + std::to_string(i) + " rendering");
        }
    }

    if (temporalBackdropCache) previous = std::move(nextHistory);

    prepareSceneForPresentation(commandBuffer);
}

void Application::recordPresentation(VkCommandBuffer commandBuffer, uint32_t imageIndex) {
    uint32_t queryIndex = currentFrame * timestampStride;

    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderArea.offset = {0, 0};
    renderPassInfo.renderArea.extent = swapChain->getExtent();

    VkClearValue clearColor = {{{0.0f, 0.0f, 0.0f, 1.0f}}};

    VkViewport viewport{};
    viewport.width = static_cast<float>(swapChain->getExtent().width);
    viewport.height = static_cast<float>(swapChain->getExtent().height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;

    VkRect2D scissor{};
    scissor.extent = swapChain->getExtent();    
    renderPassInfo.renderPass = swapChain->getRenderPass();
    renderPassInfo.framebuffer = swapChain->getSwapChainFrameBuffers()[imageIndex];
    renderPassInfo.clearValueCount = 1;
    renderPassInfo.pClearValues = &clearColor;
    vkCmdBeginRenderPass(commandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, presentationPipeline->getGraphicsPipeline());
    vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
    vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, presentationPipeline->getPipelineLayout(), 0, 1, &descriptorSets[currentFrame * backdropSlotsPerFrame], 0, nullptr);
    vkCmdDraw(commandBuffer, 4, 1, 0, 0);
    vkCmdEndRenderPass(commandBuffer);
    if (timestampQueryPool != VK_NULL_HANDLE) {
        if (detailedGPUProfile) {
            markGPUStage(commandBuffer, "Presentation rendering");
        }
        else {
            vkCmdWriteTimestamp(commandBuffer, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, timestampQueryPool, queryIndex + 1);
        }
    }

    if (shaderProfileBytes != 0) {
        VkMemoryBarrier barrier{};
        barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
        vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &barrier, 0, nullptr, 0, nullptr);
    }

    if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS) {
        throw std::runtime_error("failed to record command buffer!");
    }
}

// ================================================
// DRAW COMMANDS
// ================================================

void Application::drawOffscreenFrame() {
    VkDevice logicalDevice = device->getDevice();
    VkQueue queue = device->getGraphicsQueue();

    auto t = ProfileClock::now();
    vkWaitForFences(logicalDevice, 1, &inFlightFences[currentFrame], VK_TRUE, UINT64_MAX);
    fenceTime += elapsedMs(t);

    readGPUTimestamps();
    readShaderProfile(currentFrame);

    updateUniformBuffer();
    updateElementBuffer();

    VkCommandBuffer sceneCommand = commandBuffers[currentFrame];
    VkCommandBuffer finalCommand = sceneCommand;

    if (vkResetCommandBuffer(sceneCommand, 0) != VK_SUCCESS) {
        throw std::runtime_error("Failed to reset offscreen scene command buffer!");
    }

    recordScene(sceneCommand);

    VkSubmitInfo sceneSubmit{};

    if (splitSubmit) {
        if (vkEndCommandBuffer(sceneCommand) != VK_SUCCESS) {
            throw std::runtime_error("Failed to end offscreen scene command buffer!");
        }

        sceneSubmit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        sceneSubmit.commandBufferCount = 1;
        sceneSubmit.pCommandBuffers = &sceneCommand;

        if (!batchSubmit) {
            if (vkQueueSubmit(queue, 1, &sceneSubmit, VK_NULL_HANDLE) != VK_SUCCESS) {
                throw std::runtime_error("Failed to submit offscreen scene!");
            }
            commitSurfaceCoordinateGeneration();
        }

        finalCommand = commandBuffers[MAX_FRAMES_IN_FLIGHT + currentFrame];

        if (vkResetCommandBuffer(finalCommand, 0) != VK_SUCCESS) {
            throw std::runtime_error("Failed to reset offscreen presentation command buffer!");
        }

        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

        if (vkBeginCommandBuffer(finalCommand, &beginInfo) != VK_SUCCESS) {
            throw std::runtime_error("Failed to begin offscreen presentation command buffer!");
        }
    }

    recordPresentation(finalCommand, currentFrame);

    vkResetFences(logicalDevice, 1, &inFlightFences[currentFrame]);

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &finalCommand;

    VkResult result;

    if (batchSubmit) {
        VkSubmitInfo batches[] = { sceneSubmit, submitInfo };
        result = vkQueueSubmit(queue, 2, batches, inFlightFences[currentFrame]);
    }
    else {
        result = vkQueueSubmit(queue, 1, &submitInfo, inFlightFences[currentFrame]);
    }

    if (result != VK_SUCCESS) {
        throw std::runtime_error("Failed to submit offscreen frame!");
    }
    commitSurfaceCoordinateGeneration();

    if (timestampQueryPool != VK_NULL_HANDLE) timestampPending[currentFrame] = true;

    currentFrame = (currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
}

void Application::drawFrame() {
    if (headless) {
        drawOffscreenFrame();
        return;
    }
    auto t = ProfileClock::now();
    vkWaitForFences(device->getDevice(), 1, &inFlightFences[currentFrame], VK_TRUE, UINT64_MAX);
    fenceTime += elapsedMs(t);
    readGPUTimestamps();
    readShaderProfile(currentFrame);
    VkDevice logicalDevice = device->getDevice();
    VkCommandBuffer sceneCommand = commandBuffers[currentFrame];
    VkCommandBuffer finalCommand = sceneCommand;

    auto beginScene = [&]() {
        updateUniformBuffer();
        updateElementBuffer();
        if (vkResetCommandBuffer(sceneCommand, 0) != VK_SUCCESS) {
            throw std::runtime_error("Failed to reset scene command buffer!");
        }
    };

    VkSemaphore waitSemaphores[] = { imageAvailableSemaphores[currentFrame] };
    VkPipelineStageFlags waitStages[] = { VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };

    VkSubmitInfo sceneSubmit{};

    auto submitScene = [&]() {
        if (vkEndCommandBuffer(sceneCommand) != VK_SUCCESS) {
            throw std::runtime_error("Failed to end scene command buffer!");
        }

        sceneSubmit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        if (earlyWait) {
            sceneSubmit.waitSemaphoreCount = 1;
            sceneSubmit.pWaitSemaphores = waitSemaphores;
            sceneSubmit.pWaitDstStageMask = waitStages;
        }
        sceneSubmit.commandBufferCount = 1;
        sceneSubmit.pCommandBuffers = &sceneCommand;

        if (batchSubmit) return;

        if (vkQueueSubmit(device->getGraphicsQueue(), 1, &sceneSubmit, VK_NULL_HANDLE) != VK_SUCCESS) {
            throw std::runtime_error("Failed to submit scene rendering!");
        }
        commitSurfaceCoordinateGeneration();
    };

    auto splitHere = [&]() -> VkCommandBuffer {
        submitScene();

        finalCommand = commandBuffers[MAX_FRAMES_IN_FLIGHT + currentFrame];

        if (vkResetCommandBuffer(finalCommand, 0) != VK_SUCCESS) {
            throw std::runtime_error("Failed to reset presentation command buffer!");
        }

        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

        if (vkBeginCommandBuffer(finalCommand, &beginInfo) != VK_SUCCESS) {
            throw std::runtime_error("Failed to begin presentation command buffer!");
        }

        return finalCommand;
    };

    auto recordWindowScene = [&]() {
        beginScene();

        if (splitAfter >= 0) {
            recordScene(sceneCommand, splitHere);
        }
        else {
            recordScene(sceneCommand);
        }

        if (splitSubmit && finalCommand == sceneCommand) {
            splitHere();
        }
    };

    if (deferredAcquire) recordWindowScene();

    uint32_t imageIndex;

    t = ProfileClock::now();
    VkResult result = vkAcquireNextImageKHR(logicalDevice, swapChain->getSwapchain(), UINT64_MAX, imageAvailableSemaphores[currentFrame], VK_NULL_HANDLE, &imageIndex);
    acquireTime += elapsedMs(t);

    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        framebufferResized = false;
        recreateSwapChain();
        return;
    }
    else if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
        throw std::runtime_error("Failed to acquire swapchain image!");
    }

    if (!deferredAcquire) recordWindowScene();

    recordPresentation(finalCommand, imageIndex);

    vkResetFences(logicalDevice, 1, &inFlightFences[currentFrame]);

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

    if (!earlyWait) {
        submitInfo.waitSemaphoreCount = 1;
        submitInfo.pWaitSemaphores = waitSemaphores;
        submitInfo.pWaitDstStageMask = waitStages;
    }
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &finalCommand;

    VkSemaphore signalSemaphores[] = { renderFinishedSemaphores[imageIndex] };
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = signalSemaphores;

    if (batchSubmit) {
        VkSubmitInfo batches[] = { sceneSubmit, submitInfo };

        result = vkQueueSubmit(device->getGraphicsQueue(), 2, batches, inFlightFences[currentFrame]);
    }
    else {
        result = vkQueueSubmit(device->getGraphicsQueue(), 1, &submitInfo, inFlightFences[currentFrame]);
    }

    if (result != VK_SUCCESS) {
        throw std::runtime_error("Failed to submit draw command buffers!");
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

    t = ProfileClock::now();
    result = vkQueuePresentKHR(device->getPresentQueue(), &presentInfo);
    presentTime += elapsedMs(t);

    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || framebufferResized) {
        framebufferResized = false;
        recreateSwapChain();
    }
    else if (result != VK_SUCCESS) {
        throw std::runtime_error("failed to present swap chain image!");
    }
    commitSurfaceCoordinateGeneration();
    currentFrame = (currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
}

#ifdef UNIFY_IOS

void configureScene(Application& app);

void Application::startIOS(const void* layer, VkExtent2D extent) {
    headless = false;
    configureScene(*this);
    window = new Window{layer, extent};
    initVulkan();
}

void Application::frameIOS(VkExtent2D extent) {
    if (extent.width == 0 || extent.height == 0) return;

    if (extent.width != window->extent.width || extent.height != window->extent.height) {
        window->extent = extent;
        recreateSwapChain();
    }

    drawFrame();
}

#else

void Application::mainLoop() {
    using Clock = std::chrono::steady_clock;
    uint64_t frames = 0;
    uint64_t totalFrames = 0;
    auto start = Clock::now();
    auto lastReport = start;
    const char* rippleIntervalEnv = std::getenv("UNIFY_RIPPLE_INTERVAL");
    float rippleInterval = rippleIntervalEnv ? std::strtof(rippleIntervalEnv, nullptr) : 0.35f;
    if (!std::isfinite(rippleInterval) || rippleInterval <= 0.0f) rippleInterval = 0.35f;
    const char* rippleBenchEnv = std::getenv("UNIFY_RIPPLE_BENCHMARK");
    bool rippleBenchmark = headless && rippleBenchEnv && std::strcmp(rippleBenchEnv, "1") == 0;
    uint32_t rippleTarget = 3u;
    if (rippleBenchmark) {
        if (const char* target = std::getenv("UNIFY_RIPPLE_TARGET")) {
            char* end = nullptr;
            unsigned long value = std::strtoul(target, &end, 10);
            if (end == target || *end != '\0' || value >= EM.count()) throw std::runtime_error("Invalid ripple target");
            rippleTarget = static_cast<uint32_t>(value);
        }
    }

    const char* raiseEnv = std::getenv("UNIFY_RAISE_TARGET");
    bool raiseTarget = raiseEnv && std::strcmp(raiseEnv, "1") == 0;
    if (rippleBenchmark && raiseTarget) {
        EM.bringToFront(rippleTarget);
    }

    float nextRippleAt = animationTime();
    uint32_t rippleSequence = 0;
    while (headless || !glfwWindowShouldClose(window->getWindow())) {
        if (headless) {
            double duration = std::chrono::duration<double>(Clock::now() - start).count();
            if (duration >= benchmarkDuration) break;
        }
        else {
            glfwPollEvents();
        }
        if (rippleBenchmark) {
            float now = animationTime();
            while (now >= nextRippleAt) {
                float x = 0.2f + 0.6f * float(rippleSequence % 7) / 6.0f;
                float y = 0.2f + 0.6f * float((rippleSequence * 3) % 7) / 6.0f;
                EM.benchmarkRipple(rippleTarget, glm::vec2(x, y), nextRippleAt);
                nextRippleAt += rippleInterval;
                rippleSequence++;
            }
        }

        uint32_t slot = currentFrame;
        drawFrame();

        if (visLayer >= 0 && !visLayers.empty()) {
            if (vkDeviceWaitIdle(device->getDevice()) != VK_SUCCESS) {
                throw std::runtime_error("Visibility capture failed");
            }

            VkExtent2D extent = swapChain->getExtent();

            if (extent.width == visSize.width && extent.height == visSize.height) {
                analyseVisibility(static_cast<const uint32_t*>(shaderProfileMapped[slot]));
                if (headless && std::getenv("UNIFY_VIS_REPLAY")) {
                    if (!stressBenchmark || EM.count() != 9 || visLayers.empty() || visLayers.back().elements.empty() || visLayers.back().elements.back() != 8u) {
                        throw std::runtime_error("Visibility comparison expects metallic element 8 as the final draw");
                    }

                    replayVisibility(8, true, true);
                    replayVisibility(8, true, false);
                    replayVisibility(8, false, true);
                    replayVisibility(8, false, false);
                }
            }

            visLayers.clear();

            if (headless && !visHeat.empty()) {
                totalFrames++;
                break;
            }
        }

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
            std::cout << " | Fence: " << fenceTime / frames << " ms";
            std::cout << " | Acquire: " << acquireTime / frames << " ms";
            std::cout << " | Present: " << presentTime / frames << " ms";

            fenceTime = 0.0;
            acquireTime = 0.0;
            presentTime = 0.0;
            std::cout << '\n';
            gpuTimeSum = 0.0;
            gpuTimeSamples = 0;
            frames = 0;
            lastReport = now;
        }
    }
    vkDeviceWaitIdle(device->getDevice());
    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        readShaderProfile(i);
    }
    printShaderProfile();
    double duration = std::chrono::duration<double>(Clock::now() - start).count();
    std::cout << "Average FPS: " << totalFrames / duration << '\n';
    
    std::cout << "\n========== RETAINED SCENE ==========\n";
    std::cout << "Scenes rendered: " << scenesRendered << '\n';
    std::cout << "Scenes reused: " << scenesReused << '\n';
    uint64_t totalScenes = scenesRendered + scenesReused;
    double reuseRate = totalScenes ? 100.0 * scenesReused / totalScenes : 0.0;
    std::cout << "Scene reuse rate: " << reuseRate << "%\n";
    std::cout << "====================================\n";
    
    if (regionalScene && damageFrames > 0) {
        auto extent = swapChain->getExtent();

        double screenPixels = double(extent.width) * extent.height;
        double averagePixels = double(damagePixels) / damageFrames;
        double averageRegions = double(damageRectangles) / damageFrames;
        double coverage = 100.0 * averagePixels / screenPixels;

        std::cout << "\n========== REGIONAL SCENE ==========\n";
        std::cout << "Damage frames: " << damageFrames << '\n';
        std::cout << "Average damage rectangles: " << averageRegions << '\n';
        std::cout << "Average damage pixels: " << averagePixels << '\n';
        std::cout << "Damage coverage: " << coverage << "%\n";
        std::cout << "Preserved coverage: " << 100.0 - coverage << "%\n";
        std::cout << "====================================\n";
    }

    if (detailedGPUProfile) {
        // READ REMAINING COMPLETED FRAMES
        uint32_t savedFrame = currentFrame;
        for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
            currentFrame = i;
            readGPUTimestamps();
        }
        currentFrame = savedFrame;

        // PRINT PROFILE
        if (profileFrameCount > 0) {
            double totalMs = 0.0;
            double blurMs = 0.0;
            std::cout << "\n========== GPU PROFILE ==========\n";
            std::cout << "Profiled frames: " << profileFrameCount << '\n';
            for (const auto& [name, sum] : gpuStageTotals) {
                double average = sum / profileFrameCount;
                std::cout << name << ": " << average << " ms\n";
                totalMs += average;
                if (name.rfind("Blur ", 0) == 0) blurMs += average;
            }
            std::cout << "\nTotal blur: " << blurMs << " ms\n";
            std::cout << "Total GPU: " << totalMs << " ms\n";
            std::cout << "Blur percentage: " << (totalMs > 0.0 ? 100.0 * blurMs / totalMs : 0.0) << "%\n";
            std::cout << "=================================\n";
        }
        printWorkloadProfile();
    }    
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

    const char* stressEnv = std::getenv("UNIFY_STRESS_BENCHMARK");
    stressBenchmark = stressEnv && std::strcmp(stressEnv, "1") == 0;
    if (stressBenchmark) {
        if (matMaps.empty()) {
            throw std::runtime_error("Stress benchmark requires registered MatMaps!");
        }

        if (std::getenv("UNIFY_FEATURE_TEST")) {
            throw std::runtime_error("Disable UNIFY_FEATURE_TEST for stress benchmarking!");
        }

        EM = ElementManager{};

        // Enable animated disturbances on every registered material
        for (uint32_t i = 1; i < materials.size(); i++) {
            auto& D = materials[i].disturbance;

            D.type = DisturbanceType::Marble;
            D.d_f = 0.12f;
            D.d_o = 0.08f;
            D.frequency = 4.0f + float(i % 4);
            D.turbulence = 3.5f;
            D.speed = 0.15f + 0.025f * float(i);
            D.seed = 71u + i * 37u;
        }

        for (uint32_t i = 0; i < matMaps.size(); i++) {
            auto& map = matMaps[i];

            map.emboss.enabled = true;
            map.emboss.e_f = 0.2f;
            map.emboss.e_o = 0.1f;

            map.cow.speed = 0.15f;
            map.marble.speed = 0.15f;
            map.ladybug.speed = 0.15f;

            Element element("Stress " + std::to_string(i), -1.0f, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, {1.0f, 1.0f});

            element.setGeometry({
                .thickness = 60.0f,
                .heightExponent = 2.0f,
                .edgeSharpness = 2
            });

            element.setMatMap(MatMapID{i});

            element.setRipple({
                .amplitude = 0.65f,
                .v_wave = 160.0f,
                .c_o = 0.15f,
                .c_f = 0.9f
            });

            element.setDisturbance({
                .type = DisturbanceType::Marble,
                .d_f = 0.15f,
                .d_o = 0.1f,
                .frequency = 5.0f,
                .turbulence = 3.5f,
                .speed = 0.2f,
                .seed = 121u + i * 31u
            });

            EM.addElement(element);
        }

        std::cout << "\n========== ROUND 2 STRESS BENCHMARK ==========\n";
        std::cout << "Elements: " << EM.count() << '\n';
        std::cout << "MatMaps: " << matMaps.size() << '\n';
        std::cout << "Target active ripples: " << EM.count() * 10 << '\n';
        std::cout << "==============================================\n";
    }

    initVulkan();
    mainLoop();
    cleanup();
}

#endif

// ================================================
// PROFILING QUERIES
// ================================================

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
    const char* env = std::getenv("UNIFY_PROFILE_GPU");
    detailedGPUProfile = env && std::strcmp(env, "1") == 0;
    timestampStride = detailedGPUProfile ? 11 + 16 * static_cast<uint32_t>(EM.count()) : 2;
    if (detailedGPUProfile) {
        for (auto& labels : gpuStageLabels) labels.reserve(timestampStride);
    }
    VkQueryPoolCreateInfo queryInfo{};
    queryInfo.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
    queryInfo.queryType = VK_QUERY_TYPE_TIMESTAMP;
    queryInfo.queryCount = MAX_FRAMES_IN_FLIGHT * timestampStride;
    if (vkCreateQueryPool(device->getDevice(), &queryInfo, nullptr, &timestampQueryPool) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create timestamp query pool!");
    }
    timestampPending.resize(MAX_FRAMES_IN_FLIGHT, false);
    std::cout << "GPU timestamp period: " << timestampPeriod << " ns\n";
    std::cout << "GPU timestamp valid bits: " << timestampValidBits << '\n';
}

void Application::readGPUTimestamps() {
    if (timestampQueryPool == VK_NULL_HANDLE || !timestampPending[currentFrame]) return;
    const auto& labels = gpuStageLabels[currentFrame];
    uint32_t queryCount = detailedGPUProfile ? static_cast<uint32_t>(labels.size()) + 1 : 2;
    uint64_t normalTimestamps[2]{};
    std::vector<uint64_t> detailedTimestamps;
    if (detailedGPUProfile) detailedTimestamps.resize(queryCount);
    uint64_t* timestamps = detailedGPUProfile ? detailedTimestamps.data() : normalTimestamps;
    VkResult result = vkGetQueryPoolResults(device->getDevice(), timestampQueryPool, currentFrame * timestampStride, queryCount, queryCount * sizeof(uint64_t), timestamps, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT);
    timestampPending[currentFrame] = false;
    if (result != VK_SUCCESS) return;
    auto elapsedMs = [&](uint64_t start, uint64_t end) {
        uint64_t ticks = end - start;
        if (timestampValidBits < 64) {
            uint64_t mask = (uint64_t(1) << timestampValidBits) - 1;
            ticks &= mask;
        }
        return static_cast<double>(ticks) * timestampPeriod / 1e6;
    };

    // COMPLETE FRAME TIMING
    gpuTimeSum += elapsedMs(timestamps[0], timestamps[queryCount - 1]);
    gpuTimeSamples++;

    // INDIVIDUAL STAGE TIMINGS
    if (detailedGPUProfile) {
        for (uint32_t i = 0; i < labels.size(); i++) {
            gpuStageTotals[labels[i]] += elapsedMs(timestamps[i], timestamps[i + 1]);
        }
        const auto& workload = frameWorkloads[currentFrame];
        workloadTotals.captureRequests += workload.captureRequests;
        workloadTotals.captures += workload.captures;
        workloadTotals.capturePixels += workload.capturePixels;
        for (uint32_t i = 0; i < 14; i++) {
            workloadTotals.blur[i].dispatches += workload.blur[i].dispatches;
            workloadTotals.blur[i].pixels += workload.blur[i].pixels;
            workloadTotals.blur[i].workgroups += workload.blur[i].workgroups;
            workloadTotals.blur[i].skipped += workload.blur[i].skipped;
        }
        profileFrameCount++;
    }
}

void Application::markGPUStage(VkCommandBuffer commandBuffer, const std::string& label) {
    if (!detailedGPUProfile || timestampQueryPool == VK_NULL_HANDLE) return;
    auto& labels = gpuStageLabels[currentFrame];
    uint32_t offset = static_cast<uint32_t>(labels.size()) + 1;
    if (offset >= timestampStride) throw std::runtime_error("GPU profiling query capacity exceeded!");
    uint32_t queryIndex = currentFrame * timestampStride + offset;
    vkCmdWriteTimestamp(commandBuffer, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, timestampQueryPool, queryIndex);
    labels.push_back(label);
}

void Application::printWorkloadProfile() const {
    if (profileFrameCount == 0) return;

    double frames = double(profileFrameCount);

    uint64_t totalDispatches = 0;
    uint64_t totalPixels = 0;
    uint64_t totalWorkgroups = 0;
    uint64_t totalSkipped = 0;

    std::cout << "\n========== GPU WORKLOAD ==========\n";

    std::cout << "Capture requests/frame: " << workloadTotals.captureRequests / frames << '\n';
    std::cout << "Actual captures/frame: " << workloadTotals.captures / frames << '\n';
    std::cout << "Capture pixels/frame: " << workloadTotals.capturePixels / frames << '\n';

    double reuse = workloadTotals.captureRequests > 0 ? 100.0 * (1.0 - double(workloadTotals.captures) / workloadTotals.captureRequests) : 0.0;

    std::cout << "Capture skip rate: " << reuse << "%\n\n";

    for (uint32_t i = 0; i < 14; i++) {
        const auto& pass = workloadTotals.blur[i];

        totalDispatches += pass.dispatches;
        totalPixels += pass.pixels;
        totalWorkgroups += pass.workgroups;
        totalSkipped += pass.skipped;

        if (pass.dispatches == 0 && pass.skipped == 0) continue;

        std::cout << "Blur " << i + 1
                  << " | Dispatches/frame: " << pass.dispatches / frames
                  << " | Pixels/frame: " << pass.pixels / frames
                  << " | Groups/frame: " << pass.workgroups / frames
                  << " | Skipped/frame: " << pass.skipped / frames
                  << '\n';
    }

    std::cout << "\nTotal dispatches/frame: " << totalDispatches / frames << '\n';
    std::cout << "Total blur pixels/frame: " << totalPixels / frames << '\n';
    std::cout << "Total workgroups/frame: " << totalWorkgroups / frames << '\n';
    std::cout << "Total invocations/frame: " << totalWorkgroups * 64.0 / frames << '\n';
    std::cout << "Skipped blur passes/frame: " << totalSkipped / frames << '\n';

    double efficiency = totalWorkgroups > 0 ? 100.0 * double(totalPixels) / (totalWorkgroups * 64.0) : 0.0;

    std::cout << "Useful invocation ratio: " << efficiency << "%\n";
    std::cout << "==================================\n";
}

// ================================================
// DESCRIPTOR CONFIGURATION
// ================================================

void Application::createDescriptorSetLayout() {
    // Uniform Descriptor Binding
    VkDescriptorSetLayoutBinding uniformBinding{};
    uniformBinding.binding = 0;
    uniformBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    uniformBinding.descriptorCount = 1;
    uniformBinding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    uniformBinding.pImmutableSamplers = nullptr;

    // Element Descriptor Binding
    VkDescriptorSetLayoutBinding elementBinding{};
    elementBinding.binding = 1;
    elementBinding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    elementBinding.descriptorCount = 1;
    elementBinding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

    // Background Descriptor Binding
    VkDescriptorSetLayoutBinding backgroundBinding{};
    backgroundBinding.binding = 2;
    backgroundBinding.descriptorType = sceneImageType;
    backgroundBinding.descriptorCount = 1;
    backgroundBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    // Environment Descriptor Binding
    VkDescriptorSetLayoutBinding environmentBinding = backgroundBinding;
    environmentBinding.binding = 3;
    std::vector<VkDescriptorSetLayoutBinding> bindings = {uniformBinding, elementBinding, backgroundBinding, environmentBinding};
    bindings.resize(13);
    for (uint32_t i = 4; i < 8; i++) {
        bindings[i] = backgroundBinding;
        bindings[i].binding = i;
    }
    bindings[8] = elementBinding;
    bindings[8].binding = 8;
    bindings[8].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

    bindings[9] = bindings[8];
    bindings[9].binding = 9;
    bindings[9].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

    bindings[10] = elementBinding;
    bindings[10].binding = 10;
    bindings[10].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    bindings[11] = backgroundBinding;
    bindings[11].binding = 11;

    bindings[12] = backgroundBinding;
    bindings[12].binding = 12;

    #ifdef UNIFY_SHADER_PROFILE
        VkDescriptorSetLayoutBinding profileBinding = elementBinding;
        profileBinding.binding = 13;
        profileBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
        bindings.push_back(profileBinding);
    #endif

    #ifdef UNIFY_NOISE_CACHE
        VkDescriptorSetLayoutBinding cacheBinding = elementBinding;
        cacheBinding.binding = 14;
        cacheBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
        bindings.push_back(cacheBinding);
    #endif

    // Ripple Pool Binding
    VkDescriptorSetLayoutBinding ripplePoolBinding = uniformBinding;
    ripplePoolBinding.binding = 15;
    ripplePoolBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    bindings.push_back(ripplePoolBinding);

    // Spectral Pool Binding
    VkDescriptorSetLayoutBinding spectralPoolBinding = uniformBinding;
    spectralPoolBinding.binding = 16;
    spectralPoolBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    bindings.push_back(spectralPoolBinding);

    // Material Pool Binding
    VkDescriptorSetLayoutBinding materialPoolBinding = uniformBinding;
    materialPoolBinding.binding = 17;
    bindings.push_back(materialPoolBinding);

    // MatMap Pool Binding
    VkDescriptorSetLayoutBinding matMapPoolBinding = uniformBinding;
    matMapPoolBinding.binding = 18;
    bindings.push_back(matMapPoolBinding);

    // Element Pool Binding
    VkDescriptorSetLayoutBinding elementPoolBinding = uniformBinding;
    elementPoolBinding.binding = 19;
    bindings.push_back(elementPoolBinding);

    // Ripple Overflow Binding
    VkDescriptorSetLayoutBinding rippleOverflowBinding = elementBinding;
    rippleOverflowBinding.binding = 20;
    rippleOverflowBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    bindings.push_back(rippleOverflowBinding);

    // Procedural Field Texture
    VkDescriptorSetLayoutBinding fieldBinding = backgroundBinding;
    fieldBinding.binding = 21;
    bindings.push_back(fieldBinding);

    // Ripple Field Texture
    VkDescriptorSetLayoutBinding rippleFieldBinding = backgroundBinding;
    rippleFieldBinding.binding = 22;
    bindings.push_back(rippleFieldBinding);

    // Thin Film Fresnel Texture
    VkDescriptorSetLayoutBinding thinFilmBinding = backgroundBinding;
    thinFilmBinding.binding = 23;
    bindings.push_back(thinFilmBinding);

    // Metal Fresnel Texture
    VkDescriptorSetLayoutBinding metalBinding = backgroundBinding;
    metalBinding.binding = 24;
    bindings.push_back(metalBinding);

    // Refraction Texture
    VkDescriptorSetLayoutBinding refractionBinding = backgroundBinding;
    refractionBinding.binding = 25;
    bindings.push_back(refractionBinding);

    // Separable Shape Texture
    VkDescriptorSetLayoutBinding shapeBinding = backgroundBinding;
    shapeBinding.binding = 26;
    bindings.push_back(shapeBinding);

    // Spatial Shape Texture
    VkDescriptorSetLayoutBinding spatialShapeBinding = backgroundBinding;
    spatialShapeBinding.binding = 27;
    bindings.push_back(spatialShapeBinding);

    // Film Thickness Texture
    VkDescriptorSetLayoutBinding filmThicknessBinding = backgroundBinding;
    filmThicknessBinding.binding = 28;
    bindings.push_back(filmThicknessBinding);

    // Element Disturbance Texture
    VkDescriptorSetLayoutBinding elementDisturbanceBinding = backgroundBinding;
    elementDisturbanceBinding.binding = 29;
    bindings.push_back(elementDisturbanceBinding);

    // Material Disturbance Texture
    VkDescriptorSetLayoutBinding materialDisturbanceBinding = backgroundBinding;
    materialDisturbanceBinding.binding = 30;
    bindings.push_back(materialDisturbanceBinding);

    // Blended Disturbance Texture
    VkDescriptorSetLayoutBinding blendedDisturbanceBinding = backgroundBinding;
    blendedDisturbanceBinding.binding = 31;
    bindings.push_back(blendedDisturbanceBinding);

    // Emboss Functional Texture
    VkDescriptorSetLayoutBinding embossBinding = backgroundBinding;
    embossBinding.binding = 32;
    bindings.push_back(embossBinding);

    // Cumulative Geometry Cache
    VkDescriptorSetLayoutBinding surfaceBinding = backgroundBinding;
    surfaceBinding.binding = 33;
    bindings.push_back(surfaceBinding);
    bindings.push_back({34, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr});
    bindings.push_back({35, sceneImageType, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr});
    bindings.push_back({36, sceneImageType, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr});
    bindings.push_back({37, sceneImageType, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr});
#ifdef UNIFY_SHARED_SAMPLERS
    bindings.push_back({39, VK_DESCRIPTOR_TYPE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT, nullptr});
    bindings.push_back({40, VK_DESCRIPTOR_TYPE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr});
    bindings.push_back({41, VK_DESCRIPTOR_TYPE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr});
#endif    
    for (auto& binding : bindings) {
        switch (binding.binding) {
            case 0: case 1: case 8: case 9: case 17: case 18: case 19:
            case 21: case 22: case 26: case 27: case 29: case 31: case 32:
                binding.stageFlags |= VK_SHADER_STAGE_COMPUTE_BIT;
                break;
        }
    }

    // Storage Buffer Limit Validation
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(device->getPhysicalDevice(), &properties);
    
    // Sampler and Sampled Image Descriptor Capacity Check
    const auto& limits = properties.limits;

    uint32_t fragmentSamplerCount = 0;
    uint32_t fragmentImageCount = 0;
    uint32_t totalSamplerCount = 0;
    uint32_t totalImageCount = 0;

    for (const auto& binding : bindings) {
        bool fragment = (binding.stageFlags & VK_SHADER_STAGE_FRAGMENT_BIT) != 0;
        bool combined = binding.descriptorType == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;

        if (combined || binding.descriptorType == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE) {
            totalImageCount += binding.descriptorCount;
            if (fragment) fragmentImageCount += binding.descriptorCount;
        }

        if (combined || binding.descriptorType == VK_DESCRIPTOR_TYPE_SAMPLER) {
            totalSamplerCount += binding.descriptorCount;
            if (fragment) fragmentSamplerCount += binding.descriptorCount;
        }
    }

#ifdef UNIFY_SHARED_SAMPLERS
    std::cout << "Shared samplers: ON\n";
#else
    std::cout << "Shared samplers: OFF\n";
#endif
    std::cout << "Fragment samplers: " << fragmentSamplerCount << " / " << limits.maxPerStageDescriptorSamplers << '\n';
    std::cout << "Fragment sampled images: " << fragmentImageCount << " / " << limits.maxPerStageDescriptorSampledImages << '\n';

    if (fragmentSamplerCount > limits.maxPerStageDescriptorSamplers || totalSamplerCount > limits.maxDescriptorSetSamplers) {
        throw std::runtime_error("Insufficient sampler descriptor capacity!");
    }

    if (fragmentImageCount > limits.maxPerStageDescriptorSampledImages || totalImageCount > limits.maxDescriptorSetSampledImages) {
        throw std::runtime_error("Insufficient sampled image descriptor capacity!");
    }

    // Buffer Storage Capacity Check
    uint32_t fragmentStorageCount = 0;
    uint32_t totalStorageCount = 0;
    for (const auto& binding : bindings) {
        if (binding.descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER) {
            totalStorageCount += binding.descriptorCount;

            if (binding.stageFlags & VK_SHADER_STAGE_FRAGMENT_BIT) fragmentStorageCount += binding.descriptorCount;
        }
    }
    if (fragmentStorageCount > properties.limits.maxPerStageDescriptorStorageBuffers || totalStorageCount > properties.limits.maxDescriptorSetStorageBuffers) throw std::runtime_error("Insufficient storage buffer descriptor capacity!");

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = static_cast<uint32_t>(bindings.size());
    layoutInfo.pBindings = bindings.data();
    if (vkCreateDescriptorSetLayout(device->getDevice(), &layoutInfo, nullptr, &descriptorSetLayout) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create descriptor set layout!");
    }
}

void Application::createDescriptorPool() {
    uint32_t setCount = MAX_FRAMES_IN_FLIGHT * backdropSlotsPerFrame;

#ifdef UNIFY_SHARED_SAMPLERS
    std::array<VkDescriptorPoolSize, 5> poolSizes{};
#else
    std::array<VkDescriptorPoolSize, 4> poolSizes{};
#endif

    // Uniform Buffers
    poolSizes[0].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    poolSizes[0].descriptorCount = setCount * 6;

    // Storage Buffers
    poolSizes[1].type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    poolSizes[1].descriptorCount = setCount * 5;

#ifdef UNIFY_SHADER_PROFILE
    poolSizes[1].descriptorCount += setCount;
#endif

#ifdef UNIFY_NOISE_CACHE
    poolSizes[1].descriptorCount += setCount;
#endif

    // Sampled Images
    poolSizes[2].type = sceneImageType;
    poolSizes[2].descriptorCount = setCount * 24;

    // Storage Images
    poolSizes[3] = {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, setCount};

#ifdef UNIFY_SHARED_SAMPLERS
    // Shared Samplers
    poolSizes[4] = {VK_DESCRIPTOR_TYPE_SAMPLER, setCount * 3};
#endif

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
    poolInfo.pPoolSizes = poolSizes.data();
    poolInfo.maxSets = setCount;

    if (vkCreateDescriptorPool(device->getDevice(), &poolInfo, nullptr, &descriptorPool) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create descriptor pool!");
    }
}

void Application::createDescriptorSets() {
    uint32_t setCount = MAX_FRAMES_IN_FLIGHT * backdropSlotsPerFrame;
    std::vector<VkDescriptorSetLayout> layouts(setCount, descriptorSetLayout);

    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = descriptorPool;
    allocInfo.descriptorSetCount = setCount;
    allocInfo.pSetLayouts = layouts.data();
    descriptorSets.resize(setCount);
    if (vkAllocateDescriptorSets(device->getDevice(), &allocInfo, descriptorSets.data()) != VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate descriptor sets!");
    }
    for (size_t i = 0; i < setCount; i++) {
        size_t frame = i / backdropSlotsPerFrame;

        // Frame Descriptors
        VkDescriptorBufferInfo bufferInfo{};
        bufferInfo.buffer = uniformBuffers[frame];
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
        
        // Compact Ripple Pool Descriptors
        VkDescriptorBufferInfo ripplePoolInfo{};
        ripplePoolInfo.buffer = ripplePoolBuffers[frame];
        ripplePoolInfo.offset = 0;
        ripplePoolInfo.range = RIPPLE_POOL_SIZE;
        VkWriteDescriptorSet ripplePoolWrite = descriptorWrite;
        ripplePoolWrite.dstBinding = 15;
        ripplePoolWrite.pBufferInfo = &ripplePoolInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &ripplePoolWrite, 0, nullptr);

        // Element Descriptors
        VkDescriptorBufferInfo elementInfo{};
        elementInfo.buffer = elementBuffers[frame];
        elementInfo.offset = 0;
        elementInfo.range = elementBufferSize;
        VkWriteDescriptorSet elementWrite{};
        elementWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        elementWrite.dstSet = descriptorSets[i];
        elementWrite.dstBinding = 1;
        elementWrite.dstArrayElement = 0;
        elementWrite.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        elementWrite.descriptorCount = 1;
        elementWrite.pBufferInfo = &elementInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &elementWrite, 0, nullptr);
        
        // Element Pool Descriptors
        VkDescriptorBufferInfo elementPoolInfo{};
        elementPoolInfo.buffer = elementPoolBuffers[frame];
        elementPoolInfo.offset = 0;
        elementPoolInfo.range = ELEMENT_POOL_SIZE;
        VkWriteDescriptorSet elementPoolWrite = descriptorWrite;
        elementPoolWrite.dstBinding = 19;
        elementPoolWrite.pBufferInfo = &elementPoolInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &elementPoolWrite, 0, nullptr);

        // Ripple Overflow Descriptors
        VkDescriptorBufferInfo rippleOverflowInfo{};
        rippleOverflowInfo.buffer = rippleOverflowBuffers[frame];
        rippleOverflowInfo.offset = 0;
        rippleOverflowInfo.range = rippleOverflowBufferSize;
        VkWriteDescriptorSet rippleOverflowWrite = elementWrite;
        rippleOverflowWrite.dstBinding = 20;
        rippleOverflowWrite.pBufferInfo = &rippleOverflowInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &rippleOverflowWrite, 0, nullptr);

        // Material Descriptors
        VkDescriptorBufferInfo materialInfo{};
        materialInfo.buffer = materialBuffer;
        materialInfo.offset = 0;
        materialInfo.range = materialBufferSize;
        VkWriteDescriptorSet materialWrite{};
        materialWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        materialWrite.dstSet = descriptorSets[i];
        materialWrite.dstBinding = 8;
        materialWrite.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        materialWrite.descriptorCount = 1;
        materialWrite.pBufferInfo = &materialInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &materialWrite, 0, nullptr);

        // Material Pool Descriptors
        VkDescriptorBufferInfo materialPoolInfo{};
        materialPoolInfo.buffer = materialPoolBuffer;
        materialPoolInfo.offset = 0;
        materialPoolInfo.range = MATERIAL_POOL_SIZE;
        VkWriteDescriptorSet materialPoolWrite = descriptorWrite;
        materialPoolWrite.dstBinding = 17;
        materialPoolWrite.pBufferInfo = &materialPoolInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &materialPoolWrite, 0, nullptr);

        // Spectral Descriptors
        VkDescriptorBufferInfo spectralInfo{};
        spectralInfo.buffer = spectralBuffer;
        spectralInfo.offset = 0;
        spectralInfo.range = spectralBufferSize;
        VkWriteDescriptorSet spectralWrite = materialWrite;
        spectralWrite.dstBinding = 10;
        spectralWrite.pBufferInfo = &spectralInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &spectralWrite, 0, nullptr);

        // Spectral Pool Descriptors
        VkDescriptorBufferInfo spectralPoolInfo{};
        spectralPoolInfo.buffer = spectralPoolBuffer;
        spectralPoolInfo.offset = 0;
        spectralPoolInfo.range = SPECTRAL_POOL_SIZE;
        VkWriteDescriptorSet spectralPoolWrite = descriptorWrite;
        spectralPoolWrite.dstBinding = 16;
        spectralPoolWrite.pBufferInfo = &spectralPoolInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &spectralPoolWrite, 0, nullptr);

        // MatMap Descriptors
        VkDescriptorBufferInfo matMapInfo{};
        matMapInfo.buffer = matMapBuffer;
        matMapInfo.offset = 0;
        matMapInfo.range = matMapBufferSize;
        VkWriteDescriptorSet matMapWrite{};
        matMapWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        matMapWrite.dstSet = descriptorSets[i];
        matMapWrite.dstBinding = 9;
        matMapWrite.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        matMapWrite.descriptorCount = 1;
        matMapWrite.pBufferInfo = &matMapInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &matMapWrite, 0, nullptr);

        // MatMap Pool Descriptors
        VkDescriptorBufferInfo matMapPoolInfo{};
        matMapPoolInfo.buffer = matMapPoolBuffer;
        matMapPoolInfo.offset = 0;
        matMapPoolInfo.range = MATMAP_POOL_SIZE;
        VkWriteDescriptorSet matMapPoolWrite = descriptorWrite;
        matMapPoolWrite.dstBinding = 18;
        matMapPoolWrite.pBufferInfo = &matMapPoolInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &matMapPoolWrite, 0, nullptr);

    #ifdef UNIFY_SHARED_SAMPLERS
        // Shared Texture Samplers
        const std::array<VkSampler, 3> sharedSamplers = {
            backgroundTexture.sampler,
            environmentTexture.sampler,
            fibreTexture.sampler
        };
        std::array<VkDescriptorImageInfo, 3> samplerInfos{};
        std::array<VkWriteDescriptorSet, 3> samplerWrites{};
        for (uint32_t j = 0; j < sharedSamplers.size(); j++) {
            if (sharedSamplers[j] == VK_NULL_HANDLE) {
                throw std::runtime_error("Missing shared texture sampler!");
            }
            samplerInfos[j].sampler = sharedSamplers[j];
            samplerWrites[j].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            samplerWrites[j].dstSet = descriptorSets[i];
            samplerWrites[j].dstBinding = 39u + j;
            samplerWrites[j].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
            samplerWrites[j].descriptorCount = 1;
            samplerWrites[j].pImageInfo = &samplerInfos[j];
        }
        vkUpdateDescriptorSets(device->getDevice(), static_cast<uint32_t>(samplerWrites.size()), samplerWrites.data(), 0, nullptr);
    #endif

        // Procedural Field Descriptor
        VkDescriptorImageInfo fieldInfo{};
        fieldInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        fieldInfo.imageView = fieldTextures[frame].view;
        fieldInfo.sampler = fieldTextures[frame].sampler;
        VkWriteDescriptorSet fieldWrite{};
        fieldWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        fieldWrite.dstSet = descriptorSets[i];
        fieldWrite.dstBinding = 21;
        fieldWrite.descriptorType = sceneImageType;
        fieldWrite.descriptorCount = 1;
        fieldWrite.pImageInfo = &fieldInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &fieldWrite, 0, nullptr);

        // Ripple Field Descriptor
        VkDescriptorImageInfo rippleFieldInfo{};
        rippleFieldInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        rippleFieldInfo.imageView = rippleTextures[frame].view;
        rippleFieldInfo.sampler = rippleTextures[frame].sampler;
        VkWriteDescriptorSet rippleFieldWrite = fieldWrite;
        rippleFieldWrite.dstBinding = 22;
        rippleFieldWrite.pImageInfo = &rippleFieldInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &rippleFieldWrite, 0, nullptr);

        // Thin-film Fresnel Descriptor
        VkDescriptorImageInfo thinFilmInfo{};
        thinFilmInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        thinFilmInfo.imageView = thinFilmTexture.view;
        thinFilmInfo.sampler = thinFilmTexture.sampler;
        VkWriteDescriptorSet thinFilmWrite = fieldWrite;
        thinFilmWrite.dstBinding = 23;
        thinFilmWrite.pImageInfo = &thinFilmInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &thinFilmWrite, 0, nullptr);

        // Metallic Fresnel Descriptor
        VkDescriptorImageInfo metalInfo{};
        metalInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        metalInfo.imageView = metalTexture.view;
        metalInfo.sampler = metalTexture.sampler;
        VkWriteDescriptorSet metalWrite = fieldWrite;
        metalWrite.dstBinding = 24;
        metalWrite.pImageInfo = &metalInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &metalWrite, 0, nullptr);

        auto bindOptionalCache = [&](uint32_t binding, const Texture& texture) {
            const Texture& source = texture.view != VK_NULL_HANDLE ? texture : fieldTextures[frame];
            VkDescriptorImageInfo info{};
            info.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            info.imageView = source.view;
            info.sampler = source.sampler;
            VkWriteDescriptorSet write = fieldWrite;
            write.dstBinding = binding;
            write.pImageInfo = &info;
            vkUpdateDescriptorSets(device->getDevice(), 1, &write, 0, nullptr);
        };

        bindOptionalCache(25, refractionTexture);
        bindOptionalCache(26, shapeTexture);
        bindOptionalCache(27, spatialShapeTexture);

        // Film Thickness Cache Descriptor
        VkDescriptorImageInfo filmThicknessInfo{};
        filmThicknessInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        filmThicknessInfo.imageView = filmThicknessTextures[frame].view;
        filmThicknessInfo.sampler = filmThicknessTextures[frame].sampler;
        VkWriteDescriptorSet filmThicknessWrite = fieldWrite;
        filmThicknessWrite.dstBinding = 28;
        filmThicknessWrite.pImageInfo = &filmThicknessInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &filmThicknessWrite, 0, nullptr);

        // Element Disturbance Cache Descriptor
        VkDescriptorImageInfo elementDisturbanceInfo{};
        elementDisturbanceInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        elementDisturbanceInfo.imageView = elementDisturbanceTextures[frame].view;
        elementDisturbanceInfo.sampler = elementDisturbanceTextures[frame].sampler;
        VkWriteDescriptorSet elementDisturbanceWrite = fieldWrite;
        elementDisturbanceWrite.dstBinding = 29;
        elementDisturbanceWrite.pImageInfo = &elementDisturbanceInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &elementDisturbanceWrite, 0, nullptr);

        // Material Disturbance Cache Descriptor
        VkDescriptorImageInfo materialDisturbanceInfo{};
        materialDisturbanceInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        materialDisturbanceInfo.imageView = materialDisturbanceTextures[frame].view;
        materialDisturbanceInfo.sampler = materialDisturbanceTextures[frame].sampler;
        VkWriteDescriptorSet materialDisturbanceWrite = fieldWrite;
        materialDisturbanceWrite.dstBinding = 30;
        materialDisturbanceWrite.pImageInfo = &materialDisturbanceInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &materialDisturbanceWrite, 0, nullptr);

        // Blended Disturbance Cache Descriptor
        VkDescriptorImageInfo blendedDisturbanceInfo{};
        blendedDisturbanceInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        blendedDisturbanceInfo.imageView = blendedDisturbanceTextures[frame].view;
        blendedDisturbanceInfo.sampler = blendedDisturbanceTextures[frame].sampler;
        VkWriteDescriptorSet blendedDisturbanceWrite = fieldWrite;
        blendedDisturbanceWrite.dstBinding = 31;
        blendedDisturbanceWrite.pImageInfo = &blendedDisturbanceInfo;
        vkUpdateDescriptorSets(device->getDevice(), 1, &blendedDisturbanceWrite, 0, nullptr);

        bindOptionalCache(32, embossTexture);

        // Cumulative Surface Cache
        bindOptionalCache(33, surfaceTextures[frame]);
        if (surfaceCacheEnabled) {
            VkDescriptorImageInfo outputInfo{};
            outputInfo.imageView = surfaceTextures[frame].view;
            outputInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
            VkWriteDescriptorSet outputWrite{};
            outputWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            outputWrite.dstSet = descriptorSets[i];
            outputWrite.dstBinding = 34;
            outputWrite.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
            outputWrite.descriptorCount = 1;
            outputWrite.pImageInfo = &outputInfo;
            vkUpdateDescriptorSets(device->getDevice(), 1, &outputWrite, 0, nullptr);
        }

        // Irradiance and Fibre Textures
        bindOptionalCache(35, irradianceTexture);
        bindOptionalCache(36, fibreTexture);
        bindOptionalCache(37, surfaceCoordinateTexture);

        // Background and Environment Descriptors
        std::array<Texture*, 2> textures = {&backgroundTexture, &environmentTexture};
        for (uint32_t j = 0; j < textures.size(); j++) {
            VkDescriptorImageInfo imageInfo{};
            imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            imageInfo.imageView = textures[j]->view;
            imageInfo.sampler = textures[j]->sampler != VK_NULL_HANDLE ? textures[j]->sampler : backgroundTexture.sampler;
            VkWriteDescriptorSet imageWrite{};
            imageWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            imageWrite.dstSet = descriptorSets[i];
            imageWrite.dstBinding = 2 + j;
            imageWrite.descriptorType = sceneImageType;
            imageWrite.descriptorCount = 1;
            imageWrite.pImageInfo = &imageInfo;
            vkUpdateDescriptorSets(device->getDevice(), 1, &imageWrite, 0, nullptr);
        }

        // Shader Profiling Descriptors
        if (shaderProfileBytes != 0) {
            VkDescriptorBufferInfo profileInfo{};
            profileInfo.buffer = shaderProfileBuffers[frame];
            profileInfo.range = shaderProfileBytes;

            VkWriteDescriptorSet profileWrite{};
            profileWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            profileWrite.dstSet = descriptorSets[i];
            profileWrite.dstBinding = 13;
            profileWrite.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            profileWrite.descriptorCount = 1;
            profileWrite.pBufferInfo = &profileInfo;

            vkUpdateDescriptorSets(device->getDevice(), 1, &profileWrite, 0, nullptr);
        }

        if (noiseCacheBytes != 0) {
            VkDescriptorBufferInfo cacheInfo{};
            cacheInfo.buffer = noiseCacheBuffers[frame];
            cacheInfo.range = noiseCacheBytes;

            VkWriteDescriptorSet cacheWrite{};
            cacheWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            cacheWrite.dstSet = descriptorSets[i];
            cacheWrite.dstBinding = 14;
            cacheWrite.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            cacheWrite.descriptorCount = 1;
            cacheWrite.pBufferInfo = &cacheInfo;

            vkUpdateDescriptorSets(device->getDevice(), 1, &cacheWrite, 0, nullptr);
        }
    }
    std::cout << "Descriptor sets: " << descriptorSets.size() << '\n';
}

// ================================================
// UNIFORM BUFFER
// ================================================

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
    std::cout << "Uniform buffers: " << MAX_FRAMES_IN_FLIGHT << " x " << bufferSize << " bytes\n";
    
    // Ripple Pool UBO Creation
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        createBuffer(RIPPLE_POOL_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, ripplePoolBuffers[i], ripplePoolMemory[i]);
        if (vkMapMemory(device->getDevice(), ripplePoolMemory[i], 0, RIPPLE_POOL_SIZE, 0, &ripplePoolMapped[i]) != VK_SUCCESS) {
            throw std::runtime_error("Failed to map ripple pool!");
        }
    }

    std::cout << "Ripple pools: " << MAX_FRAMES_IN_FLIGHT << " x " << RIPPLE_POOL_SIZE << " bytes\n";
}

void Application::updateUniformBuffer() {
    VkExtent2D extent = swapChain->getExtent();
    static const char* test = std::getenv("UNIFY_FEATURE_TEST");
    frameUniforms.width = static_cast<float>(extent.width);
    frameUniforms.height = static_cast<float>(extent.height);
    frameUniforms.time = test ? 3.0f : animationTime();
    if (stressBenchmark && std::getenv("UNIFY_FREEZE_STRESS")) frameUniforms.time = 1.0f;
    if (visLayer >= 0) frameUniforms.time = 0.0f;
    static const char* wobbleEnv = std::getenv("UNIFY_VIEWPORT_WOBBLE");
    static const bool wobbleEnabled = wobbleEnv && std::strcmp(wobbleEnv, "1") == 0;
    if (wobbleEnabled && !stressBenchmark) {
        EM.updateViewportWobble(frameUniforms.time, glm::vec2(frameUniforms.width, frameUniforms.height));
    }
    if (stressBenchmark) {
        constexpr float interval = 0.1f;
        uint32_t tick = static_cast<uint32_t>(frameUniforms.time / interval);
        // Start with ten established ripple events per element
        frameUniforms.time += 1.15f;
        while (stressRippleTick <= tick + 9u) {
            float eventTime = float(stressRippleTick) * interval;
            for (uint32_t i = 0; i < EM.count(); i++) {
                uint32_t sequence = stressRippleTick + i * 17u;
                float x = 0.1f + 0.8f * float((sequence * 7u) % 23u) / 22.0f;
                float y = 0.1f + 0.8f * float((sequence * 13u) % 29u) / 28.0f;
                EM.benchmarkRipple(i, glm::vec2(x, y), eventTime);
            }
            stressRippleTick++;
        }
    }
    frameUniforms.brightness = 1.0f;
    frameUniforms.testFlags = test ? static_cast<uint32_t>(std::strtoul(test, nullptr, 10)) : 0u;
    frameUniforms.testFlags &= 0x0fffffffu;
#ifndef UNIFY_IOS
    if (!headless && !test && surfaceCoordinateCacheEnabled && glfwGetKey(window->getWindow(), GLFW_KEY_F) == GLFW_PRESS) {
        frameUniforms.testFlags |= 2048u;
    }
#endif
    if (visLayer >= 0) {
        if (extent.width > 4096 || extent.height > 2304) {
            throw std::runtime_error("Visibility resolution exceeded");
        }
        if (visSize.width != extent.width || visSize.height != extent.height) {
            visHeat.clear();
            visSize = extent;
        }

        void* dst = shaderProfileMapped[currentFrame];

        if (!visReplay.empty()) {
            frameUniforms.testFlags = 0x50000000u;

            std::memset(dst, 0, shaderProfileBytes);
            std::memcpy(dst, visReplay.data(), visReplay.size() * sizeof(uint32_t));
        }
        else if (visHeat.empty()) {
            frameUniforms.testFlags = 0x40000000u;
            std::memset(dst, 0, shaderProfileBytes);
        }
        else {
            frameUniforms.testFlags = 0x20000000u;
            std::memcpy(dst, visHeat.data(), visHeat.size() * sizeof(uint32_t));
        }
    }
    memcpy(uniformBuffersMapped[currentFrame], &frameUniforms, sizeof(FrameUniforms));
    updateNoiseCache();
}

void Application::destroyUniformResources() {
    VkDevice logicalDevice = device->getDevice();
    vkDestroyDescriptorPool(logicalDevice, descriptorPool, nullptr);
    for (size_t i = 0; i < uniformBuffers.size(); i++) {
        vkUnmapMemory(logicalDevice, uniformBuffersMemory[i]);
        vkDestroyBuffer(logicalDevice, uniformBuffers[i], nullptr);
        vkFreeMemory(logicalDevice, uniformBuffersMemory[i], nullptr);
    }

    // Ripple Pool UBO Destruction
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        vkUnmapMemory(logicalDevice, ripplePoolMemory[i]);
        vkDestroyBuffer(logicalDevice, ripplePoolBuffers[i], nullptr);
        vkFreeMemory(logicalDevice, ripplePoolMemory[i], nullptr);
    }
    vkDestroyDescriptorSetLayout(logicalDevice, descriptorSetLayout, nullptr);
}

// ================================================
// TEXTURES
// ================================================

Texture Application::loadTexture(const char* path, bool environment) {
    Texture texture{};
    VkDevice logicalDevice = device->getDevice();

    int width, height, channels;
    bool hdr = stbi_is_hdr(path);

    void* pixels = hdr ? static_cast<void*>(stbi_loadf(path, &width, &height, &channels, 4)) : static_cast<void*>(stbi_load(path, &width, &height, &channels, 4));

    if (!pixels) {
        throw std::runtime_error(std::string("Failed to load texture: ") + path);
    }

    texture.mipLevels = std::bit_width(static_cast<uint32_t>(std::max(width, height)));
    texture.extent = {static_cast<uint32_t>(width), static_cast<uint32_t>(height)};
    VkFormat format = hdr ? VK_FORMAT_R32G32B32A32_SFLOAT : VK_FORMAT_R8G8B8A8_SRGB;
    VkDeviceSize imageSize = VkDeviceSize(width) * height * 4 * (hdr ? sizeof(float) : sizeof(uint8_t));

    VkBuffer stagingBuffer;
    VkDeviceMemory stagingMemory;

    createBuffer(imageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, stagingBuffer, stagingMemory);

    void* mapped;

    if (vkMapMemory(logicalDevice, stagingMemory, 0, imageSize, 0, &mapped) != VK_SUCCESS) {
        throw std::runtime_error("Failed to map texture staging buffer!");
    }

    memcpy(mapped, pixels, imageSize);

    vkUnmapMemory(logicalDevice, stagingMemory);
    stbi_image_free(pixels);

    VkFormatProperties formatProperties{};
    vkGetPhysicalDeviceFormatProperties(device->getPhysicalDevice(), format, &formatProperties);

    VkFormatFeatureFlags required = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT | VK_FORMAT_FEATURE_BLIT_SRC_BIT | VK_FORMAT_FEATURE_BLIT_DST_BIT;

    if ((formatProperties.optimalTilingFeatures & required) != required) {
        throw std::runtime_error("Texture format does not support linear sampling!");
    }

    VkImageCreateInfo imageInfo{};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.extent = {static_cast<uint32_t>(width), static_cast<uint32_t>(height), 1};
    imageInfo.mipLevels = texture.mipLevels;
    imageInfo.arrayLayers = 1;
    imageInfo.format = format;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageInfo.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateImage(logicalDevice, &imageInfo, nullptr, &texture.image) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create texture image!");
    }

    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(logicalDevice, texture.image, &requirements);

    VkMemoryAllocateInfo memoryInfo{};
    memoryInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    memoryInfo.allocationSize = requirements.size;
    memoryInfo.memoryTypeIndex = findMemoryType(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

    if (vkAllocateMemory(logicalDevice, &memoryInfo, nullptr, &texture.memory) != VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate texture memory!");
    }

    if (vkBindImageMemory(logicalDevice, texture.image, texture.memory, 0) != VK_SUCCESS) {
        throw std::runtime_error("Failed to bind texture memory!");
    }

    VkCommandBufferAllocateInfo commandInfo{};
    commandInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    commandInfo.commandPool = commandPool;
    commandInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    commandInfo.commandBufferCount = 1;

    VkCommandBuffer cmd;

    if (vkAllocateCommandBuffers(logicalDevice, &commandInfo, &cmd) != VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate texture command buffer!");
    }

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    if (vkBeginCommandBuffer(cmd, &beginInfo) != VK_SUCCESS) {
        throw std::runtime_error("Failed to begin texture command buffer!");
    }

    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = texture.image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, texture.mipLevels, 0, 1};
    barrier.srcAccessMask = 0;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    VkBufferImageCopy region{};
    region.bufferOffset = 0;
    region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.imageExtent = {static_cast<uint32_t>(width), static_cast<uint32_t>(height), 1};

    vkCmdCopyBufferToImage(cmd, stagingBuffer, texture.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

    int32_t mipWidth = width;
    int32_t mipHeight = height;

    barrier.subresourceRange.levelCount = 1;

    for (uint32_t i = 1; i < texture.mipLevels; i++) {
        barrier.subresourceRange.baseMipLevel = i - 1;
        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;

        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

        int32_t nextWidth = std::max(1, mipWidth / 2);
        int32_t nextHeight = std::max(1, mipHeight / 2);

        VkImageBlit blit{};

        blit.srcOffsets[0] = {0, 0, 0};
        blit.srcOffsets[1] = {mipWidth, mipHeight, 1};
        blit.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, i - 1, 0, 1};

        blit.dstOffsets[0] = {0, 0, 0};
        blit.dstOffsets[1] = {nextWidth, nextHeight, 1};
        blit.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, i, 0, 1};

        vkCmdBlitImage(cmd, texture.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, texture.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_LINEAR);

        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

        mipWidth = nextWidth;
        mipHeight = nextHeight;
    }

    barrier.subresourceRange.baseMipLevel = texture.mipLevels - 1;
    barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
    if (vkEndCommandBuffer(cmd) != VK_SUCCESS) {
        throw std::runtime_error("Failed to record texture commands!");
    }

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &cmd;

    if (vkQueueSubmit(device->getGraphicsQueue(), 1, &submitInfo, VK_NULL_HANDLE) != VK_SUCCESS) {
        throw std::runtime_error("Failed to submit texture upload!");
    }

    if (vkQueueWaitIdle(device->getGraphicsQueue()) != VK_SUCCESS) {
        throw std::runtime_error("Failed to complete texture upload!");
    }

    vkFreeCommandBuffers(logicalDevice, commandPool, 1, &cmd);
    vkDestroyBuffer(logicalDevice, stagingBuffer, nullptr);
    vkFreeMemory(logicalDevice, stagingMemory, nullptr);

    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = texture.image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = format;
    viewInfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, texture.mipLevels, 0, 1};

    if (vkCreateImageView(logicalDevice, &viewInfo, nullptr, &texture.view) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create texture image view!");
    }

    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.addressModeU = environment ? VK_SAMPLER_ADDRESS_MODE_REPEAT : VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.anisotropyEnable = VK_FALSE;
    samplerInfo.compareEnable = VK_FALSE;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    samplerInfo.minLod = 0.0f;
    samplerInfo.maxLod = static_cast<float>(texture.mipLevels - 1);
    samplerInfo.unnormalizedCoordinates = VK_FALSE;

    if (vkCreateSampler(logicalDevice, &samplerInfo, nullptr, &texture.sampler) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create texture sampler!");
    }

    std::cout << "Texture loaded: " << path << " | " << width << " x " << height << " | Mip levels: " << texture.mipLevels << (hdr ? " | HDR" : " | SDR") << '\n';

    return texture;

}

void Application::destroyTexture(Texture& texture) {
    VkDevice logicalDevice = device->getDevice();
    vkDestroySampler(logicalDevice, texture.sampler, nullptr);
    vkDestroyImageView(logicalDevice, texture.view, nullptr);
    vkDestroyImage(logicalDevice, texture.image, nullptr);
    vkFreeMemory(logicalDevice, texture.memory, nullptr);
    texture = {};
}

// ================================================
// MATERIALS
// ================================================

static IridescentProperties makeFilmProfile(const CoatingProperties& coat) {
    IridescentProperties ir{};
    ir.filmMu = coat.refractiveIndex;
    ir.substrateMu = coat.substrateMu;
    ir.reflectionStrength = coat.reflectionStrength;
    ir.spectralSamples = coat.spectralSamples;
    ir.film = coat.film;
    return ir;
}

MaterialID Application::createMaterial(const MaterialProperties& properties) {
    if (materialBuffer != VK_NULL_HANDLE) throw std::runtime_error("Cannot register materials while the renderer is running!");
    if (properties.type != MaterialType::Glass && properties.type != MaterialType::Metal && properties.type != MaterialType::Iridescent && properties.type != MaterialType::Paper && properties.type != MaterialType::Plastic) throw std::runtime_error("Invalid material type!");

    if (properties.type == MaterialType::Plastic) {
        const auto& plastic = properties.plastic;

        if (!std::isfinite(plastic.refractiveIndex) || plastic.refractiveIndex < 1.0f) throw std::runtime_error("Invalid plastic refractive index!");
        if (!std::isfinite(plastic.reflectionStrength) || plastic.reflectionStrength < 0.0f) throw std::runtime_error("Invalid plastic reflection strength!");
        if (!std::isfinite(plastic.environmentStrength) || plastic.environmentStrength < 0.0f) throw std::runtime_error("Invalid plastic environment strength!");
        if (!std::isfinite(plastic.scatteringStrength) || plastic.scatteringStrength < 0.0f) throw std::runtime_error("Invalid plastic scattering strength!");
        if (!std::isfinite(plastic.scatteringFalloff) || plastic.scatteringFalloff < 0.0f) throw std::runtime_error("Invalid plastic scattering falloff!");
        if (!std::isfinite(plastic.translucency) || plastic.translucency < 0.0f || plastic.translucency > 1.0f) throw std::runtime_error("Invalid plastic translucency!");
        if (!std::isfinite(plastic.blurLevel) || plastic.blurLevel < 0.0f || plastic.blurLevel > 4.0f) throw std::runtime_error("Invalid plastic blur level!");
        if (!std::isfinite(plastic.blurPower) || plastic.blurPower < 0.0f) throw std::runtime_error("Invalid plastic blur power!");
    }

    if (properties.type == MaterialType::Iridescent || properties.coating.type == CoatingType::ThinFilm) {
        const auto ir = properties.type == MaterialType::Iridescent ? properties.iridescent : makeFilmProfile(properties.coating);
        const auto& film = ir.film;
        if (!std::isfinite(ir.filmMu) || ir.filmMu < 1.0f) throw std::runtime_error("Invalid film refractive index!");
        if (!std::isfinite(ir.substrateMu) || ir.substrateMu < 1.0f) throw std::runtime_error("Invalid substrate refractive index!");
        if (!std::isfinite(film.baseThickness) || film.baseThickness < 0.0f) throw std::runtime_error("Invalid film thickness!");
        if (!std::isfinite(film.amplitude) || film.amplitude < 0.0f || film.amplitude > film.baseThickness) throw std::runtime_error("Invalid film thickness amplitude!");
        if (!std::isfinite(film.frequency) || film.frequency <= 0.0f) throw std::runtime_error("Invalid film frequency!");
        if (!std::isfinite(film.speed)) throw std::runtime_error("Invalid film speed!");
        if (!std::isfinite(film.phase)) throw std::runtime_error("Invalid film phase!");
        if (ir.spectralSamples < 6) throw std::runtime_error("Invalid iridescent spectral sample count!");
        if (!std::isfinite(ir.reflectionStrength) || ir.reflectionStrength < 0.0f) throw std::runtime_error("Invalid reflection strength!");
        if (!std::isfinite(ir.transmissionStrength) || ir.transmissionStrength < 0.0f) throw std::runtime_error("Invalid transmission strength!");
        if (!std::isfinite(ir.backgroundGap) || ir.backgroundGap < 0.0f) throw std::runtime_error("Invalid background gap!");
        if (!std::isfinite(ir.blurLevel) || ir.blurLevel < 0.0f) throw std::runtime_error("Invalid blur level!");
    }

    const auto& coat = properties.coating;
    if (coat.type != CoatingType::None && coat.type != CoatingType::Clear && coat.type != CoatingType::ThinFilm)
        throw std::runtime_error("Unsupported coating type!");

    if (coat.type != CoatingType::None) {
        if (properties.type == MaterialType::Iridescent) throw std::runtime_error("Legacy iridescent material already contains a coating!");
        if (!std::isfinite(coat.coverage) || coat.coverage < 0.0f || coat.coverage > 1.0f) throw std::runtime_error("Invalid coating coverage!");
        if (!std::isfinite(coat.refractiveIndex) || coat.refractiveIndex < 1.0f) throw std::runtime_error("Invalid coating refractive index!");
        if (!std::isfinite(coat.roughness) || coat.roughness < 0.0f || coat.roughness > 1.0f) throw std::runtime_error("Invalid coating roughness!");
        if (!std::isfinite(coat.reflectionStrength) || coat.reflectionStrength < 0.0f) throw std::runtime_error("Invalid coating reflection strength!");
    }

    validateDisturbance(properties.disturbance);
    MaterialID id = static_cast<MaterialID>(materials.size());
    materials.push_back(properties);

    return id;
}

void Application::createMaterialBuffer() {
    thinFilmParameters.clear();
    metalParameters.clear();
    opticalRows.clear();
    std::vector<MaterialGPU> gpuMaterials;
    std::vector<SpectralSampleGPU> spectralWeights;
    std::vector<SpectralSampleGPU> spectralPool;
    spectralPool.reserve(MAX_SPECTRAL_SAMPLES);
    const char* forceSSBOEnv = std::getenv("UNIFY_SPECTRAL_SSBO");
    bool forceSSBO = forceSSBOEnv && std::strcmp(forceSSBOEnv, "1") == 0;
    const char* preintegrateEnv = std::getenv("UNIFY_SPECTRAL_PREINTEGRATE");
    bool preintegrate = preintegrateEnv && std::strcmp(preintegrateEnv, "1") == 0;
    std::cout << "Spectral preintegration: " << (preintegrate ? "ON" : "OFF") << '\n';
    // Spectral Samples Allocation Lambda
    auto allocateSpectralSamples = [&](const std::vector<SpectralSampleGPU>& samples) -> uint32_t {
        if (!forceSSBO && spectralPool.size() + samples.size() <= MAX_SPECTRAL_SAMPLES) {
            uint32_t offset = static_cast<uint32_t>(spectralPool.size());
            spectralPool.insert(spectralPool.end(), samples.begin(), samples.end());
            return offset;
        }
        uint32_t offset = MAX_SPECTRAL_SAMPLES + static_cast<uint32_t>(spectralWeights.size());
        spectralWeights.insert(spectralWeights.end(), samples.begin(), samples.end());
        return offset;
    };

    std::vector<MaterialGPU> filmProfiles;
    auto packFilm = [&](MaterialGPU& data, const IridescentProperties& ir) {
        const auto& film = ir.film;

        data.info.y = static_cast<uint32_t>(ir.spectralSamples);
        data.info.z = film.seed;

        auto weights = computeSpectralWeights(ir.spectralSamples);
        std::vector<SpectralSampleGPU> samples;
        samples.reserve(weights.size());

        for (const auto& weight : weights) {
            glm::vec4 spectralWeight = glm::vec4(glm::vec3(weight), 1.0f / weight.w);
            samples.push_back({spectralWeight, glm::vec4(0.0f)});
        }

        data.info.w = allocateSpectralSamples(samples);
        data.surface.y = ir.reflectionStrength;
        data.surface.z = ir.blurLevel;
        data.opticalA = computeThinFilmCoefficients(ir);
        data.coatingOptics = glm::vec4(ir.filmMu, ir.substrateMu, ir.backgroundGap, ir.transmissionStrength);
        data.iridescentFilm = glm::vec4(film.baseThickness, film.amplitude, film.frequency, film.speed);

        float amplitude = std::abs(film.amplitude);
        float minThickness = film.baseThickness - amplitude;
        float maxThickness = film.baseThickness + amplitude;

        uint32_t layer = static_cast<uint32_t>(thinFilmParameters.size());

        ThinFilmParameters params{};
        params.info = glm::uvec4(layer, data.info.y, data.info.w, 0u);
        params.optics = glm::vec4(ir.filmMu, ir.substrateMu, minThickness, maxThickness);
        params.coefficients = data.opticalA;
        thinFilmParameters.push_back(params);

        data.opticalB = glm::vec4(static_cast<float>(layer), minThickness, maxThickness, film.phase);
    };

    gpuMaterials.reserve(materials.size());
    for (const auto& material : materials) {
        MaterialGPU data{};

        const auto& glass = material.glass;
        const auto& metal = material.metal;

        float reflectionStrength = material.type == MaterialType::Glass ? glass.reflectionStrength : metal.reflectionStrength;

        data.info = glm::uvec4(static_cast<uint32_t>(material.type), static_cast<uint32_t>(glass.spectralSamples), 0u, 0u);

        data.glassRefraction = glm::vec4(glass.refractiveIndex, glass.dispersion, glass.backgroundGap, glass.absorptionPower);
        data.glassTint = glm::vec4(glass.tint[0], glass.tint[1], glass.tint[2], glass.absorptionStrength);

        data.surface = glm::vec4(std::exp2(material.roughness * 6.0f), reflectionStrength, glass.blurStrength, glass.blurPower);

        if (material.type == MaterialType::Paper) {
            const auto& paper = material.paper;
            const auto& A = paper.startColour;
            const auto& B = paper.endColour;
            data.opticalA = glm::vec4(A[0], A[1], A[2], std::clamp(paper.grain, 0.0f, 1.0f));
            data.opticalB = glm::vec4(B[0], B[1], B[2], std::max(paper.environmentStrength, 0.0f));
            data.surface = glm::vec4(material.roughness, 0.0f, std::clamp(paper.fibres, 0.0f, 1.0f), std::clamp(paper.sheen, 0.0f, 1.0f));
        }

        if (material.type == MaterialType::Plastic) {
            const auto& plastic = material.plastic;
            const auto& colour = plastic.colour;
            float mu = plastic.refractiveIndex;
            float ratio = (mu - 1.0f) / (mu + 1.0f);
            float F0 = ratio * ratio;
            data.opticalA = glm::vec4(colour[0], colour[1], colour[2], F0);
            data.opticalB = glm::vec4(plastic.scatteringStrength, plastic.scatteringFalloff, plastic.translucency, plastic.blurLevel);
            data.surface.y = plastic.reflectionStrength;
            data.surface.z = plastic.environmentStrength;
            data.surface.w = plastic.blurPower;
        }

        if (material.type == MaterialType::Metal) {
            computeMetalCoefficients(metal, data.opticalA, data.opticalB);
            uint32_t layer = static_cast<uint32_t>(metalParameters.size());
            MetalParameters params{};
            params.info = glm::uvec4(layer, 0u, 0u, 0u);
            params.opticalA = data.opticalA;
            params.opticalB = data.opticalB;
            metalParameters.push_back(params);
            data.info.z = layer;
        }

        if (material.type == MaterialType::Glass) {
            data.opticalA.x = computeGlassFresnel(glass);
            auto anchorEta = [&](float lambda) {
                return 1.0f / (glass.refractiveIndex + glass.dispersion * 1000000.0f / (lambda * lambda));
            };
            data.opticalA.y = anchorEta(380.0f);
            data.opticalA.z = anchorEta(565.0f);
            data.opticalA.w = anchorEta(750.0f);
            if (spectralMode == 0u) {
                auto samples = computeGlassSpectralSamples(glass.spectralSamples, glass.refractiveIndex, glass.dispersion, data.glassTint);
                data.info.y = static_cast<uint32_t>(samples.size());
                data.info.w = allocateSpectralSamples(samples);
            }
            else {
                uint32_t maximum = spectralMode == 1u ? spectralMaximum : static_cast<uint32_t>(std::clamp(glass.maxSpectralSamples, 1, 64));
                auto samples = computeAdaptiveGlassSamples(static_cast<int>(maximum), glass.refractiveIndex, glass.dispersion, data.glassTint);
                if (preintegrate) {
                    data.opticalB = preintegrateGlassSamples(samples);
                }
                if (opticalCacheEnabled) {
                    const auto& a = data.opticalA;
                    float eta = samples.at(0).optics.x;
                    for (float v : {a.y, a.z, a.w, eta}) {
                        if (!(v > 0.0f && v <= 1.0f)) throw std::runtime_error("Unsupported glass eta for optical cache");
                    }
                    float layer = static_cast<float>(gpuMaterials.size());
                    opticalRows.push_back({a.x, a.y, a.z, a.w, eta, layer, 1.0f, 0.0f});
                }
                data.info.y = static_cast<uint32_t>(std::max(glass.spectralSamples, 2));
                data.info.z = maximum;
                data.info.w = allocateSpectralSamples(samples);
            }
        }

        const auto& coat = material.coating;
        data.coatingOptics = glm::vec4(0.0f);
        data.iridescentFilm = glm::vec4(0.0f);
        if (coat.type != CoatingType::None && coat.coverage > 0.0f) {
            float ratio = (coat.refractiveIndex - 1.0f) / (coat.refractiveIndex + 1.0f);
            float F0 = ratio * ratio;
            float spread = std::exp2(coat.roughness * 6.0f);
            data.coatingOptics = glm::vec4(coat.coverage, F0, spread, coat.reflectionStrength);
            if (coat.type == CoatingType::ThinFilm) {
                MaterialGPU profile{};
                profile.info = glm::uvec4(static_cast<uint32_t>(MaterialType::Iridescent), 0u, 0u, 0u);
                packFilm(profile, makeFilmProfile(coat));
                uint32_t profileID = static_cast<uint32_t>(materials.size() + filmProfiles.size());
                data.iridescentFilm.x = static_cast<float>(profileID);
                filmProfiles.push_back(profile);
            }
        }
        if (material.type == MaterialType::Iridescent) {
            packFilm(data, material.iridescent);
        }
        data.disturbance = packDisturbance(material.disturbance);
        gpuMaterials.push_back(data);
    }
    gpuMaterials.insert(gpuMaterials.end(), filmProfiles.begin(), filmProfiles.end());
    size_t poolCount = std::min<size_t>(gpuMaterials.size(), materialPoolCapacity);
    size_t overflowCount = gpuMaterials.size() - poolCount;

    // MATERIAL UBO
    createBuffer(MATERIAL_POOL_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, materialPoolBuffer, materialPoolMemory);
    void* materialPoolMapped = nullptr;
    if (vkMapMemory(device->getDevice(), materialPoolMemory, 0, MATERIAL_POOL_SIZE, 0, &materialPoolMapped) != VK_SUCCESS) throw std::runtime_error("Failed to map material pool!");
    memset(materialPoolMapped, 0, MATERIAL_POOL_SIZE);
    if (poolCount > 0) {
        memcpy(materialPoolMapped, gpuMaterials.data(), poolCount * sizeof(MaterialGPU));
    }
    vkUnmapMemory(device->getDevice(), materialPoolMemory);

    // MATERIAL SSBO
    materialBufferSize = std::max<size_t>(overflowCount, 1) * sizeof(MaterialGPU);
    createBuffer(materialBufferSize, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, materialBuffer, materialBufferMemory);
    void* materialMapped = nullptr;
    if (vkMapMemory(device->getDevice(), materialBufferMemory, 0, materialBufferSize, 0, &materialMapped) != VK_SUCCESS) throw std::runtime_error("Failed to map material overflow buffer!");
    if (overflowCount > 0) {
        memcpy(materialMapped, gpuMaterials.data() + poolCount, overflowCount * sizeof(MaterialGPU));
    }
    else {
        memset(materialMapped, 0, materialBufferSize);
    }
    vkUnmapMemory(device->getDevice(), materialBufferMemory);

    std::cout << "Material UBO: " << poolCount << " / " << materialPoolCapacity << " materials | " << MATERIAL_POOL_SIZE << " bytes\n";
    std::cout << "Material SSBO: " << overflowCount << " overflow materials | " << materialBufferSize << " bytes\n";

    // SPECTRAL UBO
    createBuffer(SPECTRAL_POOL_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, spectralPoolBuffer, spectralPoolMemory);
    void* poolMapped = nullptr;
    if (vkMapMemory(device->getDevice(), spectralPoolMemory, 0, SPECTRAL_POOL_SIZE, 0, &poolMapped) != VK_SUCCESS) throw std::runtime_error("Failed to map spectral pool!");
    memset(poolMapped, 0, SPECTRAL_POOL_SIZE);
    if (!spectralPool.empty()) {
        memcpy(poolMapped, spectralPool.data(), spectralPool.size() * sizeof(SpectralSampleGPU));
    }
    vkUnmapMemory(device->getDevice(), spectralPoolMemory);
    std::cout << "Spectral UBO: " << spectralPool.size() << " / " << MAX_SPECTRAL_SAMPLES << " samples\n";

    // SPECTRAL SSBO
    size_t spectralOverflowCount = spectralWeights.size();
    if (spectralWeights.empty()) {
        spectralWeights.push_back({glm::vec4(0.0f), glm::vec4(0.0f)});
    }
    spectralBufferSize = sizeof(SpectralSampleGPU) * spectralWeights.size();
    createBuffer(spectralBufferSize, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, spectralBuffer, spectralBufferMemory);
    void* spectralMapped = nullptr;
    if (vkMapMemory(device->getDevice(), spectralBufferMemory, 0, spectralBufferSize, 0, &spectralMapped) != VK_SUCCESS) throw std::runtime_error("Failed to map spectral buffer!");
    memcpy(spectralMapped, spectralWeights.data(), spectralBufferSize);
    vkUnmapMemory(device->getDevice(), spectralBufferMemory);
    std::cout << "Spectral SSBO: " << spectralOverflowCount << " overflow samples | " << spectralBufferSize << " bytes\n";

}

void Application::destroyMaterialBuffer() {
    // Material Buffer Destruction
    vkDestroyBuffer(device->getDevice(), materialBuffer, nullptr);
    vkFreeMemory(device->getDevice(), materialBufferMemory, nullptr);
    materialBuffer = VK_NULL_HANDLE;
    materialBufferMemory = VK_NULL_HANDLE;
    materialBufferSize = 0;

    // Material Pool UBO Destruction
    vkDestroyBuffer(device->getDevice(), materialPoolBuffer, nullptr);
    vkFreeMemory(device->getDevice(), materialPoolMemory, nullptr);
    materialPoolBuffer = VK_NULL_HANDLE;
    materialPoolMemory = VK_NULL_HANDLE;

    // Spectral Buffer Destruction
    vkDestroyBuffer(device->getDevice(), spectralBuffer, nullptr);
    vkFreeMemory(device->getDevice(), spectralBufferMemory, nullptr);
    spectralBuffer = VK_NULL_HANDLE;
    spectralBufferMemory = VK_NULL_HANDLE;
    spectralBufferSize = 0;

    // Spectral Pool UBO Destruction
    vkDestroyBuffer(device->getDevice(), spectralPoolBuffer, nullptr);
    vkFreeMemory(device->getDevice(), spectralPoolMemory, nullptr);
    spectralPoolBuffer = VK_NULL_HANDLE;
    spectralPoolMemory = VK_NULL_HANDLE;
}

// ================================================
// MATMAPS
// ================================================

MatMapID Application::createMatMap(const MatMapProperties& properties) {
    if (matMapBuffer != VK_NULL_HANDLE) throw std::runtime_error("Cannot register MatMaps while the renderer is running!");
    if (properties.baseMaterial >= materials.size() || properties.patchMaterial >= materials.size()) throw std::runtime_error("MatMap references an invalid material!");
    MatMapID id{static_cast<uint32_t>(matMaps.size())};
    switch (properties.type) {
        case MatMapType::Cow: {
            const auto& cow = properties.cow;

            if (!std::isfinite(cow.frequency) || cow.frequency <= 0.0f) throw std::runtime_error("Invalid cow frequency!");
            if (!std::isfinite(cow.threshold) || cow.threshold < 0.0f || cow.threshold > 1.0f) throw std::runtime_error("Invalid cow threshold!");
            if (!std::isfinite(cow.irregularity) || cow.irregularity < 0.0f || cow.irregularity > 1.0f) throw std::runtime_error("Invalid cow irregularity!");
            if (!std::isfinite(cow.speed)) throw std::runtime_error("Invalid cow animation speed!");

            break;
        }

        case MatMapType::Ladybug: {
            const auto& ladybug = properties.ladybug;

            if (!std::isfinite(ladybug.frequency) || ladybug.frequency <= 0.0f) throw std::runtime_error("Invalid ladybug frequency!");
            if (!std::isfinite(ladybug.radius) || ladybug.radius <= 0.0f || ladybug.radius > 0.35f) throw std::runtime_error("Invalid ladybug radius!");
            if (!std::isfinite(ladybug.jitter) || ladybug.jitter < 0.0f || ladybug.jitter > 0.1f) throw std::runtime_error("Invalid ladybug jitter!");
            if (!std::isfinite(ladybug.speed)) throw std::runtime_error("Invalid ladybug animation speed!");

            break;
        }

        case MatMapType::Marble: {
            const auto& marble = properties.marble;

            if (!std::isfinite(marble.frequency) || marble.frequency <= 0.0f) throw std::runtime_error("Invalid marble frequency!");
            if (!std::isfinite(marble.veinWidth) || marble.veinWidth <= 0.0f || marble.veinWidth >= 1.0f) throw std::runtime_error("Invalid marble vein width!");
            if (!std::isfinite(marble.turbulence) || marble.turbulence < 0.0f) throw std::runtime_error("Invalid marble turbulence!");
            if (!std::isfinite(marble.speed)) throw std::runtime_error("Invalid marble animation speed!");

            break;
        }

        default:
            throw std::runtime_error("Invalid MatMap type!");
    }
    if (!std::isfinite(properties.boundaryBlendWidth) || properties.boundaryBlendWidth < 0.0f) throw std::runtime_error("Invalid MatMap boundary blend width!");
    const auto& emboss = properties.emboss;
    if (!std::isfinite(emboss.e_f)) throw std::runtime_error("Invalid emboss field coefficient!");
    if (!std::isfinite(emboss.e_o)) throw std::runtime_error("Invalid emboss offset coefficient!");
    if (!std::isfinite(emboss.bevelWidth) || emboss.bevelWidth < 0.000001f) throw std::runtime_error("Invalid emboss bevel width!");
    if (!std::isfinite(properties.disturbanceBlendWidth) || properties.disturbanceBlendWidth < 0.000001f) throw std::runtime_error("Invalid disturbance blend width!");
    matMaps.push_back(properties);
    return id;
}

void Application::createMatMapBuffer() {
    gpuMatMaps.clear();
    gpuMatMaps.reserve(matMaps.size());
    for (const auto& map : matMaps) {
        MatMapGPU data{};
        data.info = glm::uvec4(static_cast<uint32_t>(map.type), map.baseMaterial, map.patchMaterial, 0u);
        switch (map.type) {
            case MatMapType::Cow:
                data.info.w = map.cow.seed;
                data.pattern = glm::vec4(map.cow.frequency, map.cow.threshold, map.cow.irregularity, map.cow.speed);
                break;

            case MatMapType::Ladybug:
                data.info.w = map.ladybug.seed;
                data.pattern = glm::vec4(map.ladybug.frequency, map.ladybug.radius, map.ladybug.jitter, map.ladybug.speed);
                break;

            case MatMapType::Marble:
                data.info.w = map.marble.seed;
                data.pattern = glm::vec4(map.marble.frequency, map.marble.veinWidth, map.marble.turbulence, map.marble.speed);
                break;

        }
        data.boundary = glm::vec4(map.boundaryBlendWidth, map.disturbanceBlendWidth, 0.0f, 0.0f);
        data.emboss = glm::vec4(map.emboss.enabled ? 1.0f : 0.0f, map.emboss.e_f, map.emboss.e_o, map.emboss.bevelWidth);
        gpuMatMaps.push_back(data);
    }
    size_t poolCount = std::min<size_t>(gpuMatMaps.size(), matMapPoolCapacity);
    size_t overflowCount = gpuMatMaps.size() - poolCount;

    // MATMAP UBO
    createBuffer(MATMAP_POOL_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, matMapPoolBuffer, matMapPoolMemory);
    void* poolMapped = nullptr;
    if (vkMapMemory(device->getDevice(), matMapPoolMemory, 0, MATMAP_POOL_SIZE, 0, &poolMapped) != VK_SUCCESS) throw std::runtime_error("Failed to map MatMap pool!");
    memset(poolMapped, 0, MATMAP_POOL_SIZE);
    if (poolCount > 0) {
        memcpy(poolMapped, gpuMatMaps.data(), poolCount * sizeof(MatMapGPU));
    }
    vkUnmapMemory(device->getDevice(), matMapPoolMemory);

    // MATMAP SSBO
    matMapBufferSize = std::max<size_t>(overflowCount, 1) * sizeof(MatMapGPU);
    createBuffer(matMapBufferSize, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, matMapBuffer, matMapBufferMemory);
    void* mapped = nullptr;
    if (vkMapMemory(device->getDevice(), matMapBufferMemory, 0, matMapBufferSize, 0, &mapped) != VK_SUCCESS) throw std::runtime_error("Failed to map MatMap overflow buffer!");
    if (overflowCount > 0) {
        memcpy(mapped, gpuMatMaps.data() + poolCount, overflowCount * sizeof(MatMapGPU));
    }
    else {
        memset(mapped, 0, matMapBufferSize);
    }
    vkUnmapMemory(device->getDevice(), matMapBufferMemory);
    std::cout << "MatMap UBO: " << poolCount << " / " << matMapPoolCapacity << " maps | " << MATMAP_POOL_SIZE << " bytes\n";
    std::cout << "MatMap SSBO: " << overflowCount << " overflow maps | " << matMapBufferSize << " bytes\n";
}

void Application::destroyMatMapBuffer() {
    vkDestroyBuffer(device->getDevice(), matMapBuffer, nullptr);
    vkFreeMemory(device->getDevice(), matMapBufferMemory, nullptr);
    matMapBuffer = VK_NULL_HANDLE;
    matMapBufferMemory = VK_NULL_HANDLE;
    matMapBufferSize = 0;

    // MatMap Pool Destruction
    vkDestroyBuffer(device->getDevice(), matMapPoolBuffer, nullptr);
    vkFreeMemory(device->getDevice(), matMapPoolMemory, nullptr);
    matMapPoolBuffer = VK_NULL_HANDLE;
    matMapPoolMemory = VK_NULL_HANDLE;
}

// ================================================
// CLEANUP
// ================================================

void Application::cleanup() {
    destroyBlurDescriptors();
    destroySceneTargets();
    presentationPipeline->DeletePipeline(device);
    delete presentationPipeline;
    presentationPipeline = nullptr;
    swapChain->cleanupSwapChain(device);
    destroyRenderFinishedSemaphores();
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        if(!headless) vkDestroySemaphore(device->getDevice(), imageAvailableSemaphores[i], nullptr);
        vkDestroyFence(device->getDevice(), inFlightFences[i], nullptr);
    }
    if (timestampQueryPool != VK_NULL_HANDLE) {
        vkDestroyQueryPool(device->getDevice(), timestampQueryPool, nullptr);
    }
    vkDestroyCommandPool(device->getDevice(), commandPool, nullptr);
    if (surfaceCacheEnabled) destroySurfaceCache();
    for (auto*& variant : materialVariants) {
        if (!variant) continue;
        variant->DeletePipeline(device);
        delete variant;
        variant = nullptr;
    }
    for (auto*& variant : deformedMaterialVariants) {
        if (!variant) continue;
        variant->DeletePipeline(device);
        delete variant;
        variant = nullptr;
    }
    if (textureVariant) {
        textureVariant->DeletePipeline(device);
        delete textureVariant;
        textureVariant = nullptr;
    }
    drawPipelines.clear();
    pipeline->DeletePipeline(device);
    vkDestroyRenderPass(device->getDevice(), sceneRenderPass, nullptr);
    vkDestroyRenderPass(device->getDevice(), sceneLoadRenderPass, nullptr);
    destroyUniformResources();
    destroyShaderProfileBuffers();
    destroyNoiseCache();
    destroyBlurTargets();
    destroyBlendedDisturbanceDescriptors();
    destroyBlendedDisturbancePipeline();
    destroyBlendedDisturbanceCache();
    destroyMaterialDisturbanceDescriptors();
    destroyMaterialDisturbancePipeline();
    destroyMaterialDisturbanceCache();
    destroyElementDisturbanceDescriptors();
    destroyElementDisturbancePipeline();
    destroyElementDisturbanceCache();
    destroyFilmThicknessDescriptors();
    destroyFilmThicknessPipeline();
    destroyFilmThicknessCache();
    destroyFieldDescriptors();
    destroyFieldPipeline();
    destroyFieldCache();
    destroyMatMapLattice();
    destroyRippleDescriptors();
    destroyRipplePipeline();
    destroyRippleCache();
    destroyBlurPipeline();
    destroyTexture(backgroundTexture);
    destroyTexture(environmentTexture);
    destroyTexture(irradianceTexture);
    destroyTexture(fibreTexture);
    destroyElementBuffers();
    destroyThinFilmPipeline();
    destroyThinFilmCache();
    if (embossTexture.image != VK_NULL_HANDLE) {
        destroyEmbossPipeline();
        destroyEmbossCache();
    }

    if (refractionTexture.image != VK_NULL_HANDLE) {
        destroyRefractionPipeline();
        destroyRefractionCache();
    }
    destroyMetalPipeline();
    destroyMetalCache();
    if (shapeTexture.image != VK_NULL_HANDLE) {
        destroyShapePipeline();
        destroyShapeCache();
    }

    if (spatialShapeTexture.image != VK_NULL_HANDLE) {
        destroySpatialShapePipeline();
        destroySpatialShapeCache();
    }

    if (surfaceCoordinateTexture.image != VK_NULL_HANDLE) {
        destroySurfaceCoordinateCache();
        destroySurfaceCoordinatePipeline();
    }

    destroyMaterialBuffer();
    destroyMatMapBuffer();
    delete pipeline;
    vkDestroyRenderPass(device->getDevice(), swapChain->getRenderPass(), nullptr);
    delete device;
    if (surface != VK_NULL_HANDLE) vkDestroySurfaceKHR(instance->getInstance(), surface, nullptr);
    delete swapChain;
    delete instance;
    delete window;
}
