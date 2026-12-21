#include "Model/Model.hpp"

class Cloth : public Model {
public:
	//unit = 1m
	Cloth(float width, float height);
	~Cloth();
private:
	void CreateCloth(float width, float height);
};
