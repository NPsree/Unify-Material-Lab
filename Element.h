#pragma once

class Element {

public:
	Element(float X1, float Y1, float X2, float Y2, float R, float G, float B);
	void addWindow();

private:
	float x1, y1, x2, y2, r, g, b;

};