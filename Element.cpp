#include "Common.h"

Element::Element(std::string NAME, float X1, float Y1, float X2, float Y2, float R, float G, float B, float SF) {
	Name = NAME;
	top_left = {X1, Y1};
	bottom_right = {X2, Y2};
	colour = {R, G, B};
	sf = SF;
	center = (top_left + bottom_right) / 2.0f;
	addWindow();
}

Element::Element(std::string NAME, float X1, float Y1, float X2, float Y2, float R, float G, float B, glm::vec2 Scale) {
	Name = NAME;
	top_left = {X1, Y1};
	bottom_right = {X2, Y2};
	colour = {R, G, B};
	scale = Scale;
	center = (top_left + bottom_right) / 2.0f;
	addWindow();
}

void Element::addWindow() {
	uint16_t start = vertices.size();
	vertices.push_back({ top_left, colour });
	vertices.push_back({ { bottom_right.x, top_left.y }, colour });
	vertices.push_back({ bottom_right, colour });
	vertices.push_back({ { top_left.x, bottom_right.y }, colour });
	indices.push_back(start);
	indices.push_back(start+1);
	indices.push_back(start+2);
	indices.push_back(start+2);
	indices.push_back(start+3);
	indices.push_back(start);
}

void Element::update(int i) {
	int start = 4 * i;
	vertices[start].pos = top_left;
	vertices[++start].pos = { bottom_right.x, top_left.y };
	vertices[++start].pos = bottom_right;
	vertices[++start].pos = { top_left.x, bottom_right.y };
	vertexupdate = true;
}

bool Element::checkLocation(float x, float y) {
	glm::vec2 point = {x, y};
	return (glm::all(glm::greaterThan(point, top_left)) && glm::all(glm::lessThan(point, bottom_right)));
	// return ((x > x1 && x < x2) && (y > y1 && y < y2));
}

void Element::hover(int i) {
	std::cout << Name << std::endl;
	int start = 4 * i;
	for (int j = 0; j < 4; ++j) {
		vertices[start + j].color *= 1.1f;
	}
	vertexupdate = true;
}

void Element::unhover(int i) {
	int start = 4 * i;
	for (int j = 0; j < 4; ++j) {
		vertices[start + j].color = colour;
	}
	vertexupdate = true;
}

void Element::open(int i) {
	std::cout << "Opened " << Name << std::endl;
	top_left = (top_left - center) * sf + center;
	bottom_right = (bottom_right - center) * sf + center;
	update(i);
}

void Element::close(int i) {
	std::cout << "Closed " << Name << std::endl;
	top_left = (top_left - center) / sf + center;
	bottom_right = (bottom_right - center) / sf + center;
	update(i);
}

void Element::move(float x, float y, int i) {
	glm::vec2 del = {x, y};
	top_left = top_left + del;
	bottom_right = bottom_right + del;
	center = center + del;
	update(i);
}

void Element::expand(int i) {
	glm::vec2 del = (bottom_right - top_left) * (scale - 1.0f) / 2.0f;
	top_left = (top_left - center) * scale + center;
	bottom_right = (bottom_right - center) * scale + center;
	move(del.x, del.y, i);
}

void Element::shut(int i) {
	glm::vec2 del = (bottom_right - top_left) * ((1.0f / scale) - 1.0f) / 2.0f;
	top_left = (top_left - center) / scale + center;
	bottom_right = (bottom_right - center) / scale + center;
	move(del.x, del.y, i);

}