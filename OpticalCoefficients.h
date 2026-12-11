#pragma once

inline void computeMetalCoefficients(const MetalProperties& metal, glm::vec4& A, glm::vec4& B) {
    constexpr std::array<float, 3> wavelengths = {610.0f, 550.0f, 460.0f};

    A = glm::vec4(0.0f);
    B = glm::vec4(0.0f);

    for (size_t i = 0; i < wavelengths.size(); i++) {
        float lambda = wavelengths[i];

        float mu_a = std::max(metal.refractiveIndex + metal.dispersion * 1000000.0f * (1.0f / (lambda * lambda) - 1.0f / (550.0f * 550.0f)), 0.001f);

        float F0 = std::clamp(metal.reflectance[i], 0.0f, 0.9999f);

        float p = mu_a + 1.0f;
        float k = std::sqrt(std::max(4.0f * mu_a / (1.0f - F0) - p * p, 0.0f));

        float mu2 = mu_a * mu_a;
        float k2 = k * k;

        A[i] = mu2 - k2;
        B[i] = 4.0f * mu2 * k2;

        if (mu_a == 1.0f && k == 0.0f) B[i] = -1.0f;
    }
}

inline glm::vec4 computeThinFilmCoefficients(const IridescentProperties& ir) {
    constexpr float FOUR_PI = 12.56637061436f;

    float invFilmMu2 = 1.0f / (ir.filmMu * ir.filmMu);
    float invSubstrateMu2 = 1.0f / (ir.substrateMu * ir.substrateMu);

    float eta = 1.0f / ir.substrateMu;
    float phaseCoefficient = FOUR_PI * ir.filmMu;

    return glm::vec4(invFilmMu2, invSubstrateMu2, eta, phaseCoefficient);
}

inline float computeGlassFresnel(const GlassProperties& glass) {
    float F0 = (glass.refractiveIndex - 1.0f) / (glass.refractiveIndex + 1.0f);
    return F0 * F0;
}