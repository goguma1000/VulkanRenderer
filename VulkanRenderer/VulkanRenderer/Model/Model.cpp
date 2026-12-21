#include "Model.hpp"
#include <cstring>
#include <stdexcept>
#include <glm/gtc/matrix_transform.hpp>
Model PrimitiveMesh::quad;

void CalculateTangent(std::vector<Vertex>& vertices, unsigned int idx_v1, unsigned int idx_v2, unsigned int idx_v3, std::vector<glm::vec3>& biTangent) {
	glm::vec3 v1 = vertices[idx_v1].position;
	glm::vec3 v2 = vertices[idx_v2].position;
	glm::vec3 v3 = vertices[idx_v3].position;

	glm::vec2 uv1 = vertices[idx_v1].texCoords;
	glm::vec2 uv2 = vertices[idx_v2].texCoords;
	glm::vec2 uv3 = vertices[idx_v3].texCoords;

	glm::vec3 e1 = v2 - v1;
	glm::vec3 e2 = v3 - v1;
	glm::vec2 deltaUV1 = uv2 - uv1;
	glm::vec2 deltaUV2 = uv3 - uv1;

	float k = 1.0f / (deltaUV1.x * deltaUV2.y - deltaUV1.y * deltaUV2.x);
	glm::vec3 tangent;
	tangent.x = k * (deltaUV2.y * e1.x - deltaUV1.y * e2.x);
	tangent.y = k * (deltaUV2.y * e1.y - deltaUV1.y * e2.y);
	tangent.z = k * (deltaUV2.y * e1.z - deltaUV1.y * e2.z);

	glm::vec3 bitangent;
	bitangent.x = k * (-deltaUV2.x * e1.x + deltaUV1.x * e2.x);
	bitangent.y = k * (-deltaUV2.x * e1.y + deltaUV1.x * e2.y);
	bitangent.z = k * (-deltaUV2.x * e1.z + deltaUV1.x * e2.z);

	vertices[idx_v1].tangent += glm::vec4(tangent,0.0f);
	vertices[idx_v2].tangent += glm::vec4(tangent, 0.0f);
	vertices[idx_v3].tangent += glm::vec4(tangent, 0.0f);

	biTangent[idx_v1] += bitangent;
	biTangent[idx_v2] += bitangent;
	biTangent[idx_v3] += bitangent;
}

void OrthogonalizeTangent(std::vector<Vertex>& vertices, std::vector<glm::vec3> biTangent) {
	for (unsigned int i = 0; i < vertices.size(); i++) {
		glm::vec3 N = vertices[i].normal;
		glm::vec3 T = { vertices[i].tangent.x, vertices[i].tangent.y, vertices[i].tangent.z };
		glm::vec3 B = biTangent[i];
		T = glm::normalize(T - N * glm::dot(N, T));
		float handedness = glm::dot(glm::cross(N, T), B) > 0 ? 1.0f : -1.0f;
		vertices[i].tangent = glm::vec4(T, handedness);
	}
}
void Model::ProcessTangent(std::vector<Vertex>& vertices, std::vector<unsigned int>& indices) {
	std::vector<glm::vec3>B(vertices.size());
	for (unsigned int i = 0; i < indices.size() / 3; i++) {
		unsigned int pivot = 3 * i;
		CalculateTangent(vertices, indices[pivot], indices[(pivot + 1)], indices[(pivot + 2)], B);
	}
	OrthogonalizeTangent(vertices, B);
}
void Model::Draw(VkCommandBuffer commadbuffer,VkPipelineLayout pipelineLayout ,VkDescriptorSet texDescriptorSet, VkSampler sampler, glm::mat4 modelMat) {
	Renderer* renderer = Renderer::GetInstance();
	if (texDescriptorSet != VK_NULL_HANDLE) {
		for (int i = 0; i < texture_loaded.size(); i++) {
			VkDescriptorImageInfo imageInfo = Initializer::InitDescriptorImageInfo(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, texture_loaded[i].textureImageView, sampler);
			VkWriteDescriptorSet write = Initializer::InitWriteDescriptorSet(texDescriptorSet, 0, i, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, nullptr, &imageInfo);
			vkUpdateDescriptorSets(renderer->device, 1, &write, 0, nullptr);
		}
	}
	if (pipelineLayout == VK_NULL_HANDLE) pipelineLayout = renderer->GetPipelineLayout();
	for (int i = 0; i < meshes.size(); i++) {
		GlobalStructs::VertexShaderPushConstant pushconstant{};
		pushconstant.modelMat = GetModelMat(modelMat);
		pushconstant.normalMat = glm::transpose(glm::inverse(pushconstant.modelMat));
		vkCmdPushConstants(commadbuffer, pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(GlobalStructs::VertexShaderPushConstant), &pushconstant);
		meshes[i].Draw(pipelineLayout,commadbuffer);
	}
}

