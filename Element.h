#pragma once

class Element {

public:
	Element(std::string NAME, float X1, float Y1, float X2, float Y2, float R, float G, float B);
	Element() { Name = "Border"; };
	void addWindow();
	std::string getName() { return Name; };
	bool checkLocation(float x, float y);
	void hover();
	void open();
	void close();

private:
	float x1, y1, x2, y2, r, g, b;
	std::string Name;

};