#pragma once
#ifndef GLOBAL_STRUCTS_HPP
#define GLOABL_STRUCTS_HPP
#define GLFW_INCLUDE_VULKAN
#include <glm/glm.hpp>
#include<GLFW/glfw3.h>
#include "Lights.hpp"
#include <Model/Material.hpp>
#include <vector>

namespace GlobalStructs {
	struct VertexShaderUBO {
		glm::mat4 lightSpaceMat = glm::mat4(1);
		glm::mat4 view = glm::mat4(1);
		glm::mat4 proj = glm::mat4(1);
		glm::vec4 cameraPos = glm::vec4(1);
		glm::vec4 lightDir = glm::vec4(1);
	};

	struct alignas(16)FragmentShaderUBO
	{
		DirectionalLight dirLight;
		int ssaoEnabled = true;
	};

	struct VertexShaderPushConstant {
		glm::mat4 modelMat = glm::mat4(1);
		glm::mat4 normalMat = glm::mat4(1);
	};

	struct  TextureIndexPushConstant {
		int diffTexIdx = -1;
		int specTexIdx = -1;
		int bumpMapIdx = -1;
		int normalMapIdx = -1;
		int emissionMapIdx = -1;
		int opacityMapIdx = -1;
		int roughnessMapIdx = -1;
		int metalnessMapIdx = -1;
		int ambOcclMapIdx = -1;
		int armMapIdx = -1;

		TextureIndexPushConstant(const Material& mat) :
			diffTexIdx(mat.diffTexIdx),
			specTexIdx(mat.specTexIdx),
			bumpMapIdx(mat.bumpMapIdx),
			normalMapIdx(mat.normalMapIdx),
			emissionMapIdx(mat.normalMapIdx),
			opacityMapIdx(mat.opacityMapIdx),
			roughnessMapIdx(mat.roughnessMapIdx),
			metalnessMapIdx(mat.metalnessMapIdx),
			ambOcclMapIdx(mat.ambOcclMapIdx),
			armMapIdx(mat.armMapIdx){ }
	};

	struct DescriptorSet {
		VkDescriptorSetLayout descriptorLayout;
		VkDescriptorPool descriptorPool;
		std::vector<VkDescriptorSet> descriptorSets;

		void Clean();
	};

	struct Pipeline {
		VkPipeline pipeline;
		VkPipelineLayout pipelineLayout;
		void Clean();
	};

	struct UniformBuffer
	{
		std::vector<VkBuffer> buffers;
		std::vector<VkDeviceMemory> buffersMemory;
		std::vector<void*> buffersMapped;

		void Resize(uint32_t size);
		void Clean();
	};

	struct SSAO_FragUBO {
		float width;
		float height;
		glm::mat4 projection;
		std::vector<glm::vec4> ssao_kernel;

		uint64_t GetBufferSize();
		void CopyTo(void* buffer);
	};
}
#endif // !GLOBAL_STRUCTS_HPP
