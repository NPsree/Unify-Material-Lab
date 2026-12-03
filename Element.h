#pragma once

class Element {

public:
	Element(std::string NAME, float X1, float Y1, float X2, float Y2, float R, float G, float B, float SF);
	Element(std::string NAME, float X1, float Y1, float X2, float Y2, float R, float G, float B, glm::vec2 Scale);
	Element() { Name = "Border"; };
	void addWindow();
	std::string getName() { return Name; };
	bool checkLocation(float x, float y);
	void hover(int i);
	void unhover(int i);
	void open(int i);
	void close(int i);
	void move(float x, float y, int i);
	void expand(int i);
	void shut(int i);

	// enum class Expand {
	// 	UP = 
	// 	RIGHT,
	// 	DOWN,
	// 	LEFT
	// };

	// constexpr Vec2 toVec2(Direction dir) {
	// 	constexpr std::array<Vec2, static_cast<size_t>(Direction::Count)> lookup = {{
	// 		{ 0.0f,  -1.0f}, // Up
	// 		{ 1.0f,  0.0f}  // Right
	// 		{ 0.0f, 1.0f}, // Down
	// 		{-1.0f,  0.0f}, // Left
	// 	}};
	// 	return lookup[static_cast<size_t>(dir)];
	// }

private:
	float sf;
	glm::vec2 top_left, bottom_right, center;
	glm::vec2 scale = {1.0f, 1.0f};
	std::string Name;
	glm::vec3 colour;
	void update(int i);
};