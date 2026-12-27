#include "Common.h"

namespace {
    constexpr int LatticeSize = 16;
    constexpr int VertexSize = LatticeSize + 1;
    constexpr size_t CellFloatCount = LatticeSize * LatticeSize * 8;

    struct NoiseCacheHeader {
        int32_t z[2];
        uint32_t seed;
        uint32_t enabled;
    };

    static_assert(sizeof(NoiseCacheHeader) == 16);

    constexpr size_t CacheBytes = sizeof(NoiseCacheHeader) + 2 * CellFloatCount * sizeof(float);

    float latticeHash(int32_t x, int32_t y, int32_t z, uint32_t seed) {
        uint32_t h = (uint32_t(x) * 0x8da6b343u) ^ (uint32_t(y) * 0xd8163841u) ^ (uint32_t(z) * 0xcb1ab31fu) ^ seed;

        h ^= h >> 16;
        h *= 0x7feb352du;
        h ^= h >> 15;
        h *= 0x846ca68bu;
        h ^= h >> 16;

        return float(h >> 8) * (1.0f / 16777216.0f);
    }
}

void Application::createNoiseCache() {
#ifdef UNIFY_NOISE_CACHE
    noiseCacheBytes = CacheBytes;

    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        createBuffer(noiseCacheBytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, noiseCacheBuffers[i], noiseCacheMemory[i]);

        if (vkMapMemory(device->getDevice(), noiseCacheMemory[i], 0, noiseCacheBytes, 0, &noiseCacheMapped[i]) != VK_SUCCESS) {
            throw std::runtime_error("Failed to map noise cache!");
        }

        std::memset(noiseCacheMapped[i], 0, noiseCacheBytes);
    }

    std::cout << "Noise cache: " << MAX_FRAMES_IN_FLIGHT << " x " << noiseCacheBytes << " bytes\n";
#endif
}

void generateLattice(float* destination, int32_t origin, int32_t z, uint32_t seed) {
    float vertices[2][VertexSize][VertexSize];

    for (int k = 0; k < 2; k++) {
        for (int y = 0; y < VertexSize; y++) {
            for (int x = 0; x < VertexSize; x++) {
                vertices[k][y][x] = latticeHash(origin + x, origin + y, z + k, seed);
            }
        }
    }

    for (int y = 0; y < LatticeSize; y++) {
        for (int x = 0; x < LatticeSize; x++) {
            size_t index = (y * LatticeSize + x) * 8;

            destination[index + 0] = vertices[0][y][x];
            destination[index + 1] = vertices[0][y][x + 1];
            destination[index + 2] = vertices[0][y + 1][x];
            destination[index + 3] = vertices[0][y + 1][x + 1];

            destination[index + 4] = vertices[1][y][x];
            destination[index + 5] = vertices[1][y][x + 1];
            destination[index + 6] = vertices[1][y + 1][x];
            destination[index + 7] = vertices[1][y + 1][x + 1];
        }
    }
}

bool Application::prepareMarbleLattice(const DisturbanceParameters& params) {
    const uint32_t field = params.target.x;
    const uint32_t seed = params.target.z;

    const float times[] = {
        params.pattern.w,
        params.pattern.w * 1.3f + 13.0f
    };

    for (float t : times) {
        if (!std::isfinite(t) || std::abs(t) > 1e9f) return false;
    }

    std::array<float, 2 * 256 * 4> packed;

    for (int slot = 0; slot < 2; ++slot) {
        auto& pair = marblePairs.at(field)[slot];

        const int32_t z = static_cast<int32_t>(std::floor(times[slot]));

        if (!pair.valid || pair.z != z || pair.seed != seed) {
            generateLattice(pair.corners.data(), slot == 0 ? -8 : 5, z, seed);

            pair.z = z;
            pair.seed = seed;
            pair.valid = true;
        }

        const float f = times[slot] - float(z);
        const float u = f * f * (3.0f - 2.0f * f);

        for (int cell = 0; cell < 256; ++cell) {
            const float* v = pair.corners.data() + cell * 8;
            float* out = packed.data() + (slot * 256 + cell) * 4;

            for (int j = 0; j < 4; ++j) {
                out[j] = v[j] * (1.0f - u) + v[j + 4] * u;
            }
        }
    }

    auto* dst = static_cast<char*>(marbleMapped[currentFrame]) + field * marbleFieldBytes;
    std::memcpy(dst, packed.data(), marbleFieldBytes);
    return true;
}

