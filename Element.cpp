#include "Common.h"

Element::Element(std::string NAME, float X1, float Y1, float X2, float Y2, float R, float G, float B, float SF) {
	Name = NAME;
	x1 = X1;
	y1 = Y1;
	x2 = X2;
	y2 = Y2;
	r = R;
	g = G;
	b = B;
	sf = SF;
	center = { (x1 + x2) / 2,(y1 + y2) / 2 };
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

void Element::update(int i) {
	int start = 4 * i;
	vertices[start].pos = { x1,y1 };
	vertices[++start].pos = { x2,y1 };
	vertices[++start].pos = { x2,y2 };
	vertices[++start].pos = { x1,y2 };
	vertexupdate = true;
}

bool Element::checkLocation(float x, float y) {
	return ((x > x1 && x < x2) && (y > y1 && y < y2));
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
		vertices[start + j].color = { r, g, b };
	}
	vertexupdate = true;
}

void Element::open(int i) {
	std::cout << "Opened " << Name << std::endl;
	x1 = (x1 - center[0]) * sf + center[0];// - 0.5f * center[0];
	x2 = (x2 - center[0]) * sf + center[0];// - 0.5f * center[0];
	y1 = (y1 - center[1]) * sf + center[1];// - 0.5f * center[1];
	y2 = (y2 - center[1]) * sf + center[1];// - 0.5f * center[1];
	update(i);
	// int start = 4 * i;
	// for (int j = 0; j < 4; ++j) {
	// 	vertices[start + j].pos = vertices[start + j].pos * 1.5f - center * 0.5f;
	// }
	// vertexupdate = true;
}

void Element::close(int i) {
	std::cout << "Closed " << Name << std::endl;
	x1 = (x1 - center[0]) / sf + center[0];// - 0.5f * center[0];
	x2 = (x2 - center[0]) / sf + center[0];// - 0.5f * center[0];
	y1 = (y1 - center[1]) / sf + center[1];// - 0.5f * center[1];
	y2 = (y2 - center[1]) / sf + center[1];// - 0.5f * center[1];
	update(i);

	// int start = 4 * i;
	// vertices[start].pos = { x1,y1 };
	// vertices[++start].pos = { x2,y1 };
	// vertices[++start].pos = { x2,y2 };
	// vertices[++start].pos = { x1,y2 };
	// vertexupdate = true;
}
