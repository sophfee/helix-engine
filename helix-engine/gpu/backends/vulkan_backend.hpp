// ReSharper disable CppClangTidyClangDiagnosticPadded
#pragma once
#include "graphics_backend_concept.hpp"
#include <vulkan/vulkan.hpp>
#include <vma/vk_mem_alloc.hpp>


// Forward declarations
class DrawList;
class Window;

//#define VMA_DEBUG_LOG_FORMAT(format, ...) do { \
//	printf((format), __VA_ARGS__); \
//	printf("\n"); \
//} while(false)

//#define VMA_LEAK_LOG_FORMAT VMA_DEBUG_LOG_FORMAT

extern void vkResultCheckInner(VkResult result, const char* file, int line, const char* msg = nullptr);
#define vkCheck(RESULT, MESSAGE) vkResultCheckInner(RESULT, __FILE__ + 64, __LINE__, MESSAGE)

namespace vulkan {
	
	struct BufferStorage {
		vk::Buffer buffer;
		vma::Allocation allocation;
		bool is_allocated = false;
	};

	struct ImageViewStorage {
		vk::ImageView image_view;
		RID image;
		vk::ImageViewCreateInfo create_info; // used for descriptor_heaps
		u8 descriptor_blob[128]; // 128 for compatability, idk the biggest size is
	};
	struct ImageStorage {
#ifdef _DEBUG
		String name;
#endif
		vk::Image image;
		vma::Allocation allocation;
		gfx::ImageType image_type;
		gfx::Format format;
		gfx::ImageLayout layout;
		BitFlag<gfx::Access> access;
		BitFlag<gfx::PipelineStage> stage;
		u32 level_count;
		u32 layer_count;
		uint3 size;
		Vector<SlotPool<ImageViewStorage>::Handle> associated_views;
	};
	
	struct ImageTransferStorage {
		vk::Fence fence;
		vk::CommandBuffer command_buffer;
		vk::CommandPool owning_pool;
	};
	
	struct GpuMaterialStorage {
		uint2 albedo;
		uint2 normal;
		uint2 orm;
		uint2 extra;
	};
	
	struct CpuMaterialStorage {
		RID buffer;
		UnorderedMap<String, RID> textures;
		UnorderedMap<String, u32> bindings;
	};
	
	struct MeshStorage {
		struct CpuStagingData {
			Vector<gfx::Vertex> vertices;
			Vector<u32> indices;
		};
		struct GpuMeshStorage {
			vk::DeviceAddress material;
			vk::DeviceAddress vertices;
			vk::DeviceAddress indices;
			u32 index_count;
		};
		UniquePtr<CpuStagingData> staging_data;
		RID material;
		RID buffer;
		Size vertex_offset;
		Size vertex_count;
		Size index_offset;
		Size index_count;
		vk::DeviceAddress buffer_address;
		GpuMeshStorage* mapped_address;
	};
	
	struct GpuMeshArrayStorage {
		u32 mesh_count;
		u32 padding;
		vk::DeviceAddress array_of_meshes;
	};
	
	struct CpuMeshArrayStorage {
		Vector<RID> meshes;
		RID buffer;
	};
	
	constexpr auto draw_batch_capacity = 1024;
	
	struct CpuDrawBatchItem {
		
		float4x4 model;
		/**
		 * \brief <code>float3x4</code> is better for memory alignment as <code>float3x3 == 9 * 4 == 36 bytes</code> which is a 4-byte alignment,
		 * generally matrices should be on a 16-byte alignment, which <code>float3x4</code> is. 
		 */
		float3x4 normal;
		float2 padding;
		RID mesh_array;
	};
	
	struct GpuDrawBatchItem {
		float4x4 model;
		/**
		 * \brief <code>float3x4</code> is better for memory alignment as <code>float3x3 == 9 * 4 == 36 bytes</code> which is a 4-byte alignment,
		 * generally matrices should be on a 16-byte alignment, which <code>float3x4</code> is. 
		 */
		float3x4 normal;
		float2 padding;
		vk::DeviceAddress mesh_array;
	};
	
	struct GpuDrawBatchStorage {
		VkDrawIndirectCommand indirect_commands[draw_batch_capacity * 16];
		GpuDrawBatchItem items[draw_batch_capacity];
		uint2 draw_id_to_item_and_mesh_array[draw_batch_capacity * 16];
		u32 command_count;
	};
	
	struct CpuDrawBatchStorage {
		SlotPool<CpuDrawBatchItem> items;
		RID buffer, resource_heap, sampler_heap;
		Size resource_heap_reserved_range_offset;
		Size resource_heap_reserved_range_size;
		Size resource_heap_size;
		Size sampler_heap_reserved_range_offset;
		Size sampler_heap_reserved_range_size;
		Size sampler_heap_size;
		GpuDrawBatchStorage* mapped_address;
	};
	