void Application::updateNoiseCache() {
    if (noiseCacheBytes == 0) return;

    auto* mapped = static_cast<char*>(noiseCacheMapped[currentFrame]);

    auto disableCache = [&]() {
        NoiseCacheHeader disabled{};
        std::memcpy(mapped, &disabled, sizeof(disabled));
    };

    static const char* env = std::getenv("UNIFY_NOISE_CACHE");

    if ((env && std::strcmp(env, "0") == 0) || EM.count() == 0) {
        disableCache();
        return;
    }

    // Prototype: viewport only.

    const ElementGPU E = EM.gpuData(0);

    if (E.surfaceType != static_cast<uint32_t>(SurfaceType::MatMap) || E.surfaceID >= matMaps.size()) {
        disableCache();
        return;
    }

    const auto& map = matMaps[E.surfaceID];

    if (map.type != MatMapType::Marble || map.marble.turbulence <= 0.0f) {
        disableCache();
        return;
    }

    float zPrimary = frameUniforms.time * map.marble.speed;
    float zDetail = zPrimary * 1.3f + 13.0f;

    if (!std::isfinite(zPrimary) || !std::isfinite(zDetail) || std::abs(zPrimary) > 1e9f || std::abs(zDetail) > 1e9f) {
        disableCache();
        return;
    }

    NoiseCacheHeader next{};
    next.z[0] = static_cast<int32_t>(std::floor(zPrimary));
    next.z[1] = static_cast<int32_t>(std::floor(zDetail));
    next.seed = map.marble.seed;
    next.enabled = 1u;

    NoiseCacheHeader previous{};
    std::memcpy(&previous, mapped, sizeof(previous));

    for (uint32_t slot = 0; slot < 2; slot++) {
        if (previous.enabled && previous.seed == next.seed && previous.z[slot] == next.z[slot]) continue;

        int32_t origin = slot == 0 ? -8 : 5;

        std::array<float, CellFloatCount> data;

        generateLattice(data.data(), origin, next.z[slot], next.seed);

        std::memcpy(mapped + sizeof(NoiseCacheHeader) + slot * sizeof(data), data.data(), sizeof(data));
    }

    std::memcpy(mapped, &next, sizeof(next));
}

void Application::destroyNoiseCache() {
    if (noiseCacheBytes == 0) return;

    VkDevice logicalDevice = device->getDevice();

    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        vkUnmapMemory(logicalDevice, noiseCacheMemory[i]);
        vkDestroyBuffer(logicalDevice, noiseCacheBuffers[i], nullptr);
        vkFreeMemory(logicalDevice, noiseCacheMemory[i], nullptr);
    }

    noiseCacheBytes = 0;
}

