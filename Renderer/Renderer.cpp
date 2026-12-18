#include "GraphicsApi/AsyncTransferQueue.h"
#include "GraphicsApi/GraphicsApi.h"
#include "GraphicsApi/RecordContext.h"
#include "MeshletStreamingSystem.h"
#include "MeshStreamingSystem.h"
#include "Renderer.h"
#include "RenderPasses.h"
#include "TextureStreamingSystem.h"

compile_const u32 upload_buffer_size                   = 8 * 1024 * 1024;
compile_const u32 readback_buffer_size                 = 1 * 1024 * 1024;
compile_const u32 mesh_asset_buffer_size               = MeshletPageHeader::page_size * MeshletPageHeader::runtime_page_count + (4 * 1024 * 1024);
compile_const u32 meshlet_rtas_buffer_size             = (128u * 1024u) * MeshletPageHeader::runtime_page_count;
compile_const u32 meshlet_blas_buffer_size             = 16 * 1024 * 1024;
compile_const u32 max_transient_resource_table_entries = 16 * 1024;
compile_const u32 max_mesh_asset_count                 = 16 * 1024 - 1;
compile_const u32 texture_heap_size                    = 64 * 1024 * 1024;
compile_const u32 streaming_scratch_buffer_size        = 16 * 1024 * 1024;

static NativeTextureResource LoadRawTexture(GraphicsContext* context, AsyncTransferQueue* async_transfer_queue, StackAllocator* alloc, TextureSize size, String path);

RendererContext* CreateRendererContext(StackAllocator* alloc) {
	auto* context = NewFromAlloc(alloc, RendererContext);
	
	auto* graphics_context = CreateGraphicsContext(alloc);
	
	for (u32 i = 0; i < number_of_frames_in_flight; i += 1) {
		context->upload_buffers[i] = CreateBufferResource(graphics_context, upload_buffer_size, CreateResourceFlags::Upload, &context->upload_buffer_cpu_addresses[i]);
		context->readback_buffers[i] = CreateBufferResource(graphics_context, readback_buffer_size, CreateResourceFlags::Readback | CreateResourceFlags::UAV, &context->readback_buffer_cpu_addresses[i]);
	}
	
	context->graphics_context     = graphics_context;
	context->async_transfer_queue = CreateAsyncTransferQueue(alloc, graphics_context);
	
	context->debug_geometry_buffer = DebugGeometryRenderPass::CreateDebugGeometryBuffer(alloc, graphics_context, context->async_transfer_queue);
	
	context->mesh_asset_buffer         = CreateBufferResource(graphics_context, mesh_asset_buffer_size, CreateResourceFlags::UAV);
	context->mesh_asset_buffer_size    = mesh_asset_buffer_size;
	context->mesh_asset_buffer_address = GetBufferGpuVirtualAddress(context->mesh_asset_buffer);
	
	context->meshlet_rtas_buffer         = CreateBufferResource(graphics_context, meshlet_rtas_buffer_size, CreateResourceFlags::UAV | CreateResourceFlags::RTAS);
	context->meshlet_rtas_buffer_size    = meshlet_rtas_buffer_size;
	context->meshlet_rtas_buffer_address = GetBufferGpuVirtualAddress(context->meshlet_rtas_buffer);
	
	{
		BuildLimitsMeshletBLAS limits;
		limits.max_blas_count          = MeshletConstants::max_meshlet_blas_count;
		limits.max_total_meshlet_count = MeshletConstants::max_total_blas_meshlets;
		limits.max_meshlets_per_blas   = MeshletConstants::max_meshlets_per_blas;
		
		auto requirements = GetMeshletBlasMemoryRequirements(graphics_context, limits);
		requirements.rtas_max_size_bytes = Math::Max(requirements.rtas_max_size_bytes, meshlet_blas_buffer_size);
		requirements.scratch_size_bytes  = Math::Max(requirements.scratch_size_bytes, streaming_scratch_buffer_size);
		
		context->meshlet_blas_buffer         = CreateBufferResource(graphics_context, requirements.rtas_max_size_bytes, CreateResourceFlags::UAV | CreateResourceFlags::RTAS);
		context->meshlet_blas_buffer_size    = requirements.rtas_max_size_bytes;
		context->meshlet_blas_buffer_address = GetBufferGpuVirtualAddress(context->meshlet_blas_buffer);
		
		context->streaming_scratch_buffer         = CreateBufferResource(graphics_context, requirements.scratch_size_bytes, CreateResourceFlags::UAV);
		context->streaming_scratch_buffer_size    = requirements.scratch_size_bytes;
		context->streaming_scratch_buffer_address = GetBufferGpuVirtualAddress(context->streaming_scratch_buffer);
	}
	
	{
		context->meshlet_streaming_feedback_buffer_size = gpu_memory_page_size;
		context->meshlet_streaming_feedback_buffer      = CreateBufferResource(graphics_context, (u32)context->meshlet_streaming_feedback_buffer_size, CreateResourceFlags::UAV);
		
		context->mesh_streaming_feedback_buffer_size = max_mesh_asset_count * sizeof(u32) + sizeof(u32);
		context->mesh_streaming_feedback_buffer      = CreateBufferResource(graphics_context, (u32)context->mesh_streaming_feedback_buffer_size, CreateResourceFlags::UAV);
		
		context->texture_streaming_feedback_buffer_size = persistent_srv_descriptor_count * sizeof(u32);
		context->texture_streaming_feedback_buffer      = CreateBufferResource(graphics_context, (u32)context->texture_streaming_feedback_buffer_size, CreateResourceFlags::UAV);
	}
	
	context->meshlet_streaming_system = CreateMeshletStreamingSystem(alloc, meshlet_rtas_buffer_size);
	context->mesh_streaming_system    = CreateMeshStreamingSystem(alloc, mesh_asset_buffer_size - MeshletPageHeader::page_size * MeshletPageHeader::runtime_page_count);
	context->texture_streaming_system = CreateTextureStreamingSystem(graphics_context, alloc, texture_heap_size);
	
	context->blue_noise_1d = LoadRawTexture(graphics_context, context->async_transfer_queue, alloc, TextureSize(TextureFormat::R8_UNORM,   128u, 128u, 32u), "./Assets/Source/Textures/BlueNoise/real_uniform_gauss1_0_exp0101_separate05.bin"_sl);
	context->blue_noise_2d = LoadRawTexture(graphics_context, context->async_transfer_queue, alloc, TextureSize(TextureFormat::R8G8_UNORM, 128u, 128u, 32u), "./Assets/Source/Textures/BlueNoise/vec2_uniform_gauss1_0_exp0101_separate05.bin"_sl);
	context->startup_upload_wait_index = LastQueuedGpuAsyncTransferIndex(context->async_transfer_queue);
	
	return context;
}

