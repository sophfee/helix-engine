#pragma once

#include "types.hpp"
#include <vulkan/vulkan.hpp>
#include <vma/vk_mem_alloc.hpp>

namespace gfx::vulkan {
	class DescriptorHeap {
	public:
		struct Blob {
			u8* data;
			std::size_t size;
		};
		
		DescriptorHeap(const vk::Device &device, const vk::PhysicalDevice &physical_device);
		[[nodiscard]] UniquePtr<Blob> make_blob(const vk::ImageViewCreateInfo &image_view_create_info, vk::ImageLayout layout) const;
		
	private:
		vk::Device device_;
		vk::PhysicalDevice physical_device_;
		
		vk::Buffer buffer_;
		vma::Allocation allocation_;
		
		vk::PhysicalDeviceDescriptorHeapPropertiesEXT properties;
	};
}
