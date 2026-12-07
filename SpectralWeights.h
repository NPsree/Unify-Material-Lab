#pragma once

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