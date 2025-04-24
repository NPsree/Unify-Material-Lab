#include "Common.h"

Element::Element(std::string NAME, float X1, float Y1, float X2, float Y2, float R, float G, float B) {
	Name = NAME;
	x1 = X1;
	y1 = Y1;
	x2 = X2;
	y2 = Y2;
	r = R;
	g = G;
	b = B;
	addWindow();
}

void Element::addWindow() {
	uint16_t start = vertices.size();
	vertices.push_back({ {x1,y1}, {r,g,b} });
	vertices.push_back({ {x2,y1}, {r,g,b} });
	vertices.push_back({ {x2,y2}, {r,g,b} });
	vertices.push_back({ {x1,y2}, {r,g,b} });
	indices.push_back(start);
	indices.push_back(start+1);
	indices.push_back(start+2);
	indices.push_back(start+2);
	indices.push_back(start+3);
	indices.push_back(start);
}

bool Element::checkLocation(float x, float y) {
	return ((x > x1 && x < x2) && (y > y1 && y < y2));
}

void Element::hover() {
	std::cout << Name << std::endl;
}

void Element::open() {
	std::cout << "Opened " << Name << std::endl;
}

void Element::close() {
	std::cout << "Closed " << Name << std::endl;
}
