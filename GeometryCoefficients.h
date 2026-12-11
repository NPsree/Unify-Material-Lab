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

    float ar = G.panelSize.x / G.panelSize.y;

    G.exponents = 2.0f * E.geometryProfile.x * glm::vec2(ar >= 1.0f ? std::round(ar) : 1.0f, ar < 1.0f ? std::round(1.0f / ar) : 1.0f);

    if (E.geometryProfile.y > 0.0f) G.exponents.x = E.geometryProfile.y;
    if (E.geometryProfile.z > 0.0f) G.exponents.y = E.geometryProfile.z;

    G.halfExtent = glm::max(G.panelSize * 0.5f - glm::vec2(E.geometryLens.z), glm::vec2(0.001f));

    return G;
}