void Model::Clean() {

	for (int i = 0; i < texture_loaded.size(); i++) {
		texture_loaded[i].Clean();
	}
	for (int i = 0; i < meshes.size(); i++) {
		meshes[i].Clean();
	}
}

void Model::LoadModel(const Renderer* renderer ,const std::string& fn) {
	Assimp::Importer importer;
	const aiScene* scene = importer.ReadFile(fn, aiProcess_Triangulate);
	std::string path = Utils::getPath(fn);

	if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !scene->mRootNode) {
		std::string errMsg = "ERROR::ASSIMP::";
		errMsg.append(importer.GetErrorString());
		throw std::runtime_error(errMsg.c_str());
	}
	ProcessNode(renderer, scene->mRootNode, scene, path);
}

void Model::SetPosition(float x, float y, float z) {
	position.x = x;
	position.y = y;
	position.z = z;
}

void Model::SetPosition(glm::vec3 pos) {
	position = pos;
}

glm::mat4 Model::GetModelMat(glm::mat4 modelMat) {
	return glm::translate(glm::mat4(1.0f), position) * modelMat;
}
void Model::ProcessNode(const Renderer* renderer, aiNode* node, const aiScene* scene, const std::string& path) {
	for (unsigned int i = 0; i < node->mNumMeshes; i++) {
		aiMesh* mesh = scene->mMeshes[node->mMeshes[i]];
		meshes.push_back(ProcessMesh(renderer, mesh, scene, path));
	}
	for (unsigned int i = 0; i < node->mNumChildren; i++) {
		ProcessNode(renderer, node->mChildren[i], scene, path);
	}
}