	struct ShaderStorage {
		vk::ShaderModule shader_module;
		vk::ShaderEXT shader_ext;
	};
	
	struct CommandBufferStorage {
		vk::CommandBuffer command_buffer;
		Optional<RID> connected_surface;
		
		bool rendering = false;
		Vector<RID> color_attachments_image_views;
		RID depth_attachment_image_view;
		RenderingDescriptor rendering_descriptor;
	};
	
	struct SurfaceStorage {
		vk::SurfaceKHR surface;
		vk::SwapchainKHR swapchain = VK_NULL_HANDLE;
		gfx::Format color_format;
		gfx::Format depth_format;
		mutable vk::Extent2D extent;
		IWindow* window;
		Vector<RID> swapchain_images;
		Vector<RID> swapchain_image_views;
		Array<RID, gfx::frames_in_flight> graphics_command_buffers;
		Array<RID, gfx::frames_in_flight> render_finished_semaphores;
		Array<RID, gfx::frames_in_flight> image_available_semaphores;
		Array<RID, gfx::frames_in_flight> graphics_fences;
		u32 frame_index = 0;
		u32 image_index = 0;
	};
	
	struct DescriptorSetImageReference {
		RID image_view;
		gfx::ImageLayout image_layout;
	};
	
	struct DescriptorSetStorage {
		vk::DescriptorSet descriptor_set;
		RID layout;
		// all of these hold image view RIDs.
		Vector<DescriptorSetImageReference> image_load_stores;
		Vector<DescriptorSetImageReference> sampled_images;
	};
	
	template <gfx::BufferUsage e> struct is_buffer_usage_2_flag : std::false_type {};
#define BUFFER_USAGE_2_FLAG(E) template <> struct is_buffer_usage_2_flag< E > : std::true_type {};
	BUFFER_USAGE_2_FLAG(gfx::BufferUsage::eResourceDescriptorBuffer)
	
#ifdef _DEBUG
	VKAPI_ATTR VkBool32 VKAPI_CALL vkDebugMessengerCallback(
		VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
		VkDebugUtilsMessageTypeFlagsEXT messageType,
		const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
		void* pUserData
	);
#endif
}

/**
 * \brief Vulkan implementation of the graphics backend.
 */
class VkGraphicsDriverBackend final : public IGpuDriver {
public:
	VkGraphicsDriverBackend();
	~VkGraphicsDriverBackend() override;
	
	[[nodiscard]] RenderingApiBackend backend() const override { return RenderingApiBackend::eVulkan; }
	
	// Lifecycle
	bool initialize() override;
	void shutdown() override;
	void yield_for_commands() override;
	
	void initialize_im_gui();
	
	// fence
	RID create_fence(const Optional<String> &label = std::nullopt, bool signaled = false);
	void destroy_fence(RID fence_rid);
	[[nodiscard]] vk::Fence get_fence(RID id) const;
	
	// semaphore
	RID create_semaphore(const gfx::SemaphoreType semaphore_type = gfx::SemaphoreType::eBinary, const Optional<String> &label = std::nullopt);
	void destroy_semaphore(RID semaphore_rid);
	[[nodiscard]] vk::Semaphore get_semaphore(RID id) const;
	
	// buffer
	RID create_buffer(const BufferDescriptor &desc) override;
	void destroy_buffer(RID id) override;
	void set_buffer_name(RID buffer_rid, const char *name) override;
	[[nodiscard]] void * map_buffer(const RID buffer_rid) override;
	void unmap_buffer(const RID buffer_rid) override;
	[[nodiscard]] void* get_mapped_data(RID id) override;
	[[nodiscard]] GpuDeviceAddress get_buffer_virtual_address(RID id) override;
	void flush_buffer(RID buffer_rid, ivec2 range) override;
	size_t get_buffer_size(RID rid);
	[[nodiscard]] vk::Buffer get_buffer(RID id);
	[[nodiscard]] VmaAllocation get_buffer_allocation(RID id);
	[[nodiscard]] VmaAllocationInfo get_buffer_allocation_info(RID id);
	
	// image
	RID create_image() override;
	RID create_image(const ImageDescriptor &desc) override;
	void create_image(RID image_rid, const ImageDescriptor &desc) override;
	void destroy_image(RID id) override;
	void set_image_name(RID handle, const char* name) override;
	[[nodiscard]] size_t get_associated_image_views(RID image_rid, Vector<RID> &image_views_out) override;
	[[nodiscard]] RID get_associated_image_view(RID image_rid, int index) override;
	[[nodiscard]] bool is_image_valid(RID image_rid) override;
	
	VkFence load_image_from_buffer(RID image_rid, RID buffer_rid, const Vector<VkBufferImageCopy2> &copy);
	VkFence load_image_from_buffer(RID image_rid, RID buffer_rid, VkBufferImageCopy2 &copy);
	[[nodiscard]] vk::Image get_image(RID id) const;
	[[nodiscard]] const vulkan::ImageStorage& get_image_storage(RID id) const;
	vulkan::ImageStorage &get_image_storage(RID id);

