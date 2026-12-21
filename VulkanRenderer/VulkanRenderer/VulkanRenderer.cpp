#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#define GLFW_INCLUDE_VULKAN
#include<GLFW/glfw3.h>
#include<QApplication>
#include <iostream>
#include <array>
#include <unordered_set>
#include <random>
#include "MainWindow.h"
#include "VulkanWindow.h"
#include "Renderer.h"
#include "Camera.hpp"
#include "Tools/Utils.hpp"
#include "Tools/FrameBuffer.hpp"
#include "Tools/PipelineBuilder.hpp"
#include "Tools/SamplerBuilder.hpp"
#include "Tools/DescriptorBuilder.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include "Model/Model.hpp"
#include "Model/Cloth.h"

const uint32_t WIDTH = 800;
const uint32_t HEIGHT = 600;
glm::vec3 pos;
VulkanWindow* window;
MainWindow* mainUI;
Renderer* renderer;
Camera mainCamera;
DirectionalLight sun;
Model model;
Model plane;
Cloth* cloth;
GlobalStructs::VertexShaderUBO vert_ubo{};
GlobalStructs::FragmentShaderUBO frag_ubo{};

#pragma region Shadow Mapping variables
//shadow mapping
FrameBuffer shadowFramebuffer;
Texture shadowMap;
VkSampler shadowSampler;
std::vector<VkBuffer> ShadowVertexUnifomrBuffer;
std::vector<VkDeviceMemory> ShadowVertexUniformBuffersMemory;
std::vector<void*> ShadowVertexUniformBuffersMapped;
VkRenderPass shadowMapRenderPass;
GlobalStructs::Pipeline shadowMapPipeline{};
VkDescriptorSetLayout shadowDescriptorSetLayout;
std::vector<VkDescriptorSet> shadowDescriptorSets;
VkDescriptorPool shadowDescriptorPool;

#pragma endregion

#pragma region Geometry Pass variables
// geometry pass
VkRenderPass geometryRenderPass;
GlobalStructs::DescriptorSet geometryDescriptorSet = {};
GlobalStructs::Pipeline geometryPassPipeline{};
FrameBuffer G_Buffer;
GlobalStructs::UniformBuffer geometryVertUniforBuffer;
Texture g_Position;
Texture g_Normal;
Texture g_Depth;
VkSampler g_ColorSampler;
#pragma endregion

#pragma region SSAO variables
//SSAO
bool ssaoEnabled = true;
Texture noiseTexture;
VkSampler noiseTextureSampler;
int kernelSize = 64;
Texture ssaoTexture;
VkSampler ssaoTextureSampler;
VkRenderPass ssaoRenderPass;
GlobalStructs::Pipeline ssaoPipeline{};
FrameBuffer ssaoFrameBuffer;
GlobalStructs::DescriptorSet ssaoDescriptorSet{};
GlobalStructs::UniformBuffer ssaoFragUniformBuffer{};
GlobalStructs::SSAO_FragUBO ssaoFragUBO{};

//SSAO Blur
VkRenderPass ssaoBlurRenderPass;
GlobalStructs::DescriptorSet ssaoBlurDescriptorset{};
GlobalStructs::Pipeline ssaoBlurPipeline{};
Texture ssaoBlurTexture;
FrameBuffer ssaoBlurFrameBuffer;
#pragma endregion

void CleanResources() {
	ssaoFrameBuffer.Clean();
	ssaoBlurFrameBuffer.Clean();
	g_Position.Clean();
	g_Depth.Clean();
	g_Normal.Clean();
	G_Buffer.Clean();
	ssaoTexture.Clean();
	ssaoBlurTexture.Clean();
}

void Clean(Renderer* renderer) {
	VkDevice device = renderer->device;
	model.Clean();
	plane.Clean();
	cloth->Clean();
	shadowMap.Clean();
	shadowFramebuffer.Clean();

	for (int i = 0; i < shadowDescriptorSets.size(); i++) {
		vkDestroyBuffer(device, ShadowVertexUnifomrBuffer[i], nullptr);
		vkFreeMemory(device, ShadowVertexUniformBuffersMemory[i], nullptr);

	}

	vkDestroyDescriptorPool(device, shadowDescriptorPool, nullptr);
	vkDestroyDescriptorSetLayout(device, shadowDescriptorSetLayout, nullptr);
	vkDestroyPipeline(device, shadowMapPipeline.pipeline, nullptr);
	vkDestroyPipelineLayout(device, shadowMapPipeline.pipelineLayout, nullptr);
	vkDestroyRenderPass(device, shadowMapRenderPass, nullptr);

	CleanResources();
	noiseTexture.Clean();
	geometryVertUniforBuffer.Clean();
	geometryDescriptorSet.Clean();
	geometryPassPipeline.Clean();
	vkDestroyRenderPass(device, geometryRenderPass, nullptr);

	ssaoFragUniformBuffer.Clean();
	ssaoDescriptorSet.Clean();
	ssaoPipeline.Clean();
	vkDestroyRenderPass(device, ssaoRenderPass, nullptr);

	ssaoBlurDescriptorset.Clean();
	ssaoBlurPipeline.Clean();
	vkDestroyRenderPass(device, ssaoBlurRenderPass, nullptr);


	vkDestroySampler(device, g_ColorSampler, nullptr);
	vkDestroySampler(device, ssaoTextureSampler, nullptr);
	vkDestroySampler(device, shadowSampler, nullptr);
	vkDestroySampler(device, noiseTextureSampler, nullptr);

	renderer->Clean();
}
#pragma region Renderer custom function

