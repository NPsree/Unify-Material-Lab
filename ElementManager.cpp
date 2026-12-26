#include "Common.h"

void ElementManager::addElement(Element E) {
    drawOrder.push_back(static_cast<uint32_t>(Elements.size()));
    Elements.push_back(E);
    std::cout << E.getName() << '\n';
}

int ElementManager::checkLocation(float x, float y) {
    for (auto it = drawOrder.rbegin(); it != drawOrder.rend(); ++it) {
        int i = static_cast<int>(*it);
        if (Elements[i].checkLocation(x, y, i == ElementOpen)) {
            return i;
        }
    }
    return -1;
}

void ElementManager::setHover(int i) {
    if (i < -1 || i >= static_cast<int>(Elements.size())) return;
    ElementHover = i;
}

void ElementManager::click(int i) {
    if (i < 0 || i >= static_cast<int>(Elements.size())) return;
    ElementOpen = ElementOpen == i ? -1 : i;
}

ElementGPU ElementManager::gpuData(size_t i) const {
    return Elements[i].gpuData(static_cast<int>(i) == ElementHover, static_cast<int>(i) == ElementOpen);
}

bool ElementManager::press(float x, float y, float now) {
    if (pressedElement != -1) return false;
    pressedElement = checkLocation(x, y);
    if (pressedElement == -1) return false;
    bringToFront(static_cast<uint32_t>(pressedElement));
    pressedRipple  = Elements[pressedElement].beginRipple(x, y, now, pressedElement == ElementOpen);
    return true;
}

void ElementManager::moveRipple(float x, float y) {
    if (pressedElement == -1) return;
    Elements[pressedElement].moveRipple(pressedRipple, x, y, pressedElement == ElementOpen);
}

void ElementManager::release(int hit, float now) {
    if (pressedElement == -1) return;

    Elements[pressedElement].endRipple(pressedRipple, now);

    if (hit == pressedElement)
        click(pressedElement);

    pressedElement = -1;
}

void ElementManager::benchmarkRipple(uint32_t index, glm::vec2 uv, float now) {
    if (index >= Elements.size()) return;
    auto& element = Elements[index];
    bool opened = static_cast<int>(index) == ElementOpen;
    ElementGPU E = gpuData(index);
    glm::vec2 point = E.position + uv * element.getSize(opened);
    uint32_t ripple = element.beginRipple(point.x, point.y, now, opened);
    element.endRipple(ripple, now);
}

void ElementManager::updateViewportWobble(float time, glm::vec2 resolution) {
    constexpr float amplitude = 0.12f;
    constexpr float period = 4.0f;
    constexpr float baseAspect = 1.5f;
    constexpr float tau = 6.28318530718f;

    for (auto& element : Elements) {
        if (element.getName() != "Viewport") continue;

        static const ElementGPU rest = element.gpuData(false, false);

        glm::vec2 centre = rest.position + rest.size * 0.5f;
        glm::vec2 available = rest.size * resolution * 0.5f;

        float aspect = baseAspect + amplitude * std::sin(tau * time / period);
        float stretch = std::sqrt(aspect / baseAspect);

        float baseHeight = 0.95f * std::min(available.x / baseAspect, available.y);
        float baseWidth = baseHeight * baseAspect;

        glm::vec2 size = glm::vec2(baseWidth * stretch, baseHeight / stretch);

        element.setBounds(centre, size * 2.0f / resolution);

        break;
    }
}

void ElementManager::bringToFront(uint32_t index) {
    if (drawOrder.empty() || drawOrder.back() == index) return;
    auto it = std::find(drawOrder.begin(), drawOrder.end(), index);
    if (it == drawOrder.end()) return;
    std::rotate(it, it + 1, drawOrder.end());
}