	// image view
	RID create_image_view(const ImageViewDescriptor& desc) override;
	void destroy_image_view(RID id) override;
	[[nodiscard]] bool is_image_view_valid(const RID image_view_rid) override;
	[[nodiscard]] vk::ImageView get_image_view(RID id) const;
	[[nodiscard]] RID get_source_from_view(RID image_view_rid) const;
	[[nodiscard]] const vulkan::ImageViewStorage& get_image_view_storage(RID id) const;
	[[nodiscard]] vulkan::ImageViewStorage& get_image_view_storage(RID id);
	
	// sampler
	RID create_sampler(const SamplerDescriptor &desc) override;
	void destroy_sampler(RID sampler) override;
	[[nodiscard]] RID get_default_sampler() const override;
	[[nodiscard]] vk::Sampler get_sampler(const RID id) const;
	
	RID create_material() override;
	void material_set_texture(RID material, const char *name, RID texture) override;
	void destroy_material(RID material) override;
	
	const vulkan::CpuMaterialStorage &get_material_storage(RID id) const;
	vulkan::CpuMaterialStorage &get_material_storage(RID id);
	
	RID create_mesh() override;
	void mesh_set_vertex_data(RID mesh, const gfx::Vertex *vertices, std::size_t vertex_count) override;
	void mesh_set_vertex_data(RID mesh, const Vector<gfx::Vertex> &vertices) override;
	void mesh_set_index_data(RID mesh, const gfx::Index *indices, std::size_t index_count) override;
	void mesh_set_index_data(RID mesh, const Vector<gfx::Index> &indices) override;
	void mesh_set_material(RID mesh, RID material) override;
	void mesh_push_updates(RID mesh) override;
	void destroy_mesh(RID mesh_rid) override;
	
	const vulkan::MeshStorage &get_mesh_storage(RID id) const;
	vulkan::MeshStorage &get_mesh_storage(RID id);
	
	[[nodiscard]] RID create_mesh_array() override;
	void mesh_array_push(RID mesh_array, RID mesh) override;
	void mesh_array_pop(RID mesh_array) override;
	void mesh_array_remove_at(RID mesh_array, u32 index) override;
	void mesh_array_set(RID mesh_array, u32 index, RID mesh) override;
	[[nodiscard]] RID mesh_array_get(RID mesh_array, u32 index) override;
	[[nodiscard]] u32 mesh_array_size(RID mesh_array) override;
	void update_mesh_array(RID mesh_array) override;
	void destroy_mesh_array(RID mesh_array_rid) override;
	vulkan::CpuMeshArrayStorage & get_mesh_array_storage(RID rid);
	const vulkan::CpuMeshArrayStorage & get_mesh_array_storage(RID rid) const;
	
	[[nodiscard]] RID create_draw_batch() override;
	
	RID draw_batch_create_item(RID draw_batch) override;
	void draw_batch_item_set_mesh_array(RID draw_batch, RID item, RID mesh_array) override;
	void draw_batch_item_set_model(RID draw_batch, RID item, const float4x4 &model) override;
	void draw_batch_item_set_normal(RID draw_batch, RID item, const float3x4 &normal) override;
	void draw_batch_remove_item(RID draw_batch, RID item) override;
	
	void update_draw_batch(RID draw_batch) override;
	
	void draw_batch(RID command, RID draw_batch) override;
	
	void destroy_draw_batch(RID draw_batch_rid) override;
	
	[[nodiscard]] vulkan::CpuDrawBatchStorage &get_draw_batch_storage(RID id);
	[[nodiscard]] const vulkan::CpuDrawBatchStorage &get_draw_batch_storage(RID id) const;
	
	// bind group layout (descriptor set layout)
	RID create_bind_group_layout(const BindGroupLayoutDescriptor &bind_group_layout_descriptor) override;
	void destroy_bind_group_layout(RID id) override;
	[[nodiscard]] vk::DescriptorSetLayout get_bind_group_layout(RID id) const;
	
	// bind group (descriptor set)
	RID create_bind_group(const BindGroupDescriptor &desc) override;
	void destroy_bind_group(const RID id) override;
	void update_bind_group(const RID bind_group_rid, const Vector<BindGroupEntryDescriptor> &entries) override;
	void set_bind_group(const RID command_rid, const RID pipeline_layout_rid, u32 index, const RID bind_group_rid, gfx::ShaderStage stage) override;
	void set_bind_groups(const RID command_rid, const RID pipeline_layout_rid, u32 first_index, Vector<RID> bind_groups, gfx::ShaderStage stage) override;
	[[nodiscard]] vk::DescriptorSet get_bind_group(RID id) const;
	[[nodiscard]] const vulkan::DescriptorSetStorage& get_bind_group_storage(RID id) const;
	[[nodiscard]] vulkan::DescriptorSetStorage& get_bind_group_storage(RID id);
	