void ReleaseRendererContext(RendererContext* context, StackAllocator* alloc) {
	ReleaseBufferResource(context->graphics_context, context->meshlet_streaming_feedback_buffer);
	ReleaseBufferResource(context->graphics_context, context->mesh_streaming_feedback_buffer);
	ReleaseBufferResource(context->graphics_context, context->texture_streaming_feedback_buffer);
	ReleaseBufferResource(context->graphics_context, context->debug_geometry_buffer.resource);
	ReleaseBufferResource(context->graphics_context, context->mesh_asset_buffer);
	ReleaseBufferResource(context->graphics_context, context->meshlet_blas_buffer);
	ReleaseBufferResource(context->graphics_context, context->meshlet_rtas_buffer);
	ReleaseBufferResource(context->graphics_context, context->streaming_scratch_buffer);
	ReleaseTextureResource(context->graphics_context, context->blue_noise_1d);
	ReleaseTextureResource(context->graphics_context, context->blue_noise_2d);
	ReleaseAsyncTransferQueue(context->async_transfer_queue);
	
	for (auto& buffer : context->upload_buffers) {
		ReleaseBufferResource(context->graphics_context, buffer);
	}
	
	for (auto& buffer : context->readback_buffers) {
		ReleaseBufferResource(context->graphics_context, buffer);
	}
	
	ReleaseTextureStreamingSystem(context->graphics_context, context->texture_streaming_system);
	
	ReleaseGraphicsContext(context->graphics_context, alloc);
}