bool isDeviceSuitable(VkPhysicalDevice device) {
	return true;
}

bool CheckSwapSurfaceSupport(const VkSurfaceFormatKHR& availableFormat) {
	if (availableFormat.format == VK_FORMAT_R8G8B8A8_SRGB && availableFormat.colorSpace == VK_COLORSPACE_SRGB_NONLINEAR_KHR)
		return true;
	else return false;
}
bool CheckSwapPresentMode(const VkPresentModeKHR& availablePresentMode) {
	if (availablePresentMode == VK_PRESENT_MODE_MAILBOX_KHR) return true;
	else return false;
}
void SetPhysicalDeviceFeatures(VkPhysicalDeviceFeatures& deviceFeatures) {

}
void InitDrawFunc(std::vector<VkClearValue>& clearValues, VkExtent2D extent, VkRenderPass renderPass, VkFramebuffer framebuffer, VkCommandBuffer commandBuffer, VkPipeline pipeline) {
	VkRenderPassBeginInfo renderPassInfo = Initializer::InitRenderPassBeginInfo(renderPass, framebuffer, { 0,0 }, extent, static_cast<uint32_t>(clearValues.size()), clearValues.data());
	vkCmdBeginRenderPass(commandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
	VkViewport viewport = Initializer::InitViewport(0.0f, 0.0f, extent.width, extent.height, 0.0f, 1.0f);
	vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
	VkRect2D Scissor = Initializer::InitScissor({ 0,0 }, extent);
	vkCmdSetScissor(commandBuffer, 0, 1, &Scissor);
	vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
}
void DrawScene(VkCommandBuffer commandBuffer,VkPipelineLayout layout, VkDescriptorSet textureDescriptorSet, VkSampler sampler) {
	model.SetPosition(pos);
	model.Draw(commandBuffer, layout, textureDescriptorSet, sampler,glm::scale(glm::mat4(1.0f), glm::vec3(0.2f)));
	glm::mat4 modelMat = glm::scale(glm::mat4(1.0f), glm::vec3(1.0f)) * glm::rotate(glm::mat4(1), glm::radians(90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
	plane.Draw(commandBuffer, layout, nullptr, nullptr, modelMat);
	cloth->Draw(commandBuffer, layout, nullptr, nullptr, modelMat);
}
void CreateShadowMap(int currentFrame, VkCommandBuffer CommandBuffer) {
	//render
	std::vector<VkClearValue> depthClear(1);
	depthClear[0].depthStencil = { 1.0f, 0 };
	InitDrawFunc(depthClear, shadowMap.textureSize, shadowMapRenderPass, shadowFramebuffer.GetCurrentFrameBuffer(currentFrame), CommandBuffer, shadowMapPipeline.pipeline);
	vkCmdSetDepthBias(CommandBuffer, 1.25f, 0.0f,1.75f);
	vert_ubo.view = glm::lookAt(glm::normalize(-sun.direction) * sun.zFar / 2.0f, vec3(0.0f, 0.0f, 0.0f), vec3(0.0f, 1.0f, 0.0f));
	vert_ubo.proj = glm::ortho(-0.75f, 0.75f, -0.75f, 0.75f, sun.zNear, sun.zFar);
	vert_ubo.proj[1][1] *= -1;
	vert_ubo.lightSpaceMat = vert_ubo.proj * vert_ubo.view;
	memcpy(ShadowVertexUniformBuffersMapped[currentFrame], &vert_ubo, sizeof(vert_ubo));
	vkCmdBindDescriptorSets(CommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, shadowMapPipeline.pipelineLayout, 0, 1, &shadowDescriptorSets[currentFrame], 0, nullptr);
	DrawScene(CommandBuffer, shadowMapPipeline.pipelineLayout, renderer->texDescriptorSets[currentFrame], renderer->GetDefaultSampler());
	vkCmdEndRenderPass(CommandBuffer);
}
void PrepareShadowMap() {
	//RenderPass
	PipelineBuilder::RenderPassCreateInfos infos{};
	VkFormat depthFormat = Utils::findDepthFormat(renderer->physicalDevice);
	VkAttachmentDescription depthAttachment = Initializer::InitAttachmentDescription(depthFormat, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL, VK_ATTACHMENT_STORE_OP_STORE);
	infos.attachmentDescriptors = { depthAttachment };

	VkAttachmentReference depthAttachmentRef{};
	depthAttachmentRef.attachment = 0;
	depthAttachmentRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

	infos.subpasses.emplace_back();
	infos.subpasses[0].pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
	infos.subpasses[0].pDepthStencilAttachment = &depthAttachmentRef;

	infos.dependencies.emplace_back();
	infos.dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
	infos.dependencies[0].dstSubpass = 0;
	infos.dependencies[0].srcStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
	infos.dependencies[0].srcAccessMask = 0;
	infos.dependencies[0].dstStageMask = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
	infos.dependencies[0].dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

	PipelineBuilder::CreateRenderPass(shadowMapRenderPass, renderer->device, infos);

	//DescriptorSet
	DescriptorBuilder::CreateVertexUBO_DescriptorSets(renderer->device, shadowDescriptorSetLayout, shadowDescriptorPool, shadowDescriptorSets);
	Utils::CreateVertexUniforBuffer(renderer->device, renderer->physicalDevice, ShadowVertexUnifomrBuffer, ShadowVertexUniformBuffersMemory, ShadowVertexUniformBuffersMapped, MAX_FRAMES_IN_FLIGHT);
	std::vector<VkWriteDescriptorSet> writes(1);
	for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
		VkDescriptorBufferInfo vertBufferInfo = Initializer::InitDescriptorBufferInfo(ShadowVertexUnifomrBuffer[i], sizeof(GlobalStructs::VertexShaderUBO));
		writes[0] = Initializer::InitWriteDescriptorSet(shadowDescriptorSets[i], 0, 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, &vertBufferInfo);
		vkUpdateDescriptorSets(renderer->device, static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);
	}

	vector<VkDescriptorSetLayout> desc_set = { shadowDescriptorSetLayout };
	//Pipeline
	PipelineBuilder::PipelineCreateInfos pipelineinfos{};
	PipelineBuilder::CreateGraphicsPipeline(shadowMapPipeline.pipeline, shadowMapPipeline.pipelineLayout, renderer->device, "ShadowMappingVert.spv", "ShadowMappingFrag.spv", shadowMapRenderPass, desc_set,pipelineinfos);

	//Texture
	shadowMap.Create(2048.f, 2048.f, depthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);

	//FrameBuffer
	vector<VkImageView> attachments = { shadowMap.textureImageView };
	shadowFramebuffer.SetUp(shadowMap.textureSize, attachments, shadowMapRenderPass, MAX_FRAMES_IN_FLIGHT);

	VkSamplerCreateInfo createinfo = Initializer::InitSamplerCreateInfo();
	createinfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
	createinfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
	createinfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
	createinfo.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
	if (vkCreateSampler(renderer->device, &createinfo, nullptr, &shadowSampler)) {
		throw std::runtime_error("failed to create sampler!");
	}
}
void CreateG_BufferResources() {
	//Create Textue
	VkExtent2D extent = renderer->GetSwapChainExtent();
	g_Position.Create(extent.width, extent.height, VK_FORMAT_R16G16B16A16_SFLOAT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
	g_Normal.Create(extent.width, extent.height, VK_FORMAT_R16G16B16A16_SFLOAT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
	VkFormat depthFormat = Utils::findDepthFormat(renderer->physicalDevice);
	g_Depth.Create(extent.width, extent.height, depthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);

	//Create FrameBuffer
	std::vector<VkImageView> attachments = { g_Position.textureImageView, g_Normal.textureImageView, g_Depth.textureImageView };
	G_Buffer.SetUp(extent, attachments, geometryRenderPass);
}

void PrepareG_Buffer() {

	//Set attachments
	PipelineBuilder::RenderPassCreateInfos infos{};
	// Location: 0 position
	VkAttachmentDescription positionAttachment = Initializer::InitAttachmentDescription(VK_FORMAT_R16G16B16A16_SFLOAT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ATTACHMENT_STORE_OP_STORE);
	infos.attachmentDescriptors.push_back(positionAttachment);
	VkAttachmentReference postionAttachmentRef = {};
	postionAttachmentRef.attachment = 0;
	postionAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

	// Location: 1 normal
	VkAttachmentDescription normalAttachment = positionAttachment;
	infos.attachmentDescriptors.push_back(normalAttachment);
	VkAttachmentReference normalAttachmentRef = {};
	normalAttachmentRef.attachment = 1;
	normalAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

	// Location: 2 depth
	VkFormat depthFormat = Utils::findDepthFormat(renderer->physicalDevice);
	VkAttachmentDescription depthAttachment = Initializer::InitAttachmentDescription(depthFormat, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL, VK_ATTACHMENT_STORE_OP_STORE);
	infos.attachmentDescriptors.push_back(depthAttachment);
	VkAttachmentReference depthAttachmentRef = {};
	depthAttachmentRef.attachment = 2;
	depthAttachmentRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

	std::vector<VkAttachmentReference> colorAttachmentRefs = { postionAttachmentRef, normalAttachmentRef };

	//Set Subpass
	infos.subpasses.emplace_back();
	infos.subpasses[0].pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
	infos.subpasses[0].colorAttachmentCount = 2;
	infos.subpasses[0].pColorAttachments = colorAttachmentRefs.data();
	infos.subpasses[0].pDepthStencilAttachment = &depthAttachmentRef;

	//Set Dependency
	infos.dependencies.emplace_back();
	infos.dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
	infos.dependencies[0].dstSubpass = 0;
	infos.dependencies[0].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
	infos.dependencies[0].srcAccessMask = 0;
	infos.dependencies[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
	infos.dependencies[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

	//Create RenderPass
	PipelineBuilder::CreateRenderPass(geometryRenderPass, renderer->device, infos);

	//Set DescriptorSet
	DescriptorBuilder::CreateVertexUBO_DescriptorSets(renderer->device, geometryDescriptorSet.descriptorLayout, geometryDescriptorSet.descriptorPool, geometryDescriptorSet.descriptorSets);
	Utils::CreateVertexUniforBuffer(renderer->device, renderer->physicalDevice, geometryVertUniforBuffer.buffers, geometryVertUniforBuffer.buffersMemory, geometryVertUniforBuffer.buffersMapped);
	std::vector<VkWriteDescriptorSet> writes(1);
	for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
		VkDescriptorBufferInfo info = Initializer::InitDescriptorBufferInfo(geometryVertUniforBuffer.buffers[i], sizeof(GlobalStructs::VertexShaderUBO));
		writes[0] = Initializer::InitWriteDescriptorSet(geometryDescriptorSet.descriptorSets[i], 0, 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, &info);
		vkUpdateDescriptorSets(renderer->device, static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);
	}
	std::vector<VkDescriptorSetLayout> desc_set = { geometryDescriptorSet.descriptorLayout, renderer->texDescriptorSetLayout };

	//Create Pipeline
	PipelineBuilder::PipelineCreateInfos pipelineInfos = {};
	pipelineInfos.colorBlending.attachmentCount = static_cast<uint32_t>(colorAttachmentRefs.size());
	std::vector<VkPipelineColorBlendAttachmentState> colorBlendAttachments = { pipelineInfos.colorBlendAttachment , pipelineInfos.colorBlendAttachment };
	pipelineInfos.colorBlending.pAttachments = colorBlendAttachments.data();
	PipelineBuilder::CreateGraphicsPipeline(geometryPassPipeline.pipeline, geometryPassPipeline.pipelineLayout, renderer->device, "GeometryPassVert.spv", "GeometryPassFrag.spv", geometryRenderPass, desc_set, pipelineInfos);

	//Create attachments & framebuffer
	CreateG_BufferResources();

	//Create Sampler
	VkSamplerCreateInfo samplerInfo = Initializer::InitSamplerCreateInfo();
	samplerInfo.minFilter = VK_FILTER_NEAREST;
	samplerInfo.magFilter = VK_FILTER_NEAREST;
	samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	samplerInfo.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK;
	SamplerBuilder::CreateSampler(renderer->device, g_ColorSampler, samplerInfo);
}

void RecordG_Buffer(int currentFrame, VkCommandBuffer commandBuffer) {
	//render
	std::vector<VkClearValue> clearValues(3);
	clearValues[0].color = { {0,0,0, 1.0f} };
	clearValues[1].color = { {0,0,0, 1.0f} };
	clearValues[2].depthStencil = { 1.0f, 0 };
	VkExtent2D extent = renderer->GetSwapChainExtent();
	InitDrawFunc(clearValues, extent, geometryRenderPass, G_Buffer.GetCurrentFrameBuffer(currentFrame), commandBuffer, geometryPassPipeline.pipeline);
	vkCmdSetDepthBias(commandBuffer, 1.25f, 0.0f, 1.75f);

	vert_ubo.view = mainCamera.GetViewMat();
	vert_ubo.proj = mainCamera.GetProjMat(extent.width, extent.height);
	vert_ubo.proj[1][1] *= -1;
	vert_ubo.cameraPos = glm::vec4(mainCamera.position, 0.0f);
	vert_ubo.lightDir = glm::vec4(sun.direction, 0.0f);
	memcpy(geometryVertUniforBuffer.buffersMapped[currentFrame], &vert_ubo, sizeof(vert_ubo));
	vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, geometryPassPipeline.pipelineLayout, 0, 1, &geometryDescriptorSet.descriptorSets[currentFrame], 0, nullptr);
	vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, geometryPassPipeline.pipelineLayout, 1, 1, &renderer->texDescriptorSets[currentFrame], 0, nullptr);
	DrawScene(commandBuffer, geometryPassPipeline.pipelineLayout, renderer->texDescriptorSets[currentFrame], g_ColorSampler);
	vkCmdEndRenderPass(commandBuffer);
}

void CreateSSAOResources() {
	//Create SSAO Texture
	VkExtent2D extent = renderer->GetSwapChainExtent();
	ssaoTexture.Create(extent.width, extent.height, VK_FORMAT_R32_SFLOAT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
	//Create SSAO FrameBuffer
	std::vector<VkImageView>attachment = { ssaoTexture.textureImageView };
	ssaoFrameBuffer.SetUp(ssaoTexture.textureSize, attachment, ssaoRenderPass);
}
void PrepareSSAO() {
	std::uniform_real_distribution<float> randomFloats(0.0, 1.0);
	std::default_random_engine generator;
	//Create ssao kernel
	for (int i = 0; i < kernelSize; i++) {
		glm::vec3 sample = glm::vec3(randomFloats(generator) * 2.0 - 1.0f, randomFloats(generator) * 2.0 - 1.0f, randomFloats(generator));
		sample = glm::normalize(sample);
		sample *= randomFloats(generator);
		float scale = (float)i / kernelSize;
		scale = glm::mix(0.1, 1.0, scale * scale);
		sample *= scale;
		ssaoFragUBO.ssao_kernel.push_back(glm::vec4(sample, 0.0f));
	}

	//Create ssaoNoise Texture

	std::vector<glm::vec4> ssaoNoise;
	for (unsigned int i = 0; i < 16; i++) {
		glm::vec3 noise(randomFloats(generator) * 2.0f - 1.0f, randomFloats(generator) * 2.0f - 1.0f, 0.0f); // roate around z-axis(in tangent space)
		ssaoNoise.push_back(glm::vec4(noise, 0.0f));
	}
	noiseTexture.Create(4, 4, VK_FORMAT_R32G32B32A32_SFLOAT, VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, ssaoNoise.data());

	//Create NoiseTexture sampler
	VkSamplerCreateInfo samplerInfo = Initializer::InitSamplerCreateInfo();
	samplerInfo.minFilter = VK_FILTER_NEAREST;
	samplerInfo.magFilter = VK_FILTER_NEAREST;
	samplerInfo.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK;
	SamplerBuilder::CreateSampler(renderer->device, noiseTextureSampler, samplerInfo);

	//Create SSAO Pipeline
	PipelineBuilder::RenderPassCreateInfos info{};
	VkAttachmentDescription colorAttachment = Initializer::InitAttachmentDescription(VK_FORMAT_R32_SFLOAT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ATTACHMENT_STORE_OP_STORE);
	info.attachmentDescriptors.push_back(colorAttachment);
	VkAttachmentReference colorAttachmentRef{};
	colorAttachmentRef.attachment = 0;
	colorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

	info.subpasses.emplace_back();
	info.subpasses[0].pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
	info.subpasses[0].colorAttachmentCount = 1;
	info.subpasses[0].pColorAttachments = &colorAttachmentRef;

	info.dependencies.emplace_back();
	info.dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
	info.dependencies[0].dstSubpass = 0;
	info.dependencies[0].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	info.dependencies[0].srcAccessMask = 0;
	info.dependencies[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	info.dependencies[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

	PipelineBuilder::CreateRenderPass(ssaoRenderPass, renderer->device, info);

	//Create fragment Shader Unoform buffer
	VkDeviceSize bufferSize = ssaoFragUBO.GetBufferSize();
	ssaoFragUniformBuffer.Resize(MAX_FRAMES_IN_FLIGHT);
	for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
		Utils::CreateBuffer(renderer->device, renderer->physicalDevice, bufferSize, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, ssaoFragUniformBuffer.buffers[i], ssaoFragUniformBuffer.buffersMemory[i]);
		vkMapMemory(renderer->device, ssaoFragUniformBuffer.buffersMemory[i], 0, bufferSize, 0, &ssaoFragUniformBuffer.buffersMapped[i]); //persistent mapping
	}

	//Create DescriptorSet
	VkDescriptorSetLayoutBinding frag_UBOLayoutBinding = Initializer::InitDescriptorSetLayoutBinding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT);
	std::vector<VkDescriptorSetLayoutBinding> bindings = { frag_UBOLayoutBinding };
	uint32_t bindingOffset = static_cast<uint32_t>(bindings.size());
	for (int i = 0; i < 4; i++) {
		VkDescriptorSetLayoutBinding binding = Initializer::InitDescriptorSetLayoutBinding(bindingOffset + i, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT);
		bindings.push_back(binding);
	}

	std::vector<VkDescriptorPoolSize> poolsizes(2);
	poolsizes[0].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
	poolsizes[0].descriptorCount = MAX_FRAMES_IN_FLIGHT;
	poolsizes[1].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
	poolsizes[1].descriptorCount = MAX_FRAMES_IN_FLIGHT * 4;

	DescriptorBuilder::CreateDescriptorSets(
		renderer->device,
		ssaoDescriptorSet.descriptorLayout,
		static_cast<uint32_t>(bindings.size()),
		bindings.data(),
		ssaoDescriptorSet.descriptorPool,
		static_cast<uint32_t>(poolsizes.size()),
		poolsizes.data(),
		ssaoDescriptorSet.descriptorSets);

	for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
		VkDescriptorBufferInfo fragBufferInfo = Initializer::InitDescriptorBufferInfo(ssaoFragUniformBuffer.buffers[i], bufferSize);
		VkWriteDescriptorSet descriptorWrites = Initializer::InitWriteDescriptorSet(ssaoDescriptorSet.descriptorSets[i], 0, 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, &fragBufferInfo);
		vkUpdateDescriptorSets(renderer->device, 1, &descriptorWrites, 0, nullptr);
		ssaoFragUBO.CopyTo(ssaoFragUniformBuffer.buffersMapped[i]);
	}
	//Create SSAO Pipeline
	std::vector<VkDescriptorSetLayout>descSet = { ssaoDescriptorSet.descriptorLayout };
	PipelineBuilder::PipelineCreateInfos pipelineInfo{};
	pipelineInfo.depthStencil.depthTestEnable = VK_FALSE;
	pipelineInfo.depthStencil.depthWriteEnable = VK_FALSE;

	PipelineBuilder::CreateGraphicsPipeline(ssaoPipeline.pipeline, ssaoPipeline.pipelineLayout, renderer->device, "SSAO_Vert.spv", "SSAO_Frag.spv", ssaoRenderPass, descSet, pipelineInfo);

	//Create SSAO Attachments & framebuffer
	CreateSSAOResources();

	samplerInfo = Initializer::InitSamplerCreateInfo();
	samplerInfo.minFilter = VK_FILTER_NEAREST;
	samplerInfo.magFilter = VK_FILTER_NEAREST;
	samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	SamplerBuilder::CreateSampler(renderer->device, ssaoTextureSampler, samplerInfo);

}

void CreateSSAOTexture(int currentFrame, VkCommandBuffer CommandBuffer) {
	std::vector<VkClearValue> clearValues(2);
	clearValues[0].color = { {0,0,0, 1.0f} };
	VkExtent2D extent = renderer->GetSwapChainExtent();
	InitDrawFunc(clearValues, extent, ssaoRenderPass, ssaoFrameBuffer.GetCurrentFrameBuffer(currentFrame), CommandBuffer, ssaoPipeline.pipeline);
	VkDescriptorSet desc_set = ssaoDescriptorSet.descriptorSets[currentFrame];
	ssaoFragUBO.width = extent.width;
	ssaoFragUBO.height = extent.height;
	ssaoFragUBO.projection = mainCamera.GetProjMat(extent.width, extent.height);
	ssaoFragUBO.projection[1][1] *= -1;
	ssaoFragUBO.CopyTo(ssaoFragUniformBuffer.buffersMapped[currentFrame]);
	g_Position.Bind(CommandBuffer, desc_set, 1, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, g_ColorSampler);
	g_Normal.Bind(CommandBuffer, desc_set, 2, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, g_ColorSampler);
	noiseTexture.Bind(CommandBuffer, desc_set, 3, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, noiseTextureSampler);
	vkCmdBindDescriptorSets(CommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, ssaoPipeline.pipelineLayout, 0, 1, &desc_set, 0, nullptr);
	PrimitiveMesh::RenderQuad(CommandBuffer, ssaoPipeline.pipelineLayout);
	vkCmdEndRenderPass(CommandBuffer);
}

void CreateSSAOBlurResources() {
	//Create ssao_blur Texture
	VkExtent2D extent = renderer->GetSwapChainExtent();
	ssaoBlurTexture.Create(extent.width, extent.height, VK_FORMAT_R32_SFLOAT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

	//Create ssao_blur framebuffer
	std::vector<VkImageView> attachments = { ssaoBlurTexture.textureImageView };
	ssaoBlurFrameBuffer.SetUp(ssaoBlurTexture.textureSize, attachments, ssaoBlurRenderPass, MAX_FRAMES_IN_FLIGHT);
}
void PrepareSSAOBlur() {

	//Create SSAO Blur Pipeline
	PipelineBuilder::RenderPassCreateInfos blurPassInfo{};
	VkAttachmentDescription blurColorAttachment = Initializer::InitAttachmentDescription(VK_FORMAT_R32_SFLOAT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ATTACHMENT_STORE_OP_STORE);
	blurPassInfo.attachmentDescriptors.push_back(blurColorAttachment);
	VkAttachmentReference blurColorAttachmentRef = {};
	blurColorAttachmentRef.attachment = 0;
	blurColorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
	blurPassInfo.subpasses.push_back(Initializer::InitSubpassDescription(1, &blurColorAttachmentRef));
	blurPassInfo.dependencies.push_back(Initializer::InitSubpassDependency());
	PipelineBuilder::CreateRenderPass(ssaoBlurRenderPass, renderer->device, blurPassInfo);

	//create DescriptorSet
	VkDescriptorSetLayoutBinding binding = Initializer::InitDescriptorSetLayoutBinding(0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT);
	VkDescriptorPoolSize poolSize{};
	poolSize.descriptorCount = MAX_FRAMES_IN_FLIGHT;
	poolSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
	DescriptorBuilder::CreateDescriptorSets(
		renderer->device,
		ssaoBlurDescriptorset.descriptorLayout,
		1,
		&binding,
		ssaoBlurDescriptorset.descriptorPool,
		1,
		&poolSize,
		ssaoBlurDescriptorset.descriptorSets,
		MAX_FRAMES_IN_FLIGHT
	);

	std::vector<VkDescriptorSetLayout> blurDesc_set = { ssaoBlurDescriptorset.descriptorLayout };
	PipelineBuilder::PipelineCreateInfos blurPipelineInfo{};
	blurPipelineInfo.depthStencil.depthTestEnable = VK_FALSE;
	blurPipelineInfo.depthStencil.depthWriteEnable = VK_FALSE;
	PipelineBuilder::CreateGraphicsPipeline(
		ssaoBlurPipeline.pipeline,
		ssaoBlurPipeline.pipelineLayout,
		renderer->device,
		"SSAO_Blur_Vert.spv",
		"SSAO_Blur_Frag.spv",
		ssaoBlurRenderPass,
		blurDesc_set,
		blurPipelineInfo);

	//Create SSAO Blur Resources
	CreateSSAOBlurResources();

}
void BlurSSAOTexture(int currentFrame, VkCommandBuffer CommandBuffer) {
	std::vector<VkClearValue> clearValues(2);
	clearValues[0].color = { {0,0,0, 1.0f} };
	VkExtent2D extent = renderer->GetSwapChainExtent();
	InitDrawFunc(clearValues, extent, ssaoBlurRenderPass, ssaoBlurFrameBuffer.GetCurrentFrameBuffer(currentFrame), CommandBuffer, ssaoBlurPipeline.pipeline);
	VkDescriptorSet desc_set = ssaoBlurDescriptorset.descriptorSets[currentFrame];
	ssaoTexture.Bind(CommandBuffer, desc_set, 0, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, ssaoTextureSampler);
	vkCmdBindDescriptorSets(CommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, ssaoBlurPipeline.pipelineLayout, 0, 1, &desc_set, 0, nullptr);
	PrimitiveMesh::RenderQuad(CommandBuffer, ssaoBlurPipeline.pipelineLayout);
	vkCmdEndRenderPass(CommandBuffer);
}

void RecreateResources() {
	vkDeviceWaitIdle(renderer->device);
	CleanResources();
	CreateG_BufferResources();
	CreateSSAOResources();
	CreateSSAOBlurResources();
}
void drawFunc(VkCommandBuffer commandBuffer, VkFramebuffer framebuffer, uint32_t currentFrame) {
	//ShadowMap
	CreateShadowMap(currentFrame, commandBuffer);
	RecordG_Buffer(currentFrame, commandBuffer);
	CreateSSAOTexture(currentFrame, commandBuffer);
	BlurSSAOTexture(currentFrame, commandBuffer);
	Renderer* renderer = Renderer::GetInstance();
	if (renderer == nullptr) return;

	VkExtent2D swapChainExtent = renderer->GetSwapChainExtent();
	std::vector<VkClearValue> clearValues(2);
	clearValues[0].color = { {0.5,0.9,1.0, 1.0f} };
	clearValues[1].depthStencil = { 1.0f, 0 };
	InitDrawFunc(clearValues, swapChainExtent, renderer->GetRenderPass(), framebuffer, commandBuffer, renderer->GetPipeline());

	VkDescriptorSet descriptorSet = renderer->GetDescriptorSet(currentFrame);

	//update vertex ubo

	vert_ubo.view = mainCamera.GetViewMat();
	vert_ubo.proj = mainCamera.GetProjMat(swapChainExtent.width, swapChainExtent.height);
	vert_ubo.proj[1][1] *= -1;
	vert_ubo.cameraPos = glm::vec4(mainCamera.position, 0.0f);
	vert_ubo.lightDir = glm::vec4(sun.direction, 0.0f);
	renderer->UpdateVertexUniformBuffer(currentFrame, vert_ubo);

	//update fragment ubo
	frag_ubo.ssaoEnabled = ssaoEnabled;
	renderer->UpdateFragUniformBuffer(currentFrame, frag_ubo);

	//bind Global Texture
	VkDescriptorImageInfo shadowMapInfo = Initializer::InitDescriptorImageInfo(VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL, shadowMap.textureImageView, shadowSampler);
	VkWriteDescriptorSet write = Initializer::InitWriteDescriptorSet(descriptorSet, 2, 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, nullptr, &shadowMapInfo);
	vkUpdateDescriptorSets(renderer->device, 1, &write, 0, nullptr);
	ssaoBlurTexture.Bind(commandBuffer, descriptorSet, 3, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, ssaoTextureSampler);

	//Write here
	vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, renderer->GetPipelineLayout(), 0, 1, &descriptorSet, 0, nullptr);
	//bind texture
	vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, renderer->GetPipelineLayout(), 1, 1, &renderer->texDescriptorSets[currentFrame], 0, nullptr);
	DrawScene(commandBuffer, renderer->GetPipelineLayout(), renderer->texDescriptorSets[currentFrame], renderer->GetDefaultSampler());
}
#pragma endregion

#pragma region Input Callbacks
void ProcessInput(unordered_set<Qt::Key> buffer, float deltaTime) {
	CAMERA_MOVERMENT type = CAMERA_MOVERMENT::NONE;
	for (auto key : buffer) {
		switch (key)
		{
		case Qt::Key::Key_W:
			type = CAMERA_MOVERMENT::FORWARD;
			break;
		case Qt::Key::Key_S:
			type = CAMERA_MOVERMENT::BACK;
			break;
		case Qt::Key::Key_A:
			type = CAMERA_MOVERMENT::LEFT;
			break;
		case Qt::Key::Key_D:
			type = CAMERA_MOVERMENT::RIGHT;
			break;
		case Qt::Key::Key_E:
			type = CAMERA_MOVERMENT::UP;
			break;
		case Qt::Key::Key_Q:
			type = CAMERA_MOVERMENT::DOWN;
			break;
		default:
			break;
		}
		mainCamera.ProcessKeyInput(type, deltaTime);
	}
}

void mouse_Callback(Qt::MouseButton btn, double xPos_in, double yPos_in) {
	if (btn == Qt::MouseButton::RightButton) {
		mainCamera.ProcessMouseMove(static_cast<float>(xPos_in), static_cast<float>(yPos_in));
	}
	else {
		mainCamera.firstMove = true;
	}
}
#pragma endregion

void initUI(MainWindow* mainUI) {
	mainUI->AddFSlider("w_light", &frag_ubo.dirLight.w_Light, 0.001f, 0.08f, 5);
	mainUI->AddCheckBox("SSAO", &ssaoEnabled);
	mainUI->resize(1200, 800);

	mainUI->show();
}

void Init() {
	if (!glfwInit()) {
		printf("Fail glfwInit\n");
		exit(EXIT_FAILURE);
	}
	//init window
	window = new VulkanWindow();
	mainUI = new MainWindow(window);
	initUI(mainUI);

	//set custom function
	RendererCustomFuncs funcs;
	funcs.checkSuitableDeviceFunc = isDeviceSuitable;
	funcs.setPhysicalDeviceFeaturesFunc = SetPhysicalDeviceFeatures;
	funcs.checkSwapSurfaceFormatFunc = CheckSwapSurfaceSupport;
	funcs.checkSwapPresentModeFunc = CheckSwapPresentMode;
	funcs.renderFunc = drawFunc;
	funcs.reCreateResourcesFunc = RecreateResources;
	renderer = Renderer::GetInstance(window, &funcs);
	window->SetRenderer(renderer);
	window->SetKeyProcessCallback(ProcessInput);
	window->SetMouseCallback(mouse_Callback);
}


void RunPrepareFunctions() {
	PrepareShadowMap();
	PrepareG_Buffer();
	PrepareSSAO();
	PrepareSSAOBlur();
}

int main(int argc, char* argv[])
{

	QApplication app(argc, argv);

	Init();
	//model.LoadModel(renderer, "Assets/lubricant_spray_4k.gltf/lubricant_spray_4k.gltf");
	model.LoadModel(renderer, "Assets/sofa_03_4k.gltf/sofa_03_4k.gltf");
	pos = mainCamera.position + 0.5f * mainCamera.Front;
	model.SetPosition(pos);
	plane = PrimitiveMesh::CreateQuad();
	plane.SetPosition(0.0, 0.0f, 0.0f);
	cloth = new Cloth(0.2, 0.2);
	cloth->SetPosition(pos + vec3(0.0f, 0.3f, -0.2f));
	sun.direction = glm::vec3(-1.0f, -0.5f, 0.5f);
	sun.intensity = 2.0f;
	frag_ubo.dirLight = sun;
	window->mainCamera = &mainCamera;
	RunPrepareFunctions();
	app.exec();
	vkDeviceWaitIdle(renderer->device);
	Clean(renderer);
	glfwTerminate();
	return 0;

}