	// TEMP, descriptor heap stuff mostly for testing
	void write_resource_descriptors(const Vector<vk::ResourceDescriptorInfoEXT> &infos, const Vector<vk::HostAddressRangeEXT> &host_address_ranges) const;
	
	// shader
	
	[[nodiscard]] RID create_shader(const SpirvDescriptor &spirv_descriptor) override;
	void destroy_shader(RID id) override;
	[[nodiscard]] vk::ShaderModule get_shader_module(RID id) const;
	[[nodiscard]] vk::ShaderEXT get_shader(RID id) const;
	
	// surface
	[[nodiscard]] RID create_surface(IWindow *window, const SurfaceDescriptor &desc) override;
private:
	// helpers
	[[nodiscard]] RID create_surface_universal(IWindow *window, VkSurfaceKHR surface, const SurfaceDescriptor &desc);
	[[nodiscard]] RID create_surface_sdl2(SDL2Window *window, const SurfaceDescriptor &desc);
	[[nodiscard]] RID create_surface_glfw3(GLFW3Window *window, const SurfaceDescriptor &desc);
public:
	// more surface
	[[nodiscard]] Vector<gfx::Format> get_surface_formats(const RID surface_rid) override;
	[[nodiscard]] gfx::Format get_surface_color_format(const RID surface_rid) override;
	[[nodiscard]] RID get_active_image(const RID surface_rid) override;
	[[nodiscard]] RID get_active_image_view(const RID surface_rid) override;
	void update_surface_configuration(const RID surface_rid, const SurfaceDescriptor &desc) override;
	void destroy_surface(const RID surface_rid) override;
	[[nodiscard]] const vulkan::SurfaceStorage& get_surface_storage(RID id) const;
	[[nodiscard]] vulkan::SurfaceStorage& get_surface_storage(RID id);
	
	// pipeline layout
	RID create_pipeline_layout(const PipelineLayoutDescriptor &desc) override;
	void destroy_pipeline_layout(const RID pipeline_layout_rid) override;
	vk::PipelineLayout get_pipeline_layout(RID rid);
	
	// graphics pipeline
	
protected: // helpers
	void pipeline_setup_stages(const GraphicsPipelineDescriptor &desc, Vector<vk::PipelineShaderStageCreateInfo> &stages) const;
	//static void pipeline_setup_vertex_input(const GraphicsPipelineDescriptor &desc, vk::PipelineVertexInputStateCreateInfo &vertex_input_info);
	//static void pipeline_setup_input_assembly(const GraphicsPipelineDescriptor &desc, vk::PipelineInputAssemblyStateCreateInfo &input_assembly_info);
	// static void pipeline_setup_viewport_scissor(const GraphicsPipelineDescriptor &desc, vk::PipelineViewportStateCreateInfo &viewport_state_info);
	//void pipeline_setup_rasterization(const GraphicsPipelineDescriptor &desc, vk::PipelineRasterizationStateCreateInfo &rasterization_info);
	//static void pipeline_setup_multisample(const GraphicsPipelineDescriptor &desc, vk::PipelineMultisampleStateCreateInfo &multisampling_info);
	//static vk::StencilOpState pipeline_setup_stencil_op_state(const gfx::StencilOpDescriptor &stencil_op_desc);
	//static void pipeline_setup_depth_stencil(const GraphicsPipelineDescriptor &desc, vk::PipelineDepthStencilStateCreateInfo &depth_stencil_info);
	//static void pipeline_setup_color_blend(const GraphicsPipelineDescriptor &desc, vk::PipelineColorBlendStateCreateInfo &color_blend_info);
	//static void pipeline_setup_dynamic_states(const GraphicsPipelineDescriptor &desc, vk::PipelineDynamicStateCreateInfo &dynamic_state_info);
	//static void pipeline_setup_rendering_info(const GraphicsPipelineDescriptor &desc, vk::PipelineRenderingCreateInfo &rendering_info);
	
public:
	RID create_pipeline(const GraphicsPipelineDescriptor &desc) override;
	RID create_pipeline(const gfx::ComputePipelineDescriptor &desc) override;
	
	RID create_shader_pipeline(slang::IModule *module) override;
	void set_shader_parameter(RID pipeline_rid, const String &parameter_name, const void *data, size_t data_size) override;
	
	void bind_pipeline(const RID pipeline, const RID cmd_rid, gfx::PipelineBindPoint bind_point) override;
	void destroy_pipeline(const RID pipeline_rid) override;
	
	[[nodiscard]] vk::Pipeline get_pipeline(RID id) const;
	
