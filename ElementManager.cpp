#include "Common.h"

void ElementManager::addElement(Element E) {
	Elements.push_back(E);
	std::cout << E.getName() << std::endl;
}

int ElementManager::checkLocation(float x, float y) {
	if (!Elements.empty()) {
		int num = Elements.size() - 1;
		for (int i = num; i > -1; i--) {
			if (Elements[i].checkLocation(x, y)) {
				return i;
			}
		}
		return -1;
	}
}

void ElementManager::setHover(int i) {
	if (i != ElementHover && i != -1) {
		ElementHover = i;
		Elements[i].hover();
	}
}

void ElementManager::click(int i) {
	if (i != -1) {
		if (ElementOpen != i) {
			ElementOpen = i;
			Elements[i].open();
		}
		else {
			Elements[i].close();
			ElementOpen = -1;
		}
	}
}
