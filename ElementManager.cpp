#include "Common.h"

void ElementManager::addElement(Element E) {
    Elements.push_back(E);
    std::cout << E.getName() << '\n';
}

int ElementManager::checkLocation(float x, float y) {
    for (int i = static_cast<int>(Elements.size()) - 1; i >= 0; --i) {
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
