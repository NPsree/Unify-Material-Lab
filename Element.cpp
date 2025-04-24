#include "Common.h"

Element::Element(float X1, float Y1, float X2, float Y2, float R, float G, float B) {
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
