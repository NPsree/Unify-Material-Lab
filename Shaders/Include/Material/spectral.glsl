const uint MAX_SPECTRAL_SAMPLES = 2048u;
layout(constant_id = 3) const uint GLASS_SPECTRAL_SAMPLES = 0u;
layout(constant_id = 17) const uint SPECTRAL_MODE = 0u;
layout(constant_id = 18) const uint SPECTRAL_MAXIMUM = 64u;
struct SpectralSampleGPU {
    vec4 weight;
    vec4 optics;
};

layout(std140, set = 0, binding = 16) uniform SpectralPool {
    SpectralSampleGPU samples[MAX_SPECTRAL_SAMPLES];
} spectralPool;

layout(std430, set = 0, binding = 10) readonly buffer SpectralBuffer {
    SpectralSampleGPU spectralWeights[];
};

SpectralSampleGPU loadSpectralSample(uint index) {
    if (index < MAX_SPECTRAL_SAMPLES) return spectralPool.samples[index];

    return spectralWeights[index - MAX_SPECTRAL_SAMPLES];
}