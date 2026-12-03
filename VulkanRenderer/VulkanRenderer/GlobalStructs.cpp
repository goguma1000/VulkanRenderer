#include "GlobalStructs.hpp"
#include "Renderer.h"

namespace GlobalStructs {

	void UniformBuffer::Clean() {
		Renderer* renderer = Renderer::GetInstance();
		for (int i = 0; i < buffers.size(); i++) {
			vkDestroyBuffer(renderer->device, buffers[i], nullptr);
			vkFreeMemory(renderer->device, buffersMemory[i], nullptr);
		}
		buffersMapped.clear();
	}

	void DescriptorSet::Clean() {
		Renderer* renderer = Renderer::GetInstance();
		vkDestroyDescriptorPool(renderer->device, descriptorPool, nullptr);
		vkDestroyDescriptorSetLayout(renderer->device, descriptorLayout, nullptr);
		descriptorSets.clear();
	}

	void Pipeline::Clean() {
		Renderer* renderer = Renderer::GetInstance();
		vkDestroyPipeline(renderer->device, pipeline, nullptr);
		vkDestroyPipelineLayout(renderer->device, pipelineLayout, nullptr);
	}

	uint64_t SSAO_FragUBO::GetBufferSize() {
		uint64_t padding = 8;
		uint64_t size = 0.0f;
		size += sizeof(float) * 2;
		size += sizeof(glm::mat4);
		size += sizeof(glm::vec4) * ssao_kernel.size();
		return size + padding;
	}

	void UniformBuffer::Resize(uint32_t size) {
		buffers.resize(size);
		buffersMemory.resize(size);
		buffersMapped.resize(size);
	}

	void SSAO_FragUBO::CopyTo(void* buffer) {
		auto* dst = static_cast<byte*>(buffer);// byte*로 casting하는 이유 : buffer는 일반 주소값이 들어있기 때문에 buffer + 4를 하면 4byte만큼 이동하지 않는다.
		memcpy(dst,&width, sizeof(float));
		memcpy(dst + 4,&height, sizeof(float));
		memcpy(dst + 16,&projection, sizeof(glm::mat4));
		//padding 8byte
		memcpy(dst + 80, ssao_kernel.data(), sizeof(glm::vec4) * ssao_kernel.size());
	}
}