#pragma once
#ifndef Texture_HPP
#define Texture_HPP
#include<iostream>
#include<stdexcept>
#include<string>
#include<stb_image.h>
#include "Tools/Utils.hpp"
#include "Renderer.h"

using namespace std;
struct PrimitiveMesh;

struct Texture{
	VkExtent2D textureSize = { 0,0 };
	uint32_t mipLevels = 1;
	VkImage textureImage = VK_NULL_HANDLE;
	VkImageView textureImageView = VK_NULL_HANDLE;
	VkDeviceMemory textureImageMemory = VK_NULL_HANDLE;
	string path = "";
public:
	Texture(const string& _path) :path(_path) {};
	Texture() {

	}

	void Clean() {
		Renderer* instance = Renderer::GetInstance();
		vkDestroyImageView(instance->device, textureImageView, nullptr);
		textureImageView = VK_NULL_HANDLE;
		vkDestroyImage(instance->device, textureImage, nullptr);
		textureImage = VK_NULL_HANDLE;
		vkFreeMemory(instance->device, textureImageMemory, nullptr);
	}
	void Create(int width, int height, VkFormat format, VkImageUsageFlags usages, VkImageAspectFlagBits flagBits, VkImageLayout nextLayout, void* data = nullptr) {
		textureSize.width = width;
		textureSize.height = height;
		if (textureImage != VK_NULL_HANDLE) {
			Clean();
		}
		Renderer* instance = Renderer::GetInstance();
		if (instance == nullptr) {
			std::cout << "renderer instance is nullptr! please create renderer instance  calling GetInstance(GlfwWindow, rendererCustomFuncs)!";
			return;
		}

		if (data != nullptr) usages = usages | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
		VkImageCreateInfo imageInfo = Initializer::InitImageCreateInfo(VK_IMAGE_TYPE_2D, width, height, 1, 1, format, VK_IMAGE_TILING_OPTIMAL, usages);
		Utils::CreateImage(instance->device, instance->physicalDevice, textureImage, textureImageMemory, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, imageInfo);
		if (data != nullptr) {

			int nChannels = Utils::GetTextureNChannels(format);
			VkDeviceSize imagesize = Utils::GetImageSize(width, height, nChannels, format);
			storeDataToImage(instance, format, width, height,imagesize, data);
		}
		textureImageView = Utils::CreateImageView(instance->device, textureImage, format, VK_IMAGE_VIEW_TYPE_2D, flagBits);
		if(data == nullptr ){
			Utils::transitionImageLayout(instance->device, instance->commandPool, instance->graphicsQueue, textureImage, format, VK_IMAGE_LAYOUT_UNDEFINED, nextLayout, 1);
		}
	}
	void Load(const string& fn, bool sRGB = false, bool isHdr = false, bool genMipmap = true, VkImageTiling tiling = VK_IMAGE_TILING_OPTIMAL) {
		Renderer* renderer = Renderer::GetInstance();
		if (renderer == nullptr) {
			std::cout << "renderer instance is nullptr! please create renderer instance";
			return;
		}
		void* buf = nullptr;
		int width = 0, height = 0, nChannels = 0;
		//4채널이미지가 아니면 4채널로 만들어 줘야함 1채널과 3채널은 STBI_rgb_alpha를 쓰면 되는데 2채널은 따로 추가해줘야함
		stbi_set_flip_vertically_on_load(true);
		if (isHdr) {
			buf = (float*)stbi_loadf(fn.c_str(), &width, &height, &nChannels, STBI_rgb_alpha);
		}
		else {
			buf = (unsigned char*)stbi_load(fn.c_str(), &width, &height, &nChannels, STBI_rgb_alpha);
		}

		if (buf) {
			cout << fn << " image load success! width : " << width << " height : " << height << " channels : " << nChannels << std::endl;
		}
		else {
			throw std::runtime_error("failed to load texture image!");
		}
		VkFormat format = Utils::GetTextureFormat(sRGB, isHdr, nChannels);
		mipLevels = genMipmap ? static_cast<uint32_t>(std::floor(std::log2(std::max(width, height)))) + 1 : 1;
		
		VkDeviceSize imageSize = Utils::GetImageSize(width , height , 4, format);
		//staging buffer
		VkBuffer stagingBuffer;
		VkDeviceMemory stagingBufferMemory;
		Utils::CreateBuffer(renderer->device, renderer->physicalDevice, imageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, 
			stagingBuffer, stagingBufferMemory
		);
		void* data;
		vkMapMemory(renderer->device, stagingBufferMemory, 0, imageSize, 0, &data);
		memcpy(data, buf, static_cast<size_t>(imageSize));
		vkUnmapMemory(renderer->device, stagingBufferMemory);
		stbi_image_free(buf);
		VkImageCreateInfo imageInfo = Initializer::InitImageCreateInfo(VK_IMAGE_TYPE_2D,static_cast<uint32_t>(width), static_cast<uint32_t>(height),1,mipLevels,format,tiling,
			VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT);  //to generate mipmap add VK_IMAGE_USAGE_TRANSFER_SRC_BUT to usage flags
		Utils::CreateImage(renderer->device, renderer->physicalDevice, textureImage, textureImageMemory, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, imageInfo);
		//to generate mipmap, change VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL to VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL.
		Utils::transitionImageLayout(renderer->device, renderer->commandPool, renderer->graphicsQueue, textureImage, format, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, mipLevels);
		copyBufferToImage(renderer->device, renderer->commandPool, renderer->graphicsQueue, stagingBuffer, textureImage, static_cast<uint32_t>(width), static_cast<uint32_t>(height));
		generateMipmaps(renderer->device, renderer->commandPool, renderer->graphicsQueue, renderer->physicalDevice, textureImage, format, width, height, mipLevels);
		vkDestroyBuffer(renderer->device, stagingBuffer, nullptr);
		vkFreeMemory(renderer->device, stagingBufferMemory, nullptr);

		//create texture image view
		textureImageView = Utils::CreateImageView(renderer->device, textureImage, format, VK_IMAGE_VIEW_TYPE_2D, VK_IMAGE_ASPECT_COLOR_BIT, mipLevels);
	}
	void Show(VkCommandBuffer commandBuffer, uint32_t currentFrame, VkSampler sampler = VK_NULL_HANDLE, VkImageLayout imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
	void Bind(VkCommandBuffer commandBuffer, VkDescriptorSet descriptorSet, uint32_t dstBinding, VkImageLayout imagelayout, VkSampler sampler);

private:

inline void copyBufferToImage(VkDevice device, VkCommandPool commandPool, VkQueue submitQueue, VkBuffer buffer, VkImage image, uint32_t width, uint32_t height, uint32_t depth = 1) {
	VkCommandBuffer commandbuffer = Utils::BeginSingleTimeCommand(device, commandPool);
	VkBufferImageCopy region = Initializer::InitBufferImageCopy(0, 0, 0, VK_IMAGE_ASPECT_COLOR_BIT, { 0,0,0 }, { width,height,depth});
	vkCmdCopyBufferToImage(
		commandbuffer,
		buffer,
		image,
		VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
		1,
		&region
	);
	Utils::EndSingleTimeCommand(device, commandPool, submitQueue, commandbuffer);
}

inline void storeDataToImage(Renderer* renderer, VkFormat format, int width, int height, VkDeviceSize imageSize, void* data, uint32_t miplevel = 1) {

	VkBuffer stagingBuffer;
	VkDeviceMemory stagingBufferMemory;
	Utils::CreateBuffer(renderer->device, renderer->physicalDevice, imageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, stagingBuffer, stagingBufferMemory);
	void* buf;
	vkMapMemory(renderer->device, stagingBufferMemory, 0, imageSize, 0, &buf);
	memcpy(buf, data, static_cast<size_t>(imageSize));
	vkUnmapMemory(renderer->device, stagingBufferMemory);
	Utils::transitionImageLayout(renderer->device, renderer->commandPool, renderer->graphicsQueue, textureImage, format, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, miplevel);
	copyBufferToImage(renderer->device, renderer->commandPool, renderer->graphicsQueue, stagingBuffer, textureImage, width, height, miplevel);
	Utils::transitionImageLayout(renderer->device, renderer->commandPool, renderer->graphicsQueue, textureImage, format, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, miplevel);
	vkDestroyBuffer(renderer->device, stagingBuffer, nullptr);
	vkFreeMemory(renderer->device, stagingBufferMemory, nullptr);
}


inline void generateMipmaps(VkDevice device, VkCommandPool commandPool, VkQueue submitQueue, VkPhysicalDevice physicalDevice ,VkImage image, VkFormat imageFormat,int32_t width, int32_t height, uint32_t mipLevels) {
	VkFormatProperties formatProperties;
	vkGetPhysicalDeviceFormatProperties(physicalDevice, imageFormat, &formatProperties);
	if (!(formatProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT)) {
		throw std::runtime_error("texture image format dose not support linear bliting!");
		//other way is resizing the image using stb_image_resize.
	}
	VkCommandBuffer commandBuffer = Utils::BeginSingleTimeCommand(device, commandPool);

	VkImageMemoryBarrier barrier = Initializer::InitImageMemoryBarrier(image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,1);
	int32_t mipWidth = width;
	int32_t mipHeight = height;

	for (uint32_t i = 1; i < mipLevels; i++) {
		barrier.subresourceRange.baseMipLevel = i - 1;
		barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
		barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
		barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
		vkCmdPipelineBarrier(
			commandBuffer, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0,
			0, nullptr,
			0, nullptr,
			1, &barrier
		);
		VkImageBlit blit = Initializer::InitImageBlit({ 0,0,0 }, { mipWidth, mipHeight,1 }, { 0,0,0 }, {mipWidth > 1 ? mipWidth / 2 : 1, mipHeight > 1 ? mipHeight / 2 : 1 , 1},i - 1, i);
		vkCmdBlitImage(commandBuffer,
			image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
			image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
			1, &blit,
			VK_FILTER_LINEAR
		);
		barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
		barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
		barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
		vkCmdPipelineBarrier(commandBuffer,
			VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0,
			0, nullptr,
			0, nullptr,
			1, &barrier
		);
		if (mipWidth > 1) mipWidth /= 2;
		if (mipHeight > 1) mipHeight /= 2;
	}
	// last mip level layout transition
	barrier.subresourceRange.baseMipLevel = mipLevels - 1;
	barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
	barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
	barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
	vkCmdPipelineBarrier(commandBuffer,
		VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0,
		0, nullptr,
		0, nullptr,
		1, &barrier
	);
	Utils::EndSingleTimeCommand(device, commandPool, submitQueue, commandBuffer);
}

};

#endif // !Texture_HPP