	// commands
	[[nodiscard]] RID begin(RID surface_rid) override;
	[[nodiscard]] RID begin(gfx::QueueFamilyType queue_family) override;
	[[nodiscard]] u32 get_frame_index(RID surface_rid) override;
	void begin_rendering(const RID command_rid, const RenderingDescriptor &rendering_descriptor) override;
	uint32_t begin_rendering(RID surface_rid, const RID command_rid, const RID pipeline_rid, const RID depth_image_view) override;
	void finish_rendering(const RID command_rid, bool for_presenting = true) override;
	void finish(const RID command_rid) override;
	void submit(RID command_rid) override;
	void present(RID surface_rid) override;
	void push_label(RID command_rid, const String &label) override;
	void pop_label(RID command_rid) override;
	void bind_shader(RID command_rid, RID shader_rid, gfx::ShaderStage stage) override;
	void bind_shader(RID command_rid, Vector<RID> shader_rids, Vector<gfx::ShaderStage> stages) override;
	void bind_shader(RID command_rid, Vector<BindShaderDescriptor> shader_descriptors) override;
	void transition(RID command_rid, const ImageTransitionDescriptor &descriptor);
	void transition(RID command_rid, RID image, gfx::ImageLayout layout, BitFlag<gfx::Access> access, BitFlag<gfx::PipelineStage> stage, ImageSubresourceDescriptor subresource);
	void transition(RID command_rid, const Vector<ImageTransitionDescriptor> &descriptors);
	void push_constants(const RID command_rid, const RID pipeline_layout_rid, const PushConstantRangeDescriptor &descriptor, const void *data) override;
	void push_data(const RID command_rid, const void *data, u32 data_size, u32 data_offset) override;
	void bind_resource_heap(const RID command_rid, const RID buffer_rid) override;
	void bind_index_buffer(const RID command_rid, const IndexBufferDescriptor &desc) override;
	void bind_vertex_buffer(const RID command_rid, const VertexBufferDescriptor &desc) override;
	void bind_vertex_buffers(const RID command_rid, const Vector<VertexBufferDescriptor> &desc) override;
	void DrawIndexed(RID command_rid, std::uint32_t first_index, std::uint32_t index_count);
	void draw_indexed(RID command_rid, std::uint32_t index_count, std::uint32_t instance_count, std::uint32_t first_index, std::int32_t vertex_offset, std::uint32_t first_instance) override;
	void draw_indexed_indirect(RID command_rid, RID buffer, u64 buffer_offset, RID count_buffer, u64 count_buffer_offset, u32 max_draw_count, u32 stride) override;
	
	void set_depth_test_enable(RID command_rid, bool enable) override;
	void set_depth_write_enable(RID command_rid, bool enable) override;
	
	void dispatch(RID command_rid, uvec3 groups) override;
	void dispatch(RID command_rid, u32 groups_x, u32 groups_y, u32 groups_z) override;
	void dispatch_mesh(RID command_rid, uvec3 groups) override;
	void dispatch_mesh(RID command_rid, u32 groups_x, u32 groups_y, u32 groups_z) override;
	[[nodiscard]] vk::CommandBuffer get_command_buffer(RID id) const;
	[[nodiscard]] vulkan::CommandBufferStorage &get_command_buffer_storage(RID id);
	[[nodiscard]] const vulkan::CommandBufferStorage &get_command_buffer_storage(RID id) const;
	
	uint32_t queue_family(gfx::QueueFamilyType queue_family) const override;
	void prune_dead_objects();
	
	// Accessors for Vulkan objects
	[[nodiscard]] vk::Instance get_instance() const { return instance_; }
	[[nodiscard]] vk::PhysicalDevice get_adapter() const { return adapter_; }
	[[nodiscard]] vk::Device get_device() const { return device_; }
	[[nodiscard]] VmaAllocator get_allocator() const { return allocator_; }
	[[nodiscard]] const std::vector<vk::Queue>& get_graphics_queues() const { return graphics_queue_; }
	[[nodiscard]] const std::vector<vk::Queue>& get_compute_queues() const { return compute_queue_; }
	[[nodiscard]] const std::vector<vk::Queue>& get_transfer_queues() const { return transfer_queue_; }
	[[nodiscard]] std::uint32_t get_graphics_queue_family() const { return graphics_queue_family_index_; }
	[[nodiscard]] std::uint32_t get_compute_queue_family() const { return compute_queue_family_index_; }
	[[nodiscard]] std::uint32_t get_transfer_queue_family() const { return transfer_queue_family_index_; }
	[[nodiscard]] vk::CommandPool get_command_pool() const { return command_pool_; }
	[[nodiscard]] vk::CommandPool get_transfer_command_pool() const { return transfer_command_pool_; }
	[[nodiscard]] vk::DescriptorPool get_descriptor_pool() const { return descriptor_pool_; }
	
	void wait_for_idle() override;
	
