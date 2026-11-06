#pragma once
#include "driver.hpp"
#include "backends/gpu_resource.hpp"

namespace gfx {
	
	template <typename T>
	class IBuffer : public IGpuResource {
	public:
		~IBuffer() override = default;
		
		virtual T* operator[](const size_t idx) = 0;
		virtual const T* operator[](const size_t idx) const = 0;
		
		virtual void allocate(const size_t element_count, bool force_reallocation = false) = 0;
		
		[[nodiscard]] virtual T* data() = 0;
		[[nodiscard]] virtual const T* data() const = 0;

		[[nodiscard]] virtual size_t get_size() const = 0;
		[[nodiscard]] virtual size_t get_element_size() const = 0;
		[[nodiscard]] virtual size_t get_element_count() const = 0;
	};
	
	class Buffer : public IBuffer<u8> {
	public:
		using TElement = u8;
		explicit Buffer(const gfx::BufferDescriptor &buffer_descriptor);
		void free() override;
		void queue_free() override;
		[[nodiscard]] bool is_valid() const override;
		[[nodiscard]] RID get_subresource(int subresource) const override;
		[[nodiscard]] int get_subresource_count() const override;
		TElement* operator[](const size_t idx) override;
		const TElement* operator[](const size_t idx) const override;
		void allocate(const size_t element_count, bool force_reallocation = false) override;
		[[nodiscard]] TElement* data() override;
		[[nodiscard]] const TElement* data() const override;
		[[nodiscard]] size_t get_size() const override;
		[[nodiscard]] size_t get_element_size() const override;
		[[nodiscard]] size_t get_element_count() const override;
	private:
		size_t size_ = 0;
		RID buffer_ = 0;
	};
	
#ifdef TYPED_GPU_BUFFERS
	template <typename T>
	class TypedBuffer : public IBuffer<T> {
	public:
		TypedBuffer() = default;
		void free() override;
		void queue_free() override;
		[[nodiscard]] bool is_valid() const override;
		[[nodiscard]] RID get_subresource(int subresource) const override;
		[[nodiscard]] int get_subresource_count() const override;
		T * operator[](const size_t idx) override;
		const T* operator[](const size_t idx) const override;
		void allocate(const size_t element_count) override;
		[[nodiscard]] T * data() override;
		[[nodiscard]] const T * data() const override;
		[[nodiscard]] size_t get_size() const override;
		[[nodiscard]] size_t get_element_size() const override;
		[[nodiscard]] size_t get_element_count() const override;
	};

	template <typename T>
	void TypedBuffer<T>::free() {
		Buffer::free();
	}
	
	template <typename T>
	void TypedBuffer<T>::queue_free() {
		Buffer::queue_free();
	}
	
	template <typename T>
#endif
}