static NativeTextureResource LoadRawTexture(GraphicsContext* context, AsyncTransferQueue* async_transfer_queue, StackAllocator* alloc, TextureSize size, String path) {
	auto file = SystemOpenFile(alloc, path, OpenFileFlags::Read | OpenFileFlags::Async); // TODO: Close the file once async copy is done.
	DebugAssert(file.handle != nullptr, "Missing texture '%'.", path);
	
	auto texture = CreateTextureResource(context, size, CreateResourceFlags::None);
	auto format = texture_format_info_map[(u32)size.format];
	
	u32 row_pitch        = size.x * format.block_size_bytes;
	u32 array_slice_size = row_pitch * size.y * size.DepthSliceCount();
	
	for (u32 i = 0; i < size.ArraySliceCount(); i += 1) {
		AsyncCopyFileToTexture(async_transfer_queue, texture, i, size, file, array_slice_size * i, array_slice_size, row_pitch);
	}
	
	return texture;
}

VirtualResourceTable* CreateResourceTable(StackAllocator* alloc) {
	auto* resource_table = NewFromAlloc(alloc, VirtualResourceTable);
	ArrayReserve(resource_table->virtual_resources, alloc, (u64)VirtualResourceID::Count + max_transient_resource_table_entries);
	ArrayResizeMemset(resource_table->virtual_resources, alloc, (u64)VirtualResourceID::Count);
	
	return resource_table;
}

void ReleaseResourceTable(GraphicsContext* graphics_context, VirtualResourceTable* resource_table) {
	for (auto& resource : resource_table->virtual_resources) {
		if (resource.type == VirtualResource::Type::VirtualBuffer) {
			ReleaseBufferResource(graphics_context, resource.buffer.resource);
		} else if (resource.type == VirtualResource::Type::VirtualTexture) {
			ReleaseTextureResource(graphics_context, resource.texture.resource);
		} else if (resource.type == VirtualResource::Type::Opaque) {
			resource.opaque.release_user_data(&resource, graphics_context);
		}
	}
}

void ReleaseEntitySystemGpuStreamAllocations(GraphicsContext* graphics_context, EntitySystemBase& entity_system) {
	for (auto& allocation : entity_system.gpu_component_stream_allocations) {
		ReleaseBufferResource(graphics_context, { allocation.handle });
	}
}

void RendererBeginFrame(RendererContext* context) {
	context->upload_buffer_offset   = 0;
	context->readback_buffer_offset = 0;
}

RecordContext* BeginRecordContext(StackAllocator* alloc, RendererContext* context, WindowSwapChain* swap_chain, VirtualResourceTable* resource_table) {
	auto* record_context = NewFromAlloc(alloc, RecordContext);
	record_context->alloc          = alloc;
	record_context->context        = context->graphics_context;
	record_context->resource_table = resource_table;
	record_context->frame_index    = context->graphics_context->frame_submit_index;
	record_context->upload_buffer_offset   = context->upload_buffer_offset;
	record_context->readback_buffer_offset = context->readback_buffer_offset;
	
	using ID = VirtualResourceID;
	resource_table->virtual_resources.count = (u64)ID::Count;
	resource_table->Set(ID::CurrentBackBuffer,        WindowSwapGetCurrentBackBuffer(swap_chain), swap_chain->size);
	resource_table->Set(ID::MeshAssetBuffer,          context->mesh_asset_buffer,                 (u32)context->mesh_asset_buffer_size);
	resource_table->Set(ID::MeshletRtasBuffer,        context->meshlet_rtas_buffer,               (u32)context->meshlet_rtas_buffer_size);
	resource_table->Set(ID::MeshletBlasBuffer,        context->meshlet_blas_buffer,               (u32)context->meshlet_blas_buffer_size);
	resource_table->Set(ID::StreamingScratchBuffer,   context->streaming_scratch_buffer,          (u32)context->streaming_scratch_buffer_size);
	resource_table->Set(ID::MeshletStreamingFeedback, context->meshlet_streaming_feedback_buffer, (u32)context->meshlet_streaming_feedback_buffer_size);
	resource_table->Set(ID::MeshStreamingFeedback,    context->mesh_streaming_feedback_buffer,    (u32)context->mesh_streaming_feedback_buffer_size);
	resource_table->Set(ID::TextureStreamingFeedback, context->texture_streaming_feedback_buffer, (u32)context->texture_streaming_feedback_buffer_size);
	
	bool is_upload_ready = CompletedGpuAsyncTransferIndex(context->async_transfer_queue) >= context->startup_upload_wait_index;
	resource_table->Set(ID::DebugMeshBuffer, is_upload_ready ? context->debug_geometry_buffer.resource : NativeBufferResource{},  (u32)context->debug_geometry_buffer.resource_size);
	resource_table->Set(ID::BlueNoise1D,     is_upload_ready ? context->blue_noise_1d                  : NativeTextureResource{}, TextureSize(TextureFormat::R8_UNORM,   128u, 128u, 32u));
	resource_table->Set(ID::BlueNoise2D,     is_upload_ready ? context->blue_noise_2d                  : NativeTextureResource{}, TextureSize(TextureFormat::R8G8_UNORM, 128u, 128u, 32u));
	
	
	u64 buffer_index = (record_context->frame_index % number_of_frames_in_flight);
	resource_table->Set(ID::TransientUploadBuffer,   context->upload_buffers[buffer_index],   upload_buffer_size,   context->upload_buffer_cpu_addresses[buffer_index]);
	resource_table->Set(ID::TransientReadbackBuffer, context->readback_buffers[buffer_index], readback_buffer_size, context->readback_buffer_cpu_addresses[buffer_index]);
	
	return record_context;
}

