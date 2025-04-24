#pragma once

class ElementManager {

public:
	void addElement(Element E);
	Element& checkLocation(float x, float y);

private:
	std::vector<Element> Elements;

};