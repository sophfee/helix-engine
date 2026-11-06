#include "image.hpp"

#include "driver.hpp"

using namespace gfx;

Image::Image() : image_(GraphicsSystem::get_driver()->create_image()) {
}

Image::Image(const char *name, const u32 size, const Optional<ImageType> type, const Format format, const bool mipmaps, const Flags flags) :
	Image(name, uint3(size, 1, 1), type.value_or(ImageType::e1D), format, mipmaps, flags) {
}

Image::Image(const char *name, const u32 width, const u32 height, const Optional<ImageType> type, const Format format, const bool mipmaps, const Flags flags) :
	Image(name, uint3(width, height, 1), type.value_or(ImageType::e2D), format, mipmaps, flags) {
}

Image::Image(const char *name, const uint2 size, const Optional<ImageType> type, const Format format, const bool mipmaps, const Flags flags) : 
	Image(name, uint3(size.x, size.y, 1), type.value_or(ImageType::e2D), format, mipmaps, flags) {
}

Image::Image(const char *name, const u32 width, const u32 height, const u32 depth, const Optional<ImageType> type, const Format format, const bool mipmaps, const Flags flags) : 
	Image(name, uint3(width, height, depth), type.value_or(ImageType::e3D), format, mipmaps, flags) {
}

Image::Image(const char* name, uint3 size, Optional<ImageType> type, Format format, bool mipmaps, Flags flags) {
	IGpuDriver* driver = GraphicsSystem::get_driver();
	ImageType image_type = type.value_or(ImageType::e2D);
	ImageDescriptor image_descriptor{
		.label = name,
		.format = format,
		.type = image_type,
		.samples = SampleCount::e1,
		.memory_usage = MemoryUsage::eAuto,
		.allocation_hints = AllocationHint::eNone,
		.initial_layout = ImageLayout::eUndefined,
		.size = size,
		.array_layers = 1,
		.mip_levels = mipmaps ? calculate_mip_levels(size.x, size.y, size.z) : 1
	};
	
	image_ = driver->create_image(image_descriptor);
	
	ImageViewType image_view_type;
	switch (image_type) {
	case ImageType::e1D:
		image_view_type = ImageViewType::e1D;
		break;
	case ImageType::e2D:
		image_view_type = ImageViewType::e2D;
		break;
	case ImageType::e3D:
		image_view_type = ImageViewType::e3D;
		break;
	case ImageType::eCube:
		image_view_type = ImageViewType::eCube;
		break;
	}
	
	ImageViewDescriptor image_view_descriptor{
		.label = name,
		.image = image_,
		.type = image_view_type,
		.format = format,
		.subresource = ImageSubresourceDescriptor{
			.base_mip_level = 0,
			.level_count = image_descriptor.mip_levels,
			.base_array_layer = 0,
			.layer_count = 1
		}
	};
	image_view_ = driver->create_image_view(image_view_descriptor);
}

Image::~Image() {
	Image::free();
}

void Image::free() {
	GraphicsSystem::get_driver()->destroy_image(image_);
}

/// NOT YET IMPLEMENTED
void Image::queue_free() {
	free();
}

bool Image::is_valid() const {
	return image_.valid();
}

/**
 * \brief For Images, the 0 index holds the RID for the image itself, and any subsequent subresource is an image view for that subresource in the order they are created.
 */
RID Image::get_subresource(const int subresource) const {
	if (subresource == 0) return image_;
	return GraphicsSystem::get_driver()->get_associated_image_view(image_, subresource - 1);
}

int Image::get_subresource_count() const {
	Vector<RID> _;
	return static_cast<int>(GraphicsSystem::get_driver()->get_associated_image_views(image_, _));
}
