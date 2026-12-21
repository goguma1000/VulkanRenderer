#include "model/Cloth.h"

Cloth::Cloth(float width, float height) :Model(){
	Cloth::CreateCloth(width, height);
}

void Cloth::CreateCloth(float width, float height) {
	int nSample = 64;
	std::vector<Vertex> vertices;
	vertices.resize(static_cast<size_t>(nSample*nSample));
	for (unsigned int i = 0; i < nSample; i++) {
		for (int j = 0; j < nSample; j++) {
			float offsetX = i * (width / nSample);
			float offsetY = j * (height / nSample);
			glm::vec3 pos(position.x + offsetX, position.y + offsetY, position.z);
			glm::vec3 N(0, 0, -1);
			glm::vec2 texCoord(j / nSample, 1 - i / nSample);
			Vertex v;
			v.position = pos;
			v.normal = N;
			v.texCoords = texCoord;
			vertices[i * nSample + j] = v;
		} 
	}
	std::vector<unsigned int> indices;
	for (unsigned int i = 0; i < nSample -1; i++) {
		for (unsigned int j = 0; j < nSample - 1; j++) {
			//vulkan : y-axis down, openGL :  y-axis up
			indices.push_back(i * nSample + j);
			indices.push_back(i * nSample + j +1);
			indices.push_back((i +1) * nSample + j);

			indices.push_back((i +1) * nSample + j);
			indices.push_back(i * nSample + j+1);
			indices.push_back((i+1) * nSample + j + 1);
		}
	}
	Model::ProcessTangent(vertices, indices);
	Material material{};
	Mesh m = Mesh(vertices, indices, material);
	Model::PushMesh(m);
}
