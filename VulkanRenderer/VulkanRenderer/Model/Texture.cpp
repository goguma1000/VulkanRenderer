#include "Texture.hpp";
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#include "Model/Model.hpp"
void Texture::Show(VkCommandBuffer commandBuffer, uint32_t currentFrame, VkSampler sampler, VkImageLayout imageLayout) {
	if (PrimitiveMesh::quad.GetMeshCount() < 1) {
		PrimitiveMesh::CreateQuad();
	}
	Renderer* instance = Renderer::GetInstance();
	VkPipelineLayout pipelineLayout = instance->GetTextureDebugPipelineLayout();
	VkPipeline pipeline = instance->GetTextureDebugPipeline();
	VkDescriptorSet descriptorSet = instance->GetTextureDebugDescriptorSet(currentFrame);
	if (sampler == VK_NULL_HANDLE) {
		sampler = instance->GetDefaultSampler();
	}
	vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
	VkDescriptorImageInfo imageInfo = Initializer::InitDescriptorImageInfo(imageLayout, textureImageView, sampler);
	VkWriteDescriptorSet write = Initializer::InitWriteDescriptorSet(descriptorSet, 0, 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, nullptr, &imageInfo);
	vkUpdateDescriptorSets(instance->device, 1, &write, 0, nullptr);
	vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout, 0, 1, &descriptorSet, 0, nullptr);
	PrimitiveMesh::RenderQuad(commandBuffer,instance->GetTextureDebugPipelineLayout());
}

void Texture::Bind(VkCommandBuffer commandBuffer, VkDescriptorSet descriptorSet, uint32_t dstBinding, VkImageLayout imagelayout, VkSampler sampler) {
	Renderer* instance = Renderer::GetInstance();
	VkDescriptorImageInfo imageInfo = Initializer::InitDescriptorImageInfo(imagelayout, textureImageView, sampler);
	VkWriteDescriptorSet write = Initializer::InitWriteDescriptorSet(descriptorSet, dstBinding, 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, nullptr, &imageInfo);
	vkUpdateDescriptorSets(instance->device, 1, &write, 0, nullptr);
}
