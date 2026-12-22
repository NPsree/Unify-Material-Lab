#include "Common.h"

Element::Element(std::string NAME, float X1, float Y1, float X2, float Y2, float R, float G, float B, glm::vec2 Scale) {
    Name = NAME;
    top_left = {X1, Y1};
    bottom_right = {X2, Y2};
    colour = {R, G, B};
    scale = Scale;
    ripples.fill(glm::vec4(0.0f, 0.0f, -1.0f, -1.0f));
}

bool Element::checkLocation(float x, float y, bool opened) const {
    glm::vec2 point = {x, y};
    glm::vec2 end = top_left + getSize(opened);
    return glm::all(glm::greaterThan(point, top_left)) && glm::all(glm::lessThan(point, end));
}

void Element::move(float x, float y) {
    glm::vec2 delta = {x, y};
    top_left += delta;
    bottom_right += delta;
}

ElementGPU Element::gpuData(bool hovered, bool opened) const {
    ElementGPU data{};
    data.position = top_left;
    data.size = bottom_right - top_left;
    data.colour = glm::vec4(colour, 1.0f);
    data.scale = scale;
    data.hovered = static_cast<uint32_t>(hovered);
    data.opened = static_cast<uint32_t>(opened);
    data.ripples = ripples;
    data.geometryLens = glm::vec4(geometry.thickness, geometry.heightExponent, geometry.edgeInset, geometry.edgeBlendWidth);
    data.geometryProfile = glm::vec4(float(geometry.edgeSharpness), geometry.exponentX, geometry.exponentY, geometry.curvature);
    data.surfaceID = surfaceID;
    data.surfaceType = static_cast<uint32_t>(surfaceType);
    
    // RIPPLE PARAMETERS
    const auto& r = rippleProperties;
    data.rippleStrength = glm::vec4(r.amplitude, r.amp_w, r.amp_d, float(r.n_r));
    data.rippleSpatial = glm::vec4(r.v_wave, r.rate_exp, r.c_w, r.c_d);
    data.rippleDamping = glm::vec4(r.d_w, r.d_d, r.c_o, r.c_f);
    data.rippleTiming = glm::vec4(r.timeScale, r.t_m, r.t_e, r.enabled ? 1.0f : 0.0f);
    data.rippleEnvelope = glm::vec4(r.onsetRate, r.chargeRate, 0.0f, 0.0f);
    
    // DISTURBANCE PARAMETERS
    data.disturbance = packDisturbance(disturbanceProperties);
    return data;
    
}

uint32_t Element::beginRipple(float x, float y, float now, bool opened) {
    static const uint32_t rippleLimit = []() -> uint32_t {
        const char* env = std::getenv("UNIFY_RIPPLE_LIMIT");
        return env ? static_cast<uint32_t>(std::clamp(std::strtoul(env, nullptr, 10), 1ul, 10ul)) : 10u;
    }();
    uint32_t index = nextRipple;
    ripples[index] = glm::vec4(getUV(x, y, opened), now, -1.0f);
    nextRipple     = (nextRipple + 1) % rippleLimit;
    return index;
}

void Element::moveRipple(uint32_t index, float x, float y, bool opened) {
    glm::vec2 uv     = getUV(x, y, opened);
    ripples[index].x = uv.x;
    ripples[index].y = uv.y;
}

void Element::endRipple(uint32_t index, float now) {
    ripples[index].w = now;
}

glm::vec2 Element::getSize(bool opened) const {
    return (bottom_right - top_left) * (opened ? scale : glm::vec2(1.0f));
}

glm::vec2 Element::getUV(float x, float y, bool opened) const {
    return (glm::vec2(x, y) - top_left) / getSize(opened);
}

void Element::setGeometry(const GeometryProperties& properties) {
    if (!std::isfinite(properties.edgeSharpness) || properties.edgeSharpness <= 0.5f)
        throw std::invalid_argument("Edge sharpness must exceed 0.5!");
    float automatic = 2.0f * properties.edgeSharpness;

    float nx = properties.exponentX == 0.0f ? automatic : properties.exponentX;
    float ny = properties.exponentY == 0.0f ? automatic : properties.exponentY;

    if (!std::isfinite(nx) || !std::isfinite(ny) || nx <= 1.0f || ny <= 1.0f)
        throw std::invalid_argument("Shape exponents must exceed one!");

    if (!std::isfinite(properties.curvature) || properties.curvature * std::min(nx, ny) <= 1.0f)
        throw std::invalid_argument("Curvature produces a non-differentiable surface centre!");

    geometry = properties;
}

void Element::setRipple(const RippleProperties& properties) {
    rippleProperties = properties;
}

void Element::setMaterial(MaterialID id) {
    surfaceType = SurfaceType::Material;
    surfaceID = id;
}

void Element::setMatMap(MatMapID id) {
    surfaceType = SurfaceType::MatMap;
    surfaceID = id.value;
}

void Element::setBounds(glm::vec2 centre, glm::vec2 size) {
    top_left = centre - size * 0.5f;
    bottom_right = centre + size * 0.5f;
}

std::optional<MaterialID> Element::getMaterial() const {
    if (surfaceType != SurfaceType::Material) return std::nullopt;
    return surfaceID;
}

std::optional<MatMapID> Element::getMatMap() const {
    if (surfaceType != SurfaceType::MatMap) return std::nullopt;
    return MatMapID{surfaceID};
}

void Element::setDisturbance(const DisturbanceProperties& properties) {
    validateDisturbance(properties);
    disturbanceProperties = properties;
}
