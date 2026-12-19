#include "vulkan_descriptor_heap_helper.hpp"

#include "util.hpp"

using namespace gfx::vulkan;

DescriptorHeap::DescriptorHeap(const vk::Device &device, const vk::PhysicalDevice &physical_device) :
	device_(device), physical_device_(physical_device) {
	vk::PhysicalDeviceProperties2 properties2 = vk::PhysicalDeviceProperties2();
	properties2.pNext = &properties;
	physical_device.getProperties2(&properties2);
}

UniquePtr<DescriptorHeap::Blob> DescriptorHeap::make_blob(const vk::ImageViewCreateInfo &image_view_create_info, vk::ImageLayout layout) const {
	const std::size_t size = aligned_size(properties.imageDescriptorSize, properties.imageDescriptorAlignment);
	UniquePtr<Blob> blob = std::make_unique<Blob>(Blob{
		.data = new u8[size],
		.size = size
	});
	
	vk::ImageDescriptorInfoEXT descriptor_info = vk::ImageDescriptorInfoEXT()
		.setPView(std::addressof(image_view_create_info))
		.setLayout(layout);
	
	vk::ResourceDescriptorInfoEXT info = vk::ResourceDescriptorInfoEXT()
		.setType(vk::DescriptorType::eSampledImage)
		.setData(vk::ResourceDescriptorDataEXT()
			.setPImage(&descriptor_info));
	
	vk::HostAddressRangeEXT range = vk::HostAddressRangeEXT()
		.setAddress(blob->data)
		.setSize(size);
	
	device_.writeResourceDescriptorsEXT({ info }, { range });
	
	return std::move(blob);
}