Mesh Model::ProcessMesh(const Renderer* renderer, aiMesh* mesh, const aiScene* scene, const std::string& path) {
	std::vector<Vertex> vertices;
	std::vector<unsigned int> indices;
	Material material;
	aiString file;
	aiGetMaterialString(scene->mMaterials[mesh->mMaterialIndex], AI_MATKEY_NAME, &file);
	//process vertex
	for (unsigned int i = 0; i < mesh->mNumVertices; i++) {
		Vertex vertex;
		glm::vec3 vector;
		vector.x = mesh->mVertices[i].x;
		vector.y = mesh->mVertices[i].y;
		vector.z = mesh->mVertices[i].z;
		vertex.position = vector;
		if (mesh->HasNormals()) {
			vector.x = mesh->mNormals[i].x;
			vector.y = mesh->mNormals[i].y;
			vector.z = mesh->mNormals[i].z;
		}
		else {

		}
		vertex.normal = vector;
		if (mesh->mTextureCoords[0]) {
			glm::vec2 vec;
			vec.x = mesh->mTextureCoords[0][i].x;
			vec.y = mesh->mTextureCoords[0][i].y;
			vertex.texCoords = vec;
		}
		vertices.push_back(vertex);
	}
	//process indices
	for (unsigned int i = 0; i < mesh->mNumFaces; i++) {
		aiFace face = mesh->mFaces[i];
		for (unsigned int j = 0; j < face.mNumIndices; j++) {
			indices.push_back(face.mIndices[j]);
		}

	}

	std::vector<glm::vec3> B = vector<glm::vec3>(vertices.size());
	//process tangent
	for (unsigned int i = 0; i < mesh->mNumFaces; i++) {
		aiFace face = mesh->mFaces[i];
		if (face.mNumIndices != 3) continue;
		//calculate tangent vector
		CalculateTangent(vertices, face.mIndices[0], face.mIndices[1], face.mIndices[2], B);
	}

	//adjust tangent to be orthogonal with normal
	OrthogonalizeTangent(vertices, B);
	
	//process material
	if (mesh->mMaterialIndex >= 0) {
		aiMaterial* mat = scene->mMaterials[mesh->mMaterialIndex];
		if (mat->GetTexture(aiTextureType_DIFFUSE, 0, &file) == AI_SUCCESS) {
			printf("Loading diffuse map : %s\n", file.C_Str());
			material.diffTexIdx = TestLoadMaterialTexture(renderer, mat, path + std::string(file.C_Str()), true);
		}
		if (mat->GetTexture(aiTextureType_SPECULAR, 0, &file) == AI_SUCCESS) {
			printf("Loading specular map : %s\n", file.C_Str());
			material.specTexIdx = TestLoadMaterialTexture(renderer, mat, path + std::string(file.C_Str()), true);
		}
		if (mat->GetTexture(aiTextureType_EMISSIVE, 0, &file) == AI_SUCCESS) {
			printf("Loading emissive map : %s\n", file.C_Str());
			material.emissionMapIdx = TestLoadMaterialTexture(renderer, mat, path + std::string(file.C_Str()), true);
		}
		if (mat->GetTexture(aiTextureType_HEIGHT, 0, &file) == AI_SUCCESS) {
			printf("Loading height map : %s\n", file.C_Str());
			material.bumpMapIdx= TestLoadMaterialTexture(renderer, mat, path + std::string(file.C_Str()), true);
		}
		if (mat->GetTexture(aiTextureType_NORMALS, 0, &file) == AI_SUCCESS) {
			printf("Loading Normal map : %s\n", file.C_Str());
			material.normalMapIdx = TestLoadMaterialTexture(renderer, mat, path + std::string(file.C_Str()), false);
		}
		if (mat->GetTexture(aiTextureType_SHININESS, 0, &file) == AI_SUCCESS) {
			printf("Loading roughness map : %s\n", file.C_Str());
			material.roughnessMapIdx = TestLoadMaterialTexture(renderer, mat, path + std::string(file.C_Str()), true);
		}
		if (mat->GetTexture(aiTextureType_OPACITY, 0, &file) == AI_SUCCESS) {
			printf("Loading opacity map : %s\n", file.C_Str());
			material.opacityMapIdx = TestLoadMaterialTexture(renderer, mat, path + std::string(file.C_Str()), true, false);
		}
		if (mat->GetTexture(aiTextureType_DISPLACEMENT, 0, &file) == AI_SUCCESS) {
			printf("Loading displacement map (as bump) : %s\n", file.C_Str());
			material.bumpMapIdx = TestLoadMaterialTexture(renderer, mat, path + std::string(file.C_Str()), true);
		}
		if (mat->GetTexture(aiTextureType_REFLECTION, 0, &file) == AI_SUCCESS) {
			printf("Loading reflection map (as spec) : %s\n", file.C_Str());
			material.specTexIdx = TestLoadMaterialTexture(renderer, mat, path + std::string(file.C_Str()), true);
		}
		if (mat->GetTexture(aiTextureType_BASE_COLOR, 0, &file) == AI_SUCCESS) {
			printf("Loading base color map (as diff) : %s\n", file.C_Str());
			material.diffTexIdx = TestLoadMaterialTexture(renderer, mat, path + std::string(file.C_Str()), true);
		}
		if (mat->GetTexture(aiTextureType_NORMAL_CAMERA, 0, &file) == AI_SUCCESS) {
			printf("Loading normal camera map (as normal): %s\n", file.C_Str());
			material.normalMapIdx = TestLoadMaterialTexture(renderer, mat, path + std::string(file.C_Str()), false);
		}
		if (mat->GetTexture(aiTextureType_EMISSION_COLOR, 0, &file) == AI_SUCCESS) {
			printf("Loading emission color map (as emissive): %s\n", file.C_Str());
			material.emissionMapIdx = TestLoadMaterialTexture(renderer, mat, path + std::string(file.C_Str()), true);
		}
		if (mat->GetTexture(aiTextureType_AMBIENT_OCCLUSION, 0, &file) == AI_SUCCESS) {
			printf("Loading ambient occlusion map : %s\n", file.C_Str());
			material.ambOcclMapIdx = TestLoadMaterialTexture(renderer, mat, path + std::string(file.C_Str()), false);
		}
		if (mat->GetTexture(AI_MATKEY_GLTF_PBRMETALLICROUGHNESS_METALLICROUGHNESS_TEXTURE, &file) == AI_SUCCESS) {
			std::string filename(file.C_Str());
			printf("Loading PBR Roughness map : %s\n", filename.c_str());
			int idx = TestLoadMaterialTexture(renderer, mat, path + std::string(file.C_Str()), false);
			if (filename.find("arm") != std::string::npos) {
				material.armMapIdx = idx;
			}
			else if( filename.find("rough") != std::string::npos) {
				material.roughnessMapIdx = idx;
			}
			else {

			}
		}
		if (mat->GetTexture(aiTextureType_METALNESS, 0, &file) == AI_SUCCESS) {
			printf("Loading metalness map : %s\n", file.C_Str());
			material.metalnessMapIdx = TestLoadMaterialTexture(renderer, mat, path + std::string(file.C_Str()), false);
		}
	}
	return Mesh(vertices,indices,material);
}
void Model::PushMesh(Mesh& mesh) {
	meshes.push_back(mesh);
}
int Model::TestLoadMaterialTexture(const Renderer* renderer, aiMaterial* mat, const std::string& path, bool sRGB, bool genMipmap) {
	for (unsigned int i = 0; i < texture_loaded.size(); i++) {
		if (std::strcmp(texture_loaded[i].path.c_str(), path.c_str()) == 0) {
			printf("Already loaded this texture : %s\n", path.substr(path.rfind('/') + 1, path.size()).c_str());
			return i;
		}
	}
	texture_loaded.emplace_back(path);
	texture_loaded.back().Load(path, sRGB, false, genMipmap);
	return texture_loaded.size() - 1;
	
	return 0;
}