void Application::createMatMapLattice() {
    const char* env = std::getenv("UNIFY_MATMAP_LATTICE");
    matMapLatticeMode = env ? static_cast<uint32_t>(std::min(std::strtoul(env, nullptr, 10), 2ul)) : 0u;
    matMapLatticeOffsets.assign(gpuMatMaps.size(), glm::uvec2(0u));
    std::cout << "MatMap animation lattice: "
              << (matMapLatticeMode == 2u ? "Baked" : matMapLatticeMode == 1u ? "Analytical loop" : "OFF")
              << '\n';

    if (matMapLatticeMode == 0u) return;

    constexpr int size = 32;
    constexpr uint32_t primaryPlanes = 8;
    constexpr uint32_t detailPlanes = 7;

    std::vector<glm::vec4> cells;
    std::map<std::array<uint32_t, 3>, uint32_t> banks;

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(device->getPhysicalDevice(), &properties);

    auto bake = [&](uint32_t seed, int origin, uint32_t planes) -> uint32_t {
        if (matMapLatticeMode != 2u) return 0u;
        std::array<uint32_t, 3> key = {seed, static_cast<uint32_t>(origin), planes};
        auto existing = banks.find(key);
        if (existing != banks.end()) return existing->second;
        uint64_t required = uint64_t(cells.size()) + uint64_t(planes) * size * size;

        if (required * sizeof(glm::vec4) > properties.limits.maxStorageBufferRange) {
            throw std::runtime_error("MatMap lattice exceeds storage buffer range!");
        }

        uint32_t offset = static_cast<uint32_t>(cells.size()) + 1u;
        banks.emplace(key, offset);
        for (uint32_t plane = 0; plane < planes; plane++) {
            int z = origin + static_cast<int>(plane);
            for (int y = 0; y < size; y++) {
                for (int x = 0; x < size; x++) {
                    int px = x - size / 2 + origin;
                    int py = y - size / 2 + origin;
                    cells.emplace_back(
                        latticeHash(px,     py,     z, seed),
                        latticeHash(px + 1, py,     z, seed),
                        latticeHash(px,     py + 1, z, seed),
                        latticeHash(px + 1, py + 1, z, seed)
                    );
                }
            }
        }
        return offset;
    };

    for (size_t i = 0; i < gpuMatMaps.size(); i++) {
        const MatMapGPU& map = gpuMatMaps[i];
        if (map.pattern.w == 0.0f) continue;
        uint32_t seed = map.info.w;
        switch (static_cast<MatMapType>(map.info.x)) {
            case MatMapType::Cow:
                matMapLatticeOffsets[i].x = bake(seed, 0, primaryPlanes);

                if (map.pattern.z > 0.0f) {
                    matMapLatticeOffsets[i].y = bake(seed ^ 0x9e3779b9u, 0, detailPlanes);
                }
                break;

            case MatMapType::Marble:
                if (map.pattern.z > 0.0f) {
                    matMapLatticeOffsets[i].x = bake(seed, 0, primaryPlanes);
                    matMapLatticeOffsets[i].y = bake(seed, 13, detailPlanes);
                }
                break;

            default:
                break;
        }
    }

    // A valid descriptor is still required for the analytical loop variant.
    if (cells.empty()) cells.emplace_back(0.0f);
    matMapLatticeBytes = cells.size() * sizeof(glm::vec4);
    createBuffer(matMapLatticeBytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, matMapLatticeBuffer, matMapLatticeMemory);
    void* mapped = nullptr;

    if (vkMapMemory(device->getDevice(), matMapLatticeMemory, 0, matMapLatticeBytes, 0, &mapped) != VK_SUCCESS) {
        throw std::runtime_error("Failed to map MatMap animation lattice!");
    }

    std::memcpy(mapped, cells.data(), matMapLatticeBytes);
    vkUnmapMemory(device->getDevice(), matMapLatticeMemory);

    std::cout << "MatMap lattice banks: " << banks.size() << '\n';
    std::cout << "MatMap lattice storage: " << double(matMapLatticeBytes) / 1024.0 << " KiB\n";
}

void Application::destroyMatMapLattice() {
    VkDevice logicalDevice = device->getDevice();

    if (matMapLatticeBuffer) vkDestroyBuffer(logicalDevice, matMapLatticeBuffer, nullptr);
    if (matMapLatticeMemory) vkFreeMemory(logicalDevice, matMapLatticeMemory, nullptr);

    matMapLatticeBuffer = VK_NULL_HANDLE;
    matMapLatticeMemory = VK_NULL_HANDLE;
    matMapLatticeBytes = 0;

    matMapLatticeOffsets.clear();
}
