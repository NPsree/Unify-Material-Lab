#pragma once

// #include "ElementGPU.h"
// #include <string>

class Element {
public:
    Element(std::string NAME, float X1, float Y1, float X2, float Y2, float R, float G, float B, glm::vec2 Scale);
    std::string getName() const {return Name;}
    bool checkLocation(float x, float y, bool opened = false) const;
    void move(float x, float y);
    ElementGPU gpuData(bool hovered, bool opened) const;
    uint32_t beginRipple(float x, float y, float now, bool opened);
    void moveRipple(uint32_t index, float x, float y, bool opened);
    void endRipple(uint32_t index, float now);
    glm::vec2 getSize(bool opened) const;
    glm::vec2 getUV(float x, float y, bool opened) const;
    void setGeometry(const GeometryProperties& properties);
    const GeometryProperties& getGeometry() const {return geometry;}
    void setMaterial(MaterialID id);
    void setMatMap(MatMapID id);
    void setBounds(glm::vec2 centre, glm::vec2 size);
    std::optional<MaterialID> getMaterial() const;
    std::optional<MatMapID> getMatMap() const;
    void setRipple(const RippleProperties& properties);
    const RippleProperties& getRipple() const {return rippleProperties;}
    void setDisturbance(const DisturbanceProperties& properties);
    const DisturbanceProperties& getDisturbance() const {return disturbanceProperties;}

private:
    glm::vec2 top_left;
    glm::vec2 bottom_right;
    glm::vec2 scale = {1.0f, 1.0f};
    std::string Name;
    glm::vec3 colour;
    std::array<glm::vec4, 10> ripples;
    uint32_t nextRipple = 0;
    GeometryProperties geometry;
    SurfaceType surfaceType = SurfaceType::Material;
    uint32_t surfaceID = 0;
    RippleProperties rippleProperties;
    DisturbanceProperties disturbanceProperties;
};