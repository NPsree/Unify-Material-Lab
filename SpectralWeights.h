#pragma once

struct alignas(16) SpectralSampleGPU {
    glm::vec4 weight;
    glm::vec4 optics;
};

static_assert(sizeof(SpectralSampleGPU) == 32);
static_assert(offsetof(SpectralSampleGPU, optics) == 16);

inline constexpr uint32_t MAX_SPECTRAL_SAMPLES = 2048;
inline constexpr size_t SPECTRAL_POOL_SIZE = MAX_SPECTRAL_SAMPLES * sizeof(SpectralSampleGPU);

inline float asymmetricGaussian(float lambda, float centre, float left, float right) {
    float t = (lambda - centre) * (lambda < centre ? left : right);
    return std::exp(-0.5f * t * t);
}

inline glm::vec3 wavelengthToXYZ(float lambda) {
    float X = 0.362f * asymmetricGaussian(lambda, 442.0f, 0.0624f, 0.0374f) + 1.056f * asymmetricGaussian(lambda, 599.8f, 0.0264f, 0.0323f) - 0.065f * asymmetricGaussian(lambda, 501.1f, 0.0490f, 0.0382f);

    float Y = 0.821f * asymmetricGaussian(lambda, 568.8f, 0.0213f, 0.0247f) + 0.286f * asymmetricGaussian(lambda, 530.9f, 0.0613f, 0.0322f);

    float Z = 1.217f * asymmetricGaussian(lambda, 437.0f, 0.0845f, 0.0278f) + 0.681f * asymmetricGaussian(lambda, 459.0f, 0.0385f, 0.0725f);

    return glm::vec3(X, Y, Z);
}

inline glm::vec3 xyzToLinearRGB(glm::vec3 xyz) {
    return glm::vec3(
        glm::dot(xyz, glm::vec3(3.2406f, -1.5372f, -0.4986f)),
        glm::dot(xyz, glm::vec3(-0.9689f, 1.8758f, 0.0415f)),
        glm::dot(xyz, glm::vec3(0.0557f, -0.2040f, 1.0570f))
    );
}

inline float illuminantD65(float lambda) {
    constexpr float values[40] = {
        50.0f, 54.6f, 82.8f, 91.5f, 93.4f, 86.7f, 104.9f, 117.0f,
        117.8f, 114.9f, 115.9f, 108.8f, 109.4f, 107.8f, 104.8f, 107.7f,
        104.4f, 104.0f, 100.0f, 96.3f, 95.8f, 88.7f, 90.0f, 89.6f,
        87.7f, 83.3f, 83.7f, 80.0f, 80.2f, 82.3f, 78.3f, 69.7f,
        71.6f, 74.3f, 61.6f, 69.9f, 75.1f, 63.6f, 46.4f, 66.8f
    };

    float index = std::clamp((lambda - 380.0f) / 10.0f, 0.0f, 39.0f);

    int lower = static_cast<int>(std::floor(index));
    int upper = std::min(lower + 1, 39);

    return std::lerp(values[lower], values[upper], index - float(lower));
}

inline std::vector<glm::vec4> computeSpectralWeights(int samples) {
    samples = std::max(samples, 2);

    std::vector<glm::vec4> weights;
    weights.reserve(samples);

    float stepSize = (770.0f - 380.0f) / float(samples - 1);

    glm::vec3 whiteSum(0.0f);

    for (int i = 0; i < samples; i++) {
        float lambda = 380.0f + float(i) * stepSize;
        float integrationWeight = (i == 0 || i == samples - 1) ? 0.5f : 1.0f;

        glm::vec3 weight = wavelengthToXYZ(lambda) * illuminantD65(lambda) * integrationWeight;

        whiteSum += weight;

        weights.emplace_back(xyzToLinearRGB(weight), lambda);
    }

    glm::vec3 white = glm::max(xyzToLinearRGB(whiteSum), glm::vec3(0.000001f));

    for (auto& weight : weights) {
        weight = glm::vec4(glm::vec3(weight) / white, weight.w);
    }

    return weights;
}

inline glm::vec3 wavelengthToRGB(float nm) {
    if (nm < 380.0f || nm > 750.0f) return glm::vec3(0.0f);
    if (nm < 440.0f) return glm::vec3((440.0f - nm) / 60.0f, 0.0f, 1.0f);
    if (nm < 490.0f) return glm::vec3(0.0f, (nm - 440.0f) / 50.0f, 1.0f);
    if (nm < 510.0f) return glm::vec3(0.0f, 1.0f, (510.0f - nm) / 20.0f);
    if (nm < 580.0f) return glm::vec3((nm - 510.0f) / 70.0f, 1.0f, 0.0f);
    if (nm < 645.0f) return glm::vec3(1.0f, (645.0f - nm) / 65.0f, 0.0f);

    return glm::vec3(1.0f, 0.0f, 0.0f);
}

