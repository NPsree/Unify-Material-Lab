#include "Common.h"

void ElementManager::addElement(Element E) {
	Elements.push_back(E);
	std::cout << E.getName() << std::endl;
}

Element& ElementManager::checkLocation(float x, float y) {
	if (!Elements.empty()) {
		int num = Elements.size() - 1;
		for (int i = num; i > -1; i--) {
			if (Elements[i].checkLocation(x, y)) {
				return Elements[i];
			}
		}
		Element a;
		return a;
	}
}
