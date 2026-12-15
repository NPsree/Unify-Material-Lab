#include "Common.h"

void Application::createShaderProfileBuffers() {
    #ifdef UNIFY_SHADER_PROFILE
        shaderProfileBytes = std::max<size_t>(EM.count(), 1) * 32 * 32 * 24 * sizeof(uint32_t);

        shaderProfileTotals.resize(EM.count() * 12, 0);
        shaderProfileCounts.resize(EM.count() * 12, 0);

        for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
            createBuffer(shaderProfileBytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, shaderProfileBuffers[i], shaderProfileMemory[i]);

            if (vkMapMemory(device->getDevice(), shaderProfileMemory[i], 0, shaderProfileBytes, 0, &shaderProfileMapped[i]) != VK_SUCCESS) {
                throw std::runtime_error("Failed to map shader profiling buffer!");
            }

            std::memset(shaderProfileMapped[i], 0, shaderProfileBytes);
        }

        std::cout << "Shader profile buffers: " << MAX_FRAMES_IN_FLIGHT << " x " << shaderProfileBytes << " bytes\n";
    #endif
}

void Application::readShaderProfile(uint32_t frameIndex) {
    if (shaderProfileBytes == 0) return;

    const auto* data = static_cast<const uint32_t*>(shaderProfileMapped[frameIndex]);

    for (uint32_t element = 0; element < shaderProfileTotals.size() / 12; element++) {
        for (uint32_t slot = 0; slot < 32 * 32; slot++) {
            for (uint32_t stage = 0; stage < 12; stage++) {
                uint32_t offset = (element * 32 * 32 + slot) * 24 + stage * 2;

                uint32_t ticks = data[offset];
                uint32_t calls = data[offset + 1];

                if (calls == 0u) continue;

                shaderProfileTotals[element * 12 + stage] += ticks;
                shaderProfileCounts[element * 12 + stage] += calls;
            }
        }
    }

    std::memset(shaderProfileMapped[frameIndex], 0, shaderProfileBytes);
}

void Application::printShaderProfile() {
    if (shaderProfileBytes == 0) return;

    #ifdef UNIFY_PROFILE_NOISE

    static constexpr const char* names[12] = {
        "Value noise",
        "Value noise hashing (8 corners)",
        "Value noise interpolation",
        "Gradient noise",
        "Gradient hash",
        "Marble wave",
        "Cow field",
        "Unused",
        "Unused",
        "Unused",
        "Unused",
        "Unused"
    };

    #else

    static constexpr const char* names[12] = {
        "MatMap resolution",
        "Coverage and emboss",
        "Ripple",
        "Element disturbance",
        "Material disturbance",
        "Field and height",
        "Surface calculations",
        "Material shading",
        "Glass reference refraction",
        "Glass spectral refraction",
        "Iridescent refraction",
        "Backdrop sampling"
    };

    #endif

    std::cout << "\n========== SHADER PROFILE ==========\n";

    for (uint32_t element = 0; element < shaderProfileTotals.size() / 12; element++) {
        std::cout << "\nElement " << element << '\n';

        for (uint32_t stage = 0; stage < 12; stage++) {
            uint32_t index = element * 12 + stage;

            uint64_t count = shaderProfileCounts[index];

            if (count == 0) continue;

            #if defined(UNIFY_PROFILE_NOISE) && defined(UNIFY_NOISE_CACHE)
                if (stage == 7) {
                    double hitRate = 100.0 * static_cast<double>(shaderProfileTotals[index]) / count;
                    std::cout << "Cache hit rate: " << hitRate << "% | Lookups: " << count << '\n';
                    continue;
                }
            #endif

            double average = static_cast<double>(shaderProfileTotals[index]) / count;

            std::cout << names[stage] << ": " << average << " ticks/call | Calls: " << count << '\n';
        }
    }

    std::cout << "====================================\n";
}

void Application::destroyShaderProfileBuffers() {
    if (shaderProfileBytes == 0) return;

    VkDevice logicalDevice = device->getDevice();

    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        vkUnmapMemory(logicalDevice, shaderProfileMemory[i]);
        vkDestroyBuffer(logicalDevice, shaderProfileBuffers[i], nullptr);
        vkFreeMemory(logicalDevice, shaderProfileMemory[i], nullptr);
    }

    shaderProfileBytes = 0;
}