#pragma once

// #include "Element.h"
// #include <vector>

class ElementManager {
public:
    void addElement(Element E);
    int checkLocation(float x, float y);
    void setHover(int i);
    void click(int i);
    size_t count() const {return Elements.size();}
    ElementGPU gpuData(size_t i) const;
    bool press(float x, float y, float now);
    void moveRipple(float x, float y);
    void release(int hit, float now);
    void benchmarkRipple(uint32_t index, glm::vec2 uv, float now);
    void updateViewportWobble(float time, glm::vec2 resolution);
    void bringToFront(uint32_t index);
    const std::vector<uint32_t>& getDrawOrder() const { return drawOrder; }

private:
    std::vector<Element> Elements;
    int ElementHover = -1;
    int ElementOpen = -1;
    int pressedElement = -1;
    uint32_t pressedRipple = 0;
    std::vector<uint32_t> drawOrder;
};