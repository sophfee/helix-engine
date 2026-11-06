#include "buffer.hpp"

#include "driver.hpp"

using namespace gfx;

Buffer::Buffer(const gfx::BufferDescriptor &buffer_descriptor) {
	IGpuDriver *driver = GraphicsSystem::get_driver();
	buffer_ = driver->create_buffer(buffer_descriptor);
	size_ = buffer_descriptor.size;
}

void Buffer::free() {
	IGpuDriver *driver = GraphicsSystem::get_driver();
	driver->destroy_buffer(buffer_);
}

void Buffer::queue_free() {
	free();
}

bool Buffer::is_valid() const {
	return buffer_.valid();
}

RID Buffer::get_subresource(int subresource) const {
	assert(subresource == 0 && "Buffer has no subresources.");
	return buffer_;
}

int Buffer::get_subresource_count() const {
	return 0; // No subresources.
}

Buffer::TElement *Buffer::operator[](const size_t idx) {
	return data() + idx * sizeof(TElement);
}

const Buffer::TElement *Buffer::operator[](const size_t idx) const {
	return data() + idx * sizeof(TElement);
}

void Buffer::allocate(const size_t element_count, bool force_reallocation) {
	using enum AllocationHint;
	using enum MemoryUsage;
	
	if (size_ > element_count && !force_reallocation) return;
	if (is_valid()) free();

	IGpuDriver *driver = GraphicsSystem::get_driver();
	const BufferDescriptor desc{
		.label = std::format("Buffer<{}>", reinterpret_cast<u64>(this)),
		.size = element_count,
		.usage = BitFlag(BufferUsage::eStorage | BufferUsage::eTransferSrc | BufferUsage::eTransferDst),
		.memory_usage = BitFlag(eAuto),
		.allocation_hints = BitFlag(eMapped | eHostSequentialWrite | eHostAccessRandom)
	};
	buffer_ = driver->create_buffer(desc);
	size_ = element_count;
}

Buffer::TElement *Buffer::data() {
	IGpuDriver *driver = GraphicsSystem::get_driver();
	return static_cast<TElement*>(driver->get_mapped_data(buffer_));
}

const Buffer::TElement* Buffer::data() const {
	IGpuDriver *driver = GraphicsSystem::get_driver();
	return static_cast<const Buffer::TElement*>(driver->get_mapped_data(buffer_));
}

size_t Buffer::get_size() const {
	return size_;
}

size_t Buffer::get_element_size() const {
	return sizeof(TElement);
}

size_t Buffer::get_element_count() const {
	return size_;
}