void PrimitiveMesh::createQuad() {
	std::vector<Vertex> vertices = {
		{{-1.0f, -1.0f, 0.0f}, {0.0f,0.0f,-1.0f}, {0.0f, 0.0f}},
		{{-1.0f,  1.0f, 0.0f}, {0.0f,0.0f,-1.0f}, {0.0f, 1.0f}},
		{{ 1.0f,  1.0f, 0.0f}, {0.0f,0.0f,-1.0f}, {1.0f, 1.0f}},
		{{ 1.0f, -1.0f, 0.0f}, {0.0f,0.0f,-1.0f}, {1.0f, 0.0f}}
	};
	std::vector<unsigned int>indices = {0, 1, 2, 2, 3, 0};
	std::vector<glm::vec3>B(vertices.size());
	for (unsigned int i = 0; i < indices.size() / 3; i++) {
		unsigned int pivot = 3 * i;
		CalculateTangent(vertices, indices[pivot], indices[(pivot + 1)], indices[(pivot + 2)], B);
	}
	OrthogonalizeTangent(vertices,B);
	Mesh temp = Mesh(vertices, indices, Material{});
	quad.PushMesh(temp);
}

Model PrimitiveMesh::CreateQuad() {
	if (quad.GetMeshCount() < 1) {
		createQuad();
	}
	return quad;
}

void PrimitiveMesh::RenderQuad(VkCommandBuffer commandBuffer, VkPipelineLayout pipelineLayout, VkDescriptorSet texDescriptorSet, VkSampler sampler, glm::mat4 modelMat) {
	if (quad.GetMeshCount() < 1) CreateQuad();
	quad.Draw(commandBuffer,pipelineLayout,texDescriptorSet,sampler);
}

