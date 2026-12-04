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
    glm::vec2 size = bottom_right - top_left;
    if (opened) size *= scale;
    glm::vec2 point = {x, y};
    glm::vec2 end = top_left + size;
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
    return data;
}

uint32_t Element::beginRipple(float x, float y, float now) {
    uint32_t index = nextRipple;

    glm::vec2 origin = glm::vec2(x, y) - top_left;

    ripples[index] = glm::vec4(origin, now, -1.0f);

    nextRipple = (nextRipple + 1) % ripples.size();

    return index;
}

void Element::moveRipple(uint32_t index, float x, float y) {
    glm::vec2 origin = glm::vec2(x, y) - top_left;

    ripples[index].x = origin.x;
    ripples[index].y = origin.y;
}

void Element::endRipple(uint32_t index, float now) {
    ripples[index].w = now;
}