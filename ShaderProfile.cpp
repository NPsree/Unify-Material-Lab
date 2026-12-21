#include "Common.h"

void Application::createShaderProfileBuffers() {
    #ifdef UNIFY_SHADER_PROFILE
        shaderProfileBytes = std::max<size_t>(EM.count(), 1) * 32 * 32 * 24 * sizeof(uint32_t);

        if (const char* value = std::getenv("UNIFY_VIS_LAYER")) {
            visLayer = std::atoi(value);
            if (visLayer < 0 || spectralBudget || std::getenv("UNIFY_FEATURE_TEST")) {
                throw std::runtime_error("Invalid visibility profiling configuration");
            }
            constexpr uint32_t maxTiles = 512 * 288;
            shaderProfileBytes = VkDeviceSize(EM.count()) * maxTiles * 8 * sizeof(uint32_t);
            VkPhysicalDeviceProperties properties{};
            vkGetPhysicalDeviceProperties(device->getPhysicalDevice(), &properties);
            if (shaderProfileBytes > properties.limits.maxStorageBufferRange) {
                throw std::runtime_error("Visibility buffer exceeds device limit");
            }
            std::cout << "Visibility analysis enabled | Layer " << visLayer << '\n';
        }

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
    if (visLayer >= 0) return;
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
    if (visLayer >= 0) return;
    if (shaderProfileBytes == 0) return;

    if (spectralBudget) {
        constexpr uint32_t budgets[7] = {1, 3, 6, 12, 18, 32, 64};

        std::array<uint64_t, 10> counts{};

        for (size_t element = 0; element < shaderProfileCounts.size() / 12; element++) {
            for (uint32_t i = 0; i < 10; i++) {
                counts[i] += shaderProfileCounts[element * 12 + i];
            }
        }

        uint64_t total = 0;

        for (uint32_t i = 0; i < 7; i++) {
            total += counts[i];
        }

        std::cout << "\n========== SPECTRAL BUDGET ==========\n";

        if (total == 0) {
            std::cout << "No glass evaluations recorded\n";
            return;
        }

        for (uint32_t i = 0; i < 7; i++) {
            double percentage = 100.0 * counts[i] / total;

            std::cout << budgets[i] << " samples | Evaluations: " << counts[i] << " | " << percentage << "%\n";
        }

        std::cout << "\nTotal glass evaluations: " << total << '\n';

        for (uint32_t maximum : {18u, 32u, 64u}) {
            double weighted = 0.0;

            for (uint32_t i = 0; i < 7; i++) {
                weighted += static_cast<double>(counts[i]) * std::min(budgets[i], maximum);
            }

            double average = weighted / total;
            double reduction = 100.0 * (1.0 - average / 18.0);

            std::cout << "Maximum " << maximum << " | Average samples: " << average << " | Reduction vs fixed 18: " << reduction << "%\n";
        }

        std::cout << "\nConfigured average samples: " << static_cast<double>(counts[7]) / total << '\n';
        std::cout << "Fixed spectral lookups: " << counts[8] << '\n';
        std::cout << "Configured spectral lookups: " << counts[9] << '\n';

        if (counts[8] != 0) {
            double reduction = 100.0 * (1.0 - static_cast<double>(counts[9]) / counts[8]);

            std::cout << "Estimated lookup reduction: " << reduction << "%\n";
        }

        std::cout << "=====================================\n";
        return;
    }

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
        "Emboss",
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

void Application::analyseVisibility(const uint32_t* data) {
    const int w = int(visSize.width);
    const int h = int(visSize.height);

    const int nx = (w + 7) / 8;
    const int ny = (h + 7) / 8;
    const int n = nx * ny;

    if (size_t(visLayer) >= visLayers.size()) {
        throw std::runtime_error("Invalid visibility layer");
    }

    std::vector<uint32_t> need(n, 1u);
    std::vector<uint32_t> optical(n);

    visHeat.assign(n, 0u);

    uint64_t all = 0;
    uint64_t hidden = 0;
    uint64_t calls = 0;
    uint64_t unused = 0;

    std::cout << "\n========== VISIBILITY ANALYSIS ==========\n";
    std::cout << "Resolution: " << w << " x " << h << '\n';
    std::cout << "Selected layer: " << visLayer << '\n';

    for (int k = int(visLayers.size()) - 1; k >= 0; --k) {
        std::fill(optical.begin(), optical.end(), 0u);

        uint64_t shaded = 0;
        uint64_t skip = 0;
        uint64_t reads = 0;
        uint64_t saved = 0;

        const auto& ids = visLayers[k].elements;

        for (auto it = ids.rbegin(); it != ids.rend(); ++it) {
            for (int i = 0; i < n; ++i) {
                const auto* a = data + 8 * (size_t(*it) * n + i);

                if (!a[0]) continue;

                shaded += a[0];
                reads += a[2];

                if (!need[i]) {
                    skip += a[0];
                    saved += a[2];
                    continue;
                }

                if (k == visLayer) visHeat[i] |= need[i];

                int x = (i % nx) * 8;
                int y = (i / nx) * 8;

                uint32_t pixels = uint32_t(std::min(8, w - x) * std::min(8, h - y));

                // Fully covered tile blocks direct visibility
                if (a[1] == pixels) need[i] = 0;

                if (!a[2]) continue;

                // Include bilinear filtering
                int l = int(~a[4]) - 1;
                int t = int(~a[5]) - 1;
                int r = int(a[6]) + 1;
                int b = int(a[7]) + 1;

                // Existing Dual Kawase footprint calculation
                auto halo = getBlurFootprint(a[3]);

                int x0 = std::max(0, l - int(halo.x)) / 8;
                int x1 = std::min(w - 1, r + int(halo.x)) / 8;
                int y0 = std::max(0, t - int(halo.y)) / 8;
                int y1 = std::min(h - 1, b + int(halo.y)) / 8;

                for (int v = y0; v <= y1; ++v) {
                    for (int u = x0; u <= x1; ++u) {
                        bool core = u * 8 <= r && u * 8 + 7 >= l && v * 8 <= b && v * 8 + 7 >= t;

                        optical[v * nx + u] |= core ? 2u : 4u;
                    }
                }
            }
        }

        // All elements in this layer share the same captured backdrop
        for (int i = 0; i < n; ++i) {
            need[i] |= optical[i];
        }

        std::cout << "\nLayer " << k << '\n';
        std::cout << "Shaded fragments: " << shaded << '\n';
        std::cout << "Skippable fragments: " << skip << '\n';
        std::cout << "Skippable percentage: " << (shaded ? 100.0 * skip / shaded : 0.0) << "%\n";
        std::cout << "Backdrop lookups: " << reads << '\n';
        std::cout << "Skippable lookups: " << saved << '\n';

        all += shaded;
        hidden += skip;
        calls += reads;
        unused += saved;
    }

    std::cout << "\nTotal shaded fragments: " << all << '\n';
    std::cout << "Total skippable fragments: " << hidden << '\n';
    std::cout << "Potential fragment reduction: " << (all ? 100.0 * hidden / all : 0.0) << "%\n";

    std::cout << "\nTotal backdrop lookups: " << calls << '\n';
    std::cout << "Total skippable lookups: " << unused << '\n';
    std::cout << "Potential lookup reduction: " << (calls ? 100.0 * unused / calls : 0.0) << "%\n";

    std::cout << "=========================================\n";
}

void Application::replayVisibility(int s, bool includeOverlay, bool expandBlur) {
    const int w = int(visSize.width);
    const int h = int(visSize.height);

    const int nx = (w + s - 1) / s;
    const int ny = (h + s - 1) / s;
    const int n = nx * ny;

    const int stride = nx + 1;

    const size_t words = 4 + 4 * n + w * h;

    if (words * sizeof(uint32_t) > shaderProfileBytes) {
        throw std::runtime_error("Visibility buffer too small");
    }

    std::vector<uint32_t> need(n, 1u);
    std::vector<int> diff(stride * (ny + 1));

    std::array<glm::vec2, 5> halo{};

    for (int q = 0; q < 5; ++q) {
        halo[q] = expandBlur ? getBlurFootprint(q) : glm::vec2(0.0f);
    }

    uint64_t overlayFragments = 0;
    uint64_t all = 0;
    uint64_t hidden = 0;
    uint64_t calls = 0;
    uint64_t unused = 0;

    std::cout << "\n========== DEPENDENCY REPLAY ==========\n";
    char test = includeOverlay ? (expandBlur ? 'A' : 'B') : (expandBlur ? 'C' : 'D');
    std::cout << "Test: " << test << '\n';
    std::cout << "Metallic overlay: " << (includeOverlay ? "ON" : "OFF") << '\n';
    std::cout << "Blur footprint: " << (expandBlur ? "ON" : "OFF") << '\n';
    std::cout << "Tile resolution: " << s << " x " << s << '\n';

    for (int k = int(visLayers.size()) - 1; k >= 0; --k) {
        std::fill(diff.begin(), diff.end(), 0);

        const auto& ids = visLayers[k].elements;

        uint64_t shaded = 0;
        uint64_t skip = 0;
        uint64_t reads = 0;
        uint64_t saved = 0;

        for (auto it = ids.rbegin(); it != ids.rend(); ++it) {
            if (!includeOverlay && *it == 8u) continue;
            visReplay = {*it, uint32_t(s), uint32_t(n), 0u};

            visReplay.insert(visReplay.end(), need.begin(), need.end());

            uint32_t slot = currentFrame;

            drawOffscreenFrame();

            if (vkDeviceWaitIdle(device->getDevice()) != VK_SUCCESS) {
                throw std::runtime_error("Replay failed");
            }

            auto* d = static_cast<const uint32_t*>(shaderProfileMapped[slot]);

            if (d[3]) {
                throw std::runtime_error("Invalid sample in visibility replay");
            }

            // Resolve direct visibility
            for (int i = 0; i < n; ++i) {
                auto* a = d + 4 + n + 3 * i;
                
                if (*it == 8u) {
                    if (a[2]) throw std::runtime_error("Overlay reads the backdrop");
                    overlayFragments += a[0];
                }

                shaded += a[0];
                reads += a[2];

                if (!need[i]) {
                    skip += a[0];
                    saved += a[2];
                }

                int x = i % nx * s;
                int y = i / nx * s;

                uint32_t pixels = uint32_t(std::min(s, w - x) * std::min(s, h - y));

                if (a[1] == pixels) need[i] = 0;
            }

            // Resolve individual backdrop dependencies
            const auto* hits = d + 4 + 4 * n;

            for (int p = 0; p < w * h; ++p) {
                if (!hits[p]) continue;

                int x = p % w;
                int y = p / w;

                for (int q = 0; q < 5; ++q) {
                    if (!(hits[p] & (1u << q))) continue;

                    int rx = 1 + int(halo[q].x);
                    int ry = 1 + int(halo[q].y);

                    int l = std::max(0, x - rx) / s;
                    int r = std::min(w - 1, x + rx) / s + 1;
                    int t = std::max(0, y - ry) / s;
                    int b = std::min(h - 1, y + ry) / s + 1;

                    ++diff[t * stride + l];
                    --diff[t * stride + r];
                    --diff[b * stride + l];
                    ++diff[b * stride + r];
                }
            }
        }

        // Reconstruct the union of all backdrop footprints
        for (int y = 0; y < ny; ++y) {
            int count = 0;

            for (int x = 0; x < nx; ++x) {
                int j = y * stride + x;

                if (y) diff[j] += diff[j - stride];

                count += diff[j];

                if (count > 0) need[y * nx + x] = 1;
            }
        }

        std::cout << "\nLayer " << k << '\n';
        std::cout << "Shaded fragments: " << shaded << '\n';
        std::cout << "Skippable fragments: " << skip << '\n';
        std::cout << "Skippable percentage: " << (shaded ? 100.0 * skip / shaded : 0.0) << "%\n";
        std::cout << "Backdrop lookups: " << reads << '\n';
        std::cout << "Skippable lookups: " << saved << '\n';

        all += shaded;
        hidden += skip;
        calls += reads;
        unused += saved;
    }

    visReplay.clear();

    const uint64_t common = all - overlayFragments;

    std::cout << "\nOverlay fragments: " << overlayFragments << '\n';
    std::cout << "Underlying fragments: " << common << '\n';
    std::cout << "Underlying skippable fragments: " << hidden << '\n';
    std::cout << "Underlying fragment reduction: " << (common ? 100.0 * hidden / common : 0.0) << "%\n";

    std::cout << "\nTotal shaded fragments: " << all << '\n';
    std::cout << "Total skippable fragments: " << hidden << '\n';
    std::cout << "Potential fragment reduction: " << (all ? 100.0 * hidden / all : 0.0) << "%\n";

    std::cout << "\nTotal backdrop lookups: " << calls << '\n';
    std::cout << "Total skippable lookups: " << unused << '\n';
    std::cout << "Potential lookup reduction: " << (calls ? 100.0 * unused / calls : 0.0) << "%\n";

    std::cout << "=======================================\n";
}