	[[nodiscard]] RID get_default_normal_image() override;
	[[nodiscard]] RID get_default_normal_image_view() const override;
	[[nodiscard]] RID get_default_orm_image() override;
	[[nodiscard]] RID get_default_orm_image_view() const override;
	
#ifdef _DEBUG
	void imgui_draw_buffer_resource_info(RID buffer) override;
#endif
	
	void prune();
	
private:
	void create_instance();
	void query_adapter_limits();
	void request_adapter();
	void create_device_and_queues();
	void create_allocator();
	void create_default_pools();
	void create_default_images();
	void create_default_sampler();

public:
	
	void dispose() override;
	[[nodiscard]] bool disposed() const override;

private:
	// Vulkan state - all Vulkan-specific data lives here
	Vector<Window*> windows_;
	
	vk::Instance instance_;
	vk::PhysicalDevice adapter_;
	vk::Device device_;
#ifdef _DEBUG
public:
	vk::DebugUtilsMessengerEXT debug_messenger_;
	
	struct {
		// VK_EXT_debug_utils
		PFN_vkCreateDebugUtilsMessengerEXT vkCreateDebugUtilsMessengerEXT{ nullptr };
		PFN_vkDestroyDebugUtilsMessengerEXT vkDestroyDebugUtilsMessengerEXT{ nullptr };
		PFN_vkCmdBeginDebugUtilsLabelEXT vkCmdBeginDebugUtilsLabelEXT{ nullptr };
		PFN_vkCmdInsertDebugUtilsLabelEXT vkCmdInsertDebugUtilsLabelEXT{ nullptr };
		PFN_vkCmdEndDebugUtilsLabelEXT vkCmdEndDebugUtilsLabelEXT{ nullptr };
		PFN_vkQueueBeginDebugUtilsLabelEXT vkQueueBeginDebugUtilsLabelEXT{ nullptr };
		PFN_vkQueueInsertDebugUtilsLabelEXT vkQueueInsertDebugUtilsLabelEXT{ nullptr };
		PFN_vkQueueEndDebugUtilsLabelEXT vkQueueEndDebugUtilsLabelEXT{ nullptr };
		PFN_vkSetDebugUtilsObjectNameEXT vkSetDebugUtilsObjectNameEXT{ nullptr };
		// VK_EXT_mesh_shader
		PFN_vkCmdDrawMeshTasksEXT vkCmdDrawMeshTasks{nullptr};
		PFN_vkCmdDrawMeshTasksIndirectEXT vkCmdDrawMeshTasksIndirect{nullptr};
		// VK_EXT_shader_object
		PFN_vkCreateShadersEXT vkCreateShaders{nullptr};
		PFN_vkDestroyShaderEXT vkDestroyShader{nullptr};
		PFN_vkCmdBindShadersEXT vkCmdBindShaders{nullptr};
		// VK_EXT_descriptor_heap
		PFN_vkCmdBindResourceHeapEXT vkCmdBindResourceHeap{nullptr};
		PFN_vkCmdBindSamplerHeapEXT vkCmdBindSamplerHeap{nullptr};
		PFN_vkCmdPushDataEXT vkCmdPushData{nullptr};
		PFN_vkGetImageOpaqueCaptureDataEXT vkGetImageOpaqueCaptureData{nullptr};
		PFN_vkGetPhysicalDeviceDescriptorSizeEXT vkGetPhysicalDeviceDescriptorSize{nullptr};
		PFN_vkWriteResourceDescriptorsEXT vkWriteResourceDescriptors{nullptr};
		PFN_vkWriteSamplerDescriptorsEXT vkWriteSamplerDescriptors{nullptr};
	} ext;
	
	void load_instance_extension_functions();
	void load_device_extension_functions();
	
