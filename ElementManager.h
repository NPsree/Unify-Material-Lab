#pragma once

class ElementManager {

public:
	void addElement(Element E);
	int checkLocation(float x, float y);
	void setHover(int i);
	void click(int i);

private:
	std::vector<Element> Elements;
	int ElementHover;
	int ElementOpen = -1;

};