void EndRecordContext(StackAllocator* alloc, RecordContext* record_context, RendererContext* context, Array<RecordContext*>& record_contexts) {
	context->upload_buffer_offset   = record_context->upload_buffer_offset;
	context->readback_buffer_offset = record_context->readback_buffer_offset;
	
	ArrayAppend(record_contexts, alloc, record_context);
}

void UpdateWorldSystemReadback(RecordContext* record_context, WorldEntitySystem& world_system, u64 world_entity_guid) {
	ProfilerScope("UpdateWorldSystemReadback");
	
	auto world_entity = QueryEntityByGUID<WorldEntityQuery>(world_system, world_entity_guid);
	auto& renderer_world = *world_entity.renderer_world;
	
	auto meshlet_culling_statistics = renderer_world.meshlet_culling_statistics_readback_queue.Load(record_context->frame_index);
	if (meshlet_culling_statistics.data != nullptr) {
		memcpy(&renderer_world.meshlet_culling_statistics, meshlet_culling_statistics.data, sizeof(MeshletCullingStatistics));
	}
	
	auto debug_cursor_readback = renderer_world.debug_readback_queue.Load(record_context->frame_index);
	if (debug_cursor_readback.data != nullptr) {
		memcpy(&renderer_world.debug_cursor_readback, debug_cursor_readback.data, sizeof(DebugCursorReadback));
	}
	
	auto automatic_exposure_histogram = renderer_world.automatic_exposure_readback_queue.Load(record_context->frame_index);
	if (automatic_exposure_histogram.data != nullptr) {
		memcpy(&renderer_world.automatic_exposure_histogram, automatic_exposure_histogram.data, sizeof(AutomaticExposureHistogram));
	} else {
		renderer_world.automatic_exposure_histogram = {};
	}
}

void UpdateAssetStreamingSystems(RendererContext* renderer_context, ThreadPool* thread_pool, RecordContext* record_context, AssetEntitySystem& asset_system) {
	ProfilerScope("UpdateAssetStreamingSystems");
	
	UpdateMeshStreamingFiles(renderer_context->mesh_streaming_system, thread_pool, record_context, &asset_system);
	UpdateTextureStreamingFiles(renderer_context->texture_streaming_system, thread_pool, renderer_context->async_transfer_queue, record_context, &asset_system);
	
	UpdateMeshStreamingSystem(renderer_context->mesh_streaming_system,       renderer_context->async_transfer_queue, record_context, &asset_system, &renderer_context->mesh_streaming_feedback_queue);
	UpdateMeshletStreamingSystem(renderer_context->meshlet_streaming_system, renderer_context->async_transfer_queue, record_context, &asset_system, &renderer_context->meshlet_streaming_feedback_queue);
	UpdateTextureStreamingSystem(renderer_context->texture_streaming_system, renderer_context->async_transfer_queue, record_context, &asset_system, &renderer_context->texture_streaming_feedback_queue);
	
	UpdateAsyncTransferQueue(renderer_context->async_transfer_queue);
}