	// VK_EXT_debug_utils
	VkResult vkCreateDebugUtilsMessenger(VkInstance instance, const VkDebugUtilsMessengerCreateInfoEXT* pCreateInfo, const VkAllocationCallbacks* pAllocator, VkDebugUtilsMessengerEXT* pMessenger);
	void vkDestroyDebugUtilsMessenger(VkInstance instance, VkDebugUtilsMessengerEXT messenger, const VkAllocationCallbacks* pAllocator);
	void vkCmdBeginDebugUtilsLabel(VkCommandBuffer commandBuffer, const VkDebugUtilsLabelEXT* pLabelInfo);
	void vkCmdInsertDebugUtilsLabel(VkCommandBuffer commandBuffer, const VkDebugUtilsLabelEXT* pLabelInfo);
	void vkCmdEndDebugUtilsLabel(VkCommandBuffer commandBuffer);
	void vkQueueBeginDebugUtilsLabel(VkQueue queue, const VkDebugUtilsLabelEXT* pLabelInfo);
	void vkQueueInsertDebugUtilsLabel(VkQueue queue, const VkDebugUtilsLabelEXT* pLabelInfo);
	void vkQueueEndDebugUtilsLabel(VkQueue queue);
	VkResult vkSetDebugUtilsObjectName(VkDevice device, const VkDebugUtilsObjectNameInfoEXT* pNameInfo);
	// VK_EXT_mesh_shaders
	void vkCmdDrawMeshTasks(VkCommandBuffer commandBuffer, uint32_t groupCountX, uint32_t groupCountY, uint32_t groupCountZ);
	void vkCmdDrawMeshTasksIndirect(VkCommandBuffer commandBuffer, VkBuffer buffer, VkDeviceSize offset, uint32_t drawCount, uint32_t stride);
	// VK_EXT_shader_object
	VkResult vkCreateShaders(VkDevice device, uint32_t createInfoCount, const VkShaderCreateInfoEXT* pCreateInfos, const VkAllocationCallbacks* pAllocator, VkShaderEXT* pShaders);
	void vkDestroyShader(VkDevice device, VkShaderEXT shader, const VkAllocationCallbacks* pAllocator);
	void vkCmdBindShaders(VkCommandBuffer commandBuffer, uint32_t stageCount, const VkShaderStageFlagBits* pStages, const VkShaderEXT* pShaders);
	// VK_EXT_descriptor_heap
	void vkCmdBindResourceHeap(VkCommandBuffer commandBuffer, const VkBindHeapInfoEXT *pBindInfo);
	void vkCmdBindSamplerHeap(VkCommandBuffer commandBuffer, const VkBindHeapInfoEXT *pBindInfo);
	void vkCmdPushData(VkCommandBuffer commandBuffer, const VkPushDataInfoEXT *pPushData);
	VkResult vkGetImageOpaqueCaptureData(VkDevice device, uint32_t imageCount, const VkImage *pImages, VkHostAddressRangeEXT *pDatas);
	VkDeviceSize vkGetPhysicalDeviceDescriptorSize(VkPhysicalDevice physicalDevice, VkDescriptorType descriptorType);
	VkResult vkWriteResourceDescriptors(VkDevice device, uint32_t resourceCount, const VkResourceDescriptorInfoEXT *pResources, const VkHostAddressRangeEXT *pDescriptors);
	VkResult vkWriteSamplerDescriptors(VkDevice device, uint32_t samplerCount, const VkSamplerCreateInfo *pSamplers, const VkHostAddressRangeEXT *pDescriptors);

private:
#endif
	
	SlotPool<vulkan::BufferStorage> buffers_;
	SlotPool<vulkan::ImageStorage> images_;
	SlotPool<vulkan::ImageViewStorage> image_views_;
	SlotPool<vk::Sampler> samplers_;
	SlotPool<vulkan::CpuMaterialStorage> materials_;
	SlotPool<vulkan::MeshStorage> meshes_;
	SlotPool<vulkan::CpuMeshArrayStorage> mesh_arrays_;
	SlotPool<vulkan::CpuDrawBatchStorage> draw_batches_;
	SlotPool<vulkan::ShaderStorage> shader_modules_;
	SlotPool<vk::CommandPool> command_pools_;
	SlotPool<vk::Fence> fences_;
	SlotPool<vk::Semaphore> semaphores_;
	SlotPool<vulkan::CommandBufferStorage> command_buffers_;
	SlotPool<vk::DescriptorSetLayout> descriptor_set_layouts_;
	SlotPool<vulkan::DescriptorSetStorage> descriptor_sets_;
	SlotPool<vk::Pipeline> pipelines_;
	SlotPool<vk::PipelineLayout> pipeline_layouts_;
	SlotPool<vulkan::SurfaceStorage> surfaces_;
	
	RID default_sampler_;
	
	RID default_normal_image;
	RID default_normal_image_staging_buffer;
	RID default_normal_image_view;
	
	RID default_orm_image;
	RID default_orm_image_staging_buffer;
	RID default_orm_image_view;
	
public:
	Mutex allocation_mutex_;
private:
	Mutex transfer_mutex_;
	Vector<vulkan::ImageTransferStorage> image_transfers_;
	
	
	Vector<vk::Queue> graphics_queue_;
	Vector<vk::Queue> compute_queue_;
	Vector<vk::Queue> transfer_queue_;
	std::atomic_uint64_t transfer_queue_to_use = 0;

	struct DeadCommandBuffer {
		vk::CommandBuffer command_buffer;
		vk::Fence fence;
	};
	Vector<SharedPtr<DeadCommandBuffer>> dead_command_buffers_;
	
	// All pools must be accessed in a synchronized fashion,
	vk::CommandPool command_pool_;
	
	Vector<vk::CommandPool> transfer_command_pools_; //< To clean up.
	inline static thread_local VkCommandPool transfer_command_pool_ = VK_NULL_HANDLE;
	
	vk::DescriptorPool descriptor_pool_;
	