inline std::vector<SpectralSampleGPU> computeGlassSpectralSamples(int samples, float mu, float dispersion, glm::vec4 tintParams) {
    samples = std::max(samples, 2);

    std::vector<SpectralSampleGPU> result;
    result.reserve(samples);

    float stepSize = (750.0f - 380.0f) / float(samples - 1);
    glm::vec3 tint = glm::clamp(glm::vec3(tintParams), glm::vec3(0.0f), glm::vec3(1.0f));
    float strength = std::max(tintParams.w, 0.0f);

    glm::vec3 weightSum(0.0f);

    auto interpolationParameter = [&](double lambda) {
        double index = double(mu) + double(dispersion) * 1000000.0 / (lambda * lambda);
        return std::sqrt(std::max(index * index - 1.0, 0.0));
    };

    const double x0 = interpolationParameter(380.0);
    const double xr = interpolationParameter(565.0);
    const double x2 = interpolationParameter(750.0);

    const double denominator0 = (x0 - xr) * (x0 - x2);
    const double denominator2 = (x2 - xr) * (x2 - x0);

    for (int i = 0; i < samples; i++) {
        float lambda = 380.0f + float(i) * stepSize;
        glm::vec3 weight = wavelengthToRGB(lambda);

        float mu_a = mu + dispersion * 1000000.0f / (lambda * lambda);
        float eta = 1.0f / mu_a;

        float maskSum = std::max(glm::dot(weight, glm::vec3(1.0f)), 0.00001f);
        float absorption = strength * (1.0f - glm::dot(tint, weight) / maskSum);

        double x = interpolationParameter(lambda);

        float w0 = denominator0 != 0.0 ? float((x - xr) * (x - x2) / denominator0) : 0.0f;
        float w2 = denominator2 != 0.0 ? float((x - xr) * (x - x0) / denominator2) : 0.0f;

        result.push_back({glm::vec4(weight, lambda), glm::vec4(eta, absorption, w0, w2)});
        weightSum += weight;
    }

    glm::vec3 normalisation = glm::max(weightSum, glm::vec3(0.00001f));

    for (auto& sample : result) {
        sample.weight = glm::vec4(glm::vec3(sample.weight) / normalisation, sample.weight.w);
    }

    return result;
}

inline std::vector<SpectralSampleGPU> computeAdaptiveGlassSamples(int maximum, float mu, float dispersion, glm::vec4 tintParams) {
    constexpr int tiers[] = {1, 3, 6, 12, 18, 32, 64};

    maximum = std::clamp(maximum, 1, 64);

    auto reference = computeGlassSpectralSamples(64, mu, dispersion, tintParams);

    std::vector<SpectralSampleGPU> result;
    result.reserve(136);

    for (int tier : tiers) {
        int count = std::min(tier, maximum);

        for (int i = 0; i < count; i++) {
            int first = i * 64 / count;
            int last = (i + 1) * 64 / count;

            glm::vec3 weight(0.0f);
            glm::vec3 absorption(0.0f);

            float etaSum = 0.0f;
            float wavelengthSum = 0.0f;
            float totalWeight = 0.0f;

            for (int j = first; j < last; j++) {
                const auto& sample = reference[j];

                glm::vec3 rgb = glm::vec3(sample.weight);
                float contribution = rgb.x + rgb.y + rgb.z;

                weight += rgb;
                absorption += rgb * sample.optics.y;

                etaSum += sample.optics.x * contribution;
                wavelengthSum += sample.weight.w * contribution;
                totalWeight += contribution;
            }

            absorption /= glm::max(weight, glm::vec3(0.000001f));
            if (count == 64) absorption = glm::vec3(reference[i].optics.y);
            float denominator = std::max(totalWeight, 0.000001f);

            float eta = etaSum / denominator;
            float wavelength = wavelengthSum / denominator;

            result.push_back({
                glm::vec4(weight, wavelength),
                glm::vec4(eta, absorption)
            });
        }

        if (count == maximum) break;
    }

    return result;
}

inline glm::vec4 preintegrateGlassSamples(std::vector<SpectralSampleGPU>& samples) {
    const auto source = samples;

    auto fold = [&](int base, int count, int references) -> float {
        if (base + count > static_cast<int>(source.size())) return 0.0f;

        auto anchor = [&](int j) {
            return j * (count - 1) / (references - 1);
        };

        auto eta = [&](int i) {
            return source[base + i].optics.x;
        };

        for (int j = 0; j < references; j++) {
            int centre = anchor(j);
            int lower = anchor(std::max(j - 1, 0));
            int upper = anchor(std::min(j + 1, references - 1));

            glm::vec3 weight(0.0f);
            glm::vec3 absorption(0.0f);

            for (int i = lower; i <= upper; i++) {
                const auto& sample = source[base + i];

                float contribution = 1.0f;

                if (i != centre) {
                    int edge = i < centre ? lower : upper;
                    float span = eta(edge) - eta(centre);

                    if (std::abs(span) > 0.0000001f) {
                        contribution = (eta(edge) - eta(i)) / span;
                    }
                    else {
                        contribution = float(edge - i) / float(edge - centre);
                    }

                    contribution = std::clamp(contribution, 0.0f, 1.0f);
                }

                glm::vec3 rgb = glm::vec3(sample.weight) * contribution;

                weight += rgb;
                absorption += rgb * glm::vec3(sample.optics.y, sample.optics.z, sample.optics.w);
            }

            absorption /= glm::max(weight, glm::vec3(0.000001f));

            samples[base + j] = {
                glm::vec4(weight, source[base + centre].weight.w),
                glm::vec4(eta(centre), absorption)
            };
        }

        return static_cast<float>(references);
    };

    const bool twoRayTest = false;
    if (twoRayTest && source.size() == 136) {
        fold(72, 64, 2);
        for (int base : {1, 4, 10, 22, 40}) {
            samples[base] = samples[72];
            samples[base + 1] = samples[73];
        }
        return glm::vec4(2.0f);
    }

    glm::vec4 counts(0.0f);

    counts.x = fold(10, 12, 6);
    counts.y = fold(22, 18, 6);
    counts.z = fold(40, 32, 9);
    counts.w = fold(72, 64, 12);

    return counts;
}
