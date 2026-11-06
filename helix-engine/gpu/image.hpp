#pragma once
#include "math.hpp"
#include "types.hpp"
#include "backends/gpu_resource.hpp"

namespace gfx {
	enum class Format;
	enum class ImageType;

	template <typename T> constexpr T calculate_mip_levels(T width, T height, T depth) {
		T max_dim = std::max({width, height, depth});
		return static_cast<T>(std::floor(std::log2(max_dim))) + 1;
	}

	/**
	 * \brief An image on the GPU. For Vulkan, this helper class wraps both Images and Image Views into one.
	 */
	class Image : public IGpuResource {
	public:
		enum class Flags {
			eNone = 0,
			eAttachment = 1
		};
		
		Image();
		Image(const char* name, u32 size, Optional<ImageType> type, Format format, bool mipmaps, Flags flags = Flags::eNone);
		
		Image(const char* name, u32 width, u32 height, Optional<ImageType> type, Format format, bool mipmaps, Flags flags = Flags::eNone);
		Image(const char* name, uint2 size, Optional<ImageType> type, Format format, bool mipmaps, Flags flags = Flags::eNone);
		
		Image(const char* name, u32 width, u32 height, u32 depth, Optional<ImageType> type, Format format, bool mipmaps, Flags flags = Flags::eNone);
		Image(const char* name, uint3 size, Optional<ImageType> type, Format format, bool mipmaps, Flags flags = Flags::eNone);
		
		~Image() override;
		
		void free() override;
		void queue_free() override;
		
		[[nodiscard]] bool is_valid() const override;
		
		[[nodiscard]] RID get_subresource(int subresource) const override;
		[[nodiscard]] int get_subresource_count() const override;
		
	private:
		RID image_;
		RID image_view_;
	};
}
