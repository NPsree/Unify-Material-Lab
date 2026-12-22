#pragma once

struct PreparedGeometry {
    glm::vec2 size;
    glm::vec2 panelSize;
    glm::vec2 exponents;
    glm::vec2 halfExtent;

    float lensScale;
    float thickness;
};

inline constexpr float GEOMETRY_F = 1.67f;

inline PreparedGeometry prepareGeometry(const ElementGPU& E, glm::vec2 resolution) {
    PreparedGeometry G{};

    G.size = E.opened != 0u ? E.size * E.scale : E.size;
    G.panelSize = G.size * 0.5f * resolution;

    G.lensScale = std::sqrt(G.panelSize.x * G.panelSize.y / 150000.0f);
    G.thickness = E.geometryLens.x * G.lensScale;

    G.halfExtent = glm::max(G.panelSize * 0.5f - glm::vec2(E.geometryLens.z), glm::vec2(0.001f));

    float minimumExtent = std::min(G.halfExtent.x, G.halfExtent.y);
    float sharpness = 2.0f * E.geometryProfile.x;

    G.exponents = sharpness * G.halfExtent / minimumExtent;

    if (E.geometryProfile.y > 0.0f) G.exponents.x = E.geometryProfile.y;
    if (E.geometryProfile.z > 0.0f) G.exponents.y = E.geometryProfile.z;

    return G;
}