	vma::Allocator allocator_;
	u32 graphics_queue_family_index_;
	u32 compute_queue_family_index_;
	u32 transfer_queue_family_index_;
	u32 current_graphics_queue = 0;
	
#ifdef _DEBUG
	std::jthread fault_polling_thread_;
#endif
	
public:
	struct {
		using Size = vk::DeviceSize;
		
		Size max_resource_size = 0llu;
		Size max_push_data_size = 0llu;
		Size resource_heap_alignment = 0llu;
		Size sampler_heap_alignment = 0llu;
		
		Size min_resource_reserved_size = 0llu;
		Size min_sampler_reserved_size = 0llu;
		Size min_sampler_reserved_size_with_embedded = 0llu;
		
		Size image_stride = 0llu;
		Size image_alignment = 0llu;
		
		Size buffer_stride = 0llu;
		Size buffer_alignment = 0llu;
		
		Size sampler_stride = 0llu;
		Size sampler_alignment = 0llu;
		
		// specifics
		Size sampler_size = 0llu;
		Size combined_image_sampler_size = 0llu;
		Size sampled_image_size = 0llu;
		Size storage_image_size = 0llu;
		Size uniform_texel_buffer_size = 0llu;
		Size storage_texel_buffer_size = 0llu;
		Size uniform_buffer_size = 0llu;
		Size storage_buffer_size = 0llu;
	} descriptor_heap_info;
private:
	bool deleted_ = false;
	bool imgui_has_fully_uploaded = false;
	bool imgui_must_end_full_upload = false;
	
public:
	friend class ::DrawList;
};

namespace gfx {
	class DispatchExtender : public vk::detail::DispatchLoaderBase {
	public:
		static DispatchExtender instance;
		
		// VK_EXT_debug_utils
		PFN_vkCreateDebugUtilsMessengerEXT vkCreateDebugUtilsMessengerEXT{ nullptr };
		PFN_vkDestroyDebugUtilsMessengerEXT vkDestroyDebugUtilsMessengerEXT{ nullptr };
		PFN_vkCmdBeginDebugUtilsLabelEXT vkCmdBeginDebugUtilsLabelEXT{ nullptr };
		PFN_vkCmdInsertDebugUtilsLabelEXT vkCmdInsertDebugUtilsLabelEXT{ nullptr };
		PFN_vkCmdEndDebugUtilsLabelEXT vkCmdEndDebugUtilsLabelEXT{ nullptr };
		PFN_vkQueueBeginDebugUtilsLabelEXT vkQueueBeginDebugUtilsLabelEXT{ nullptr };
		PFN_vkQueueInsertDebugUtilsLabelEXT vkQueueInsertDebugUtilsLabelEXT{ nullptr };
		PFN_vkQueueEndDebugUtilsLabelEXT vkQueueEndDebugUtilsLabelEXT{ nullptr };
		PFN_vkSetDebugUtilsObjectNameEXT vkSetDebugUtilsObjectNameEXT{ nullptr };
		// VK_EXT_mesh_shader
		PFN_vkCmdDrawMeshTasksEXT vkCmdDrawMeshTasksEXT{nullptr};
		PFN_vkCmdDrawMeshTasksIndirectEXT vkCmdDrawMeshTasksIndirectEXT{nullptr};
		// VK_EXT_shader_object
		PFN_vkCreateShadersEXT vkCreateShadersEXT{nullptr};
		PFN_vkDestroyShaderEXT vkDestroyShaderEXT{nullptr};
		PFN_vkCmdBindShadersEXT vkCmdBindShadersEXT{nullptr};
		// VK_EXT_descriptor_heap
		PFN_vkCmdBindResourceHeapEXT vkCmdBindResourceHeapEXT{nullptr};
		PFN_vkCmdBindSamplerHeapEXT vkCmdBindSamplerHeapEXT{nullptr};
		PFN_vkCmdPushDataEXT vkCmdPushDataEXT{nullptr};
		PFN_vkGetImageOpaqueCaptureDataEXT vkGetImageOpaqueCaptureDataEXT{nullptr};
		PFN_vkGetPhysicalDeviceDescriptorSizeEXT vkGetPhysicalDeviceDescriptorSizeEXT{nullptr};
		PFN_vkWriteResourceDescriptorsEXT vkWriteResourceDescriptorsEXT{nullptr};
		PFN_vkWriteSamplerDescriptorsEXT vkWriteSamplerDescriptorsEXT{nullptr};
	};
	
	static const DispatchExtender& dispatch()
	{
		return DispatchExtender::instance;
	}
	static DispatchExtender& dispatch_mutable()
	{
		return DispatchExtender::instance;
	}
}

// Verify that VulkanGraphicsDriverBackend satisfies the GraphicsBackend concept
//static_assert(Backend<VkGraphicsBackend>, 
//              "VulkanGraphicsDriverBackend must satisfy GraphicsBackend concept");
