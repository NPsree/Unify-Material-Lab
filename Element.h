#pragma once

class Element {

public:
	Element(std::string NAME, float X1, float Y1, float X2, float Y2, float R, float G, float B, float SF);
	Element() { Name = "Border"; };
	void addWindow();
	std::string getName() { return Name; };
	bool checkLocation(float x, float y);
	void hover(int i);
	void unhover(int i);
	void open(int i);
	void close(int i);

	enum class Expand {
		UP,
		RIGHT,
		DOWN,
		LEFT
	};

private:
	float x1, y1, x2, y2, r, g, b, sf;
	std::string Name;
	glm::vec2 center;
	void update(int i);
};