#include "Basic/BasicArray.h"
#include "Basic/BasicBitArray.h"
#include "GraphicsApi/AsyncTransferQueue.h"
#include "GraphicsApi/RecordContext.h"
#include "MeshStreamingSystem.h"
#include "RenderPasses.h"
#include "StreamingSystem.h"

enum struct MeshRuntimeState : u32 {
	Free       = 0,
	Allocate   = 1,
	FileRead   = 2,
	Ready      = 3,
	Deallocate = 4,
};

struct MeshAssetRuntimeData {
	u32 mesh_asset_index  = 0;
	u32 cache_frame_index = 0;
	u32 cache_priority    = 0;
	MeshRuntimeState state = MeshRuntimeState::Free;
	u64 wait_index = 0;
	NumaHeapAllocation allocation;
};

struct MeshDeallocationCandidate {
	u32 cache_priority     = 0;
	u32 runtime_mesh_index = 0;
};

struct MeshAllocationMovedRange {
	NumaHeapAllocation allocation;
	u64 wait_index = 0;
};

struct MeshStreamingSystem {
	NumaHeapAllocator heap;
	u64 total_allocated_size = 0;
	Array<u32> heap_index_to_runtime_mesh_index;
	
	Array<MeshAssetRuntimeData> runtime_meshes;
	Array<u32> free_mesh_indices;
	
	Array<MeshAllocationMovedRange> moved_ranges;
	
	MeshStreamingCommands mesh_streaming_commands;
};

compile_const u32 max_runtime_mesh_asset_count = 1024;
compile_const u32 mesh_asset_base_allocation_offset = MeshletPageHeader::page_size * MeshletPageHeader::runtime_page_count;

MeshStreamingSystem* CreateMeshStreamingSystem(StackAllocator* alloc, u64 buffer_size) {
	auto* system = NewFromAlloc(alloc, MeshStreamingSystem);
	
	ArrayResize(system->runtime_meshes, alloc, max_runtime_mesh_asset_count);
	
	ArrayReserve(system->free_mesh_indices, alloc, max_runtime_mesh_asset_count);
	for (u32 i = 0; i < max_runtime_mesh_asset_count; i += 1) {
		ArrayAppend(system->free_mesh_indices, max_runtime_mesh_asset_count - i - 1);
	}
	
	
	system->heap = CreateNumaHeapAllocator(alloc, max_runtime_mesh_asset_count * 2, (u32)buffer_size, mesh_asset_base_allocation_offset);
	ArrayResizeMemset(system->heap_index_to_runtime_mesh_index, alloc, max_runtime_mesh_asset_count * 2, 0xFF);
	
	ArrayReserve(system->moved_ranges, alloc, max_runtime_mesh_asset_count * 2);
	
	return system;
}

static ArrayView<u64> ProcessMeshStreamingFeedback(RecordContext* record_context, GpuReadbackQueue* mesh_streaming_feedback_queue, EntityTypeArray* entity_array, ECS::Component<MeshRuntimeCpuStreamingRequest> cpu_streaming_requests) {
	ProfilerScope("ProcessMeshStreamingFeedback");
	
	auto element = mesh_streaming_feedback_queue->Load(record_context->frame_index);
	if (element.data == nullptr) return {};
	
	u32* meshlet_streaming_feedback_data = (u32*)element.data;
	u32 readback_buffer_size = meshlet_streaming_feedback_data[0];
	u32 readback_asset_count = readback_buffer_size - 1;
	
	DebugAssert(readback_buffer_size != 0, "Invalid readback buffer size");
	
	Array<u64> requests;
	ArrayReserve(requests, record_context->alloc, Math::Min(readback_asset_count, entity_array->count));
	
	for (u64 mesh_asset_index : BitArrayIt(entity_array->alive_mask)) {
		if (mesh_asset_index >= readback_asset_count) break;
		
		u32 distance = meshlet_streaming_feedback_data[mesh_asset_index + 1];
		
		// Don't clear the CPU streaming requests here, meshlet streaming still needs them.
		if (cpu_streaming_requests[mesh_asset_index].packed >> MeshRuntimeCpuStreamingRequest::max_page_count) {
			distance = Math::Min(u32_max - 1, distance);
		}
		
		if (distance != u32_max) {
			ArrayAppend(requests, ((u64)distance << 32) | mesh_asset_index);
		}
	}
	
	return requests;
}

static u32 ComputeRuntimeMeshSize(const MeshRuntimeDataLayout& layout) {
	u32 page_residency_mask_size = DivideAndRoundUp(layout.page_count, 32u);
	u32 allocation_size = layout.meshlet_group_count * sizeof(MeshletGroup) + page_residency_mask_size * sizeof(u32) * 2 + layout.page_count * sizeof(u32);
	
	return AlignUp(allocation_size, async_file_read_alignment);
}

void UpdateMeshStreamingSystem(MeshStreamingSystem* system, AsyncTransferQueue* async_transfer_queue, RecordContext* record_context, AssetEntitySystem* asset_system, GpuReadbackQueue* mesh_streaming_feedback_queue) {
	ProfilerScope("UpdateMeshStreamingSystem");
	
	auto* entity_array = QueryEntityTypeArray<MeshAssetType>(*asset_system);
	auto streams = ExtractComponentStreams<MeshAssetType>(entity_array);
	
	auto& mesh_asset_buffer = GetVirtualResource(record_context, VirtualResourceID::MeshAssetBuffer);
	
	auto* alloc = record_context->alloc;
	auto requests = ProcessMeshStreamingFeedback(record_context, mesh_streaming_feedback_queue, entity_array, streams.cpu_streaming_requests);
	
	auto& runtime_meshes = system->runtime_meshes;
	auto& free_mesh_indices = system->free_mesh_indices;
	
	u64 in_flight_deallocate_memory_size = 0;
	u64 current_frame_index = record_context->frame_index;
	u64 completed_file_read_index = CompletedGpuAsyncTransferIndex(async_transfer_queue);
	
	u64 buffer_size = mesh_asset_buffer.buffer.size - mesh_asset_base_allocation_offset;
	
	for (u32 i = 0; i < system->moved_ranges.count;) {
		if (IsWaitComplete(system->moved_ranges[i].wait_index, current_frame_index, completed_file_read_index)) {
			system->heap.Deallocate(system->moved_ranges[i].allocation);
			ArrayEraseSwapLast(system->moved_ranges, i);
		} else {
			i += 1;
		}
	}
	
	Array<u32> clear_page_table_commands;
	
	// Update mesh states:
	for (u32 runtime_mesh_index = 0; runtime_mesh_index < runtime_meshes.count; runtime_mesh_index += 1) {
		auto& mesh = runtime_meshes[runtime_mesh_index];
		
		if (mesh.state == MeshRuntimeState::FileRead && IsWaitComplete(mesh.wait_index, current_frame_index, completed_file_read_index)) {
			mesh.state      = MeshRuntimeState::Ready;
			mesh.wait_index = 0;
			
			auto& allocation = streams.allocation[mesh.mesh_asset_index];
			allocation.offset = system->heap.GetMemoryBlockOffset(mesh.allocation);
			
			BitArraySetBit(entity_array->dirty_mask, mesh.mesh_asset_index);
			ArrayAppend(clear_page_table_commands, alloc, mesh.mesh_asset_index);
		}
		
		if (mesh.state == MeshRuntimeState::Deallocate) {
			if (IsWaitComplete(mesh.wait_index, current_frame_index, completed_file_read_index)) {
				system->total_allocated_size -= system->heap.GetMemoryBlockSize(mesh.allocation);
				system->heap.Deallocate(mesh.allocation);
				system->heap_index_to_runtime_mesh_index[mesh.allocation.index] = u32_max;
				
				mesh = {};
				ArrayAppend(free_mesh_indices, runtime_mesh_index);
			} else {
				in_flight_deallocate_memory_size += system->heap.GetMemoryBlockSize(mesh.allocation);
			}
		}
	}
	
	u64 deallocate_memory_size = 0;
	if (requests.count != 0) {
		TempAllocationScope(alloc);
		
		HashTable<u32, u32> mesh_asset_id_to_runtime_mesh_index;
		HashTableReserve(mesh_asset_id_to_runtime_mesh_index, alloc, max_runtime_mesh_asset_count);
		
		for (u32 runtime_mesh_index = 0; runtime_mesh_index < runtime_meshes.count; runtime_mesh_index += 1) {
			auto& mesh = runtime_meshes[runtime_mesh_index];
			if (mesh.state == MeshRuntimeState::Free) continue;
			
			HashTableAddOrFind(mesh_asset_id_to_runtime_mesh_index, mesh.mesh_asset_index, runtime_mesh_index);
		}
		
		// Process mesh requests in order of priority. Only the first X meshes that fit in
		// the preallocated buffer would be updated and will become eligible for allocation.
		HeapSort(requests);
		
		u64 memory_size_for_all_requests = 0;
		u64 failed_to_allocate_memory_size = 0;
		for (u64 i = 0; (i < requests.count) && (memory_size_for_all_requests < buffer_size); i += 1) {
			u64 request = requests[i];
			u32 mesh_asset_index = (u32)(request >> 0);
			u32 cache_priority   = (u32)(request >> 32);
			
			auto& layout = streams.runtime_data_layout[mesh_asset_index];
			u32 mesh_size = ComputeRuntimeMeshSize(layout);
			
			memory_size_for_all_requests += mesh_size;
			if (memory_size_for_all_requests > buffer_size) break;
			
			auto* element = HashTableFind(mesh_asset_id_to_runtime_mesh_index, mesh_asset_index);
			u32 runtime_mesh_index = element ? element->value : (free_mesh_indices.count ? ArrayPopLast(free_mesh_indices) : u32_max);
			if (runtime_mesh_index == u32_max) continue;
			
			auto& mesh = runtime_meshes[runtime_mesh_index];
			mesh.cache_frame_index = (u32)current_frame_index;
			mesh.cache_priority    = cache_priority;
			
			if (mesh.state == MeshRuntimeState::Free) {
				mesh.state = MeshRuntimeState::Allocate;
				mesh.mesh_asset_index = mesh_asset_index;
			}
			
			if (mesh.state == MeshRuntimeState::Allocate) {
				auto heap_allocation = system->heap.Allocate(mesh_size);
				if (heap_allocation.index != u32_max) {
					system->heap_index_to_runtime_mesh_index[heap_allocation.index] = runtime_mesh_index;
					system->total_allocated_size += system->heap.GetMemoryBlockSize(heap_allocation);
					
					u64 file_read_index = AsyncCopyFileToBuffer(
						async_transfer_queue,
						mesh_asset_buffer.buffer.resource,
						system->heap.GetMemoryBlockOffset(heap_allocation),
						mesh_asset_buffer.buffer.size,
						streams.runtime_file[mesh_asset_index].file,
						layout.page_count * MeshletPageHeader::page_size,
						layout.meshlet_group_count * sizeof(MeshletGroup)
					);
					
					mesh.allocation = heap_allocation;
					mesh.state      = MeshRuntimeState::FileRead;
					mesh.wait_index = EncodeFileReadWaitIndex(file_read_index);
				} else {
					failed_to_allocate_memory_size += mesh_size;
				}
			}
		}
		
		// TODO: Implement defragmentation.
		// If we overflow the buffer start deallocating unused or low priority meshes.
		// Don't deallocate failed_to_allocate_memory_size as the allocation failures might be caused by fragmentation.
		u64 required_memory_size = system->total_allocated_size + failed_to_allocate_memory_size;
		if (required_memory_size > buffer_size) {
			deallocate_memory_size = required_memory_size - buffer_size;
		}
		
		// Make sure we account for any in flight deallocations, we can expect them to be ready soon.
		deallocate_memory_size -= Math::Min(in_flight_deallocate_memory_size, deallocate_memory_size);
	}
	
	// Try to deallocate some unused or low priority meshes to make space for new meshes.
	if (deallocate_memory_size != 0) {
		Array<MeshDeallocationCandidate> deallocation_candidates;
		ArrayReserve(deallocation_candidates, alloc, runtime_meshes.count);
		
		for (u32 runtime_mesh_index = 0; runtime_mesh_index < runtime_meshes.count; runtime_mesh_index += 1) {
			auto& mesh = runtime_meshes[runtime_mesh_index];
			
			if (mesh.state != MeshRuntimeState::Ready || mesh.cache_frame_index == (u32)current_frame_index) continue;
			
			MeshDeallocationCandidate candidate;
			candidate.cache_priority     = mesh.cache_priority;
			candidate.runtime_mesh_index = runtime_mesh_index;
			ArrayAppend(deallocation_candidates, candidate);
		}
		
		HeapSort<MeshDeallocationCandidate>(deallocation_candidates, [](const MeshDeallocationCandidate& lh, const MeshDeallocationCandidate& rh)-> bool {
			return lh.cache_priority > rh.cache_priority;
		});
		
		u64 deallocated_memory_size = 0;
		for (u64 i = 0; i < deallocation_candidates.count && deallocated_memory_size < deallocate_memory_size; i += 1) {
			auto& candidate = deallocation_candidates[i];
			auto& mesh = runtime_meshes[candidate.runtime_mesh_index];
			
			mesh.state      = MeshRuntimeState::Deallocate;
			mesh.wait_index = EncodeGpuFrameWaitIndex(current_frame_index);
			
			deallocated_memory_size += system->heap.GetMemoryBlockSize(mesh.allocation);
			streams.allocation[mesh.mesh_asset_index] = {};
			
			BitArraySetBit(entity_array->dirty_mask, mesh.mesh_asset_index);
		}
	}
	
	
	u32 streaming_scratch_buffer_size = GetBufferSize(record_context, VirtualResourceID::StreamingScratchBuffer);
	u32 move_commands_scratch_size = 0;
	
	Array<NumaMemoryMoveCommand> move_commands;
	Array<NumaHeapAllocation>    deallocated_moved_ranges;
	system->heap.CompactMemoryBlocks(alloc, &move_commands, &deallocated_moved_ranges, [&](const NumaMemoryMoveCommand& command)-> bool {
		u32 runtime_mesh_index = system->heap_index_to_runtime_mesh_index[command.allocation.index];
		if (runtime_mesh_index == u32_max) return false;
		
		auto& mesh = runtime_meshes[runtime_mesh_index];
		if (mesh.state != MeshRuntimeState::Ready) return false;
		
		if (move_commands_scratch_size + command.size > streaming_scratch_buffer_size) return false;
		move_commands_scratch_size += command.size;
		
		auto& allocation = streams.allocation[mesh.mesh_asset_index];
		allocation.offset = command.new_offset;
		
		BitArraySetBit(entity_array->dirty_mask, mesh.mesh_asset_index);
		
		return true;
	});
	
	for (auto moved_range : deallocated_moved_ranges) {
		ArrayAppend(system->moved_ranges, { moved_range, EncodeGpuFrameWaitIndex(current_frame_index) });
	}
	
	system->mesh_streaming_commands.move_commands             = move_commands;
	system->mesh_streaming_commands.clear_page_table_commands = clear_page_table_commands;
}

MeshStreamingCommands GetMeshStreamingCommands(MeshStreamingSystem* system) {
	return system->mesh_streaming_commands;
}

static void InvalidateMeshStreaming(MeshStreamingSystem* system, RecordContext* record_context, EntityTypeArray* entity_array, MeshAssetType streams, u32 mesh_asset_index) {
	for (auto& mesh : system->runtime_meshes) {
		if (mesh.state == MeshRuntimeState::Free || mesh.mesh_asset_index != mesh_asset_index) continue;
		
		// See @InvalidateDuringFileRead for reference.
		if (mesh.state != MeshRuntimeState::FileRead) {
			mesh.wait_index = EncodeGpuFrameWaitIndex(record_context->frame_index);
		}
		mesh.state = MeshRuntimeState::Deallocate;
	}
	
	streams.allocation[mesh_asset_index] = {};
	
	BitArraySetBit(entity_array->dirty_mask, mesh_asset_index);
}

void UpdateMeshStreamingFiles(MeshStreamingSystem* system, ThreadPool* thread_pool, RecordContext* record_context, AssetEntitySystem* asset_system) {
	ProfilerScope("UpdateMeshStreamingFiles");
	
	extern MeshImportResult ImportMeshFile(StackAllocator* alloc, ThreadPool* thread_pool, const MeshSourceData& source_data, u64 runtime_data_guid);
	
	auto* alloc = record_context->alloc;
	
	auto* entity_array = QueryEntityTypeArray<MeshAssetType>(*asset_system);
	auto streams = ExtractComponentStreams<MeshAssetType>(entity_array);
	
	for (u64 i : BitArrayIt(entity_array->created_mask)) {
		auto& layout = streams.runtime_data_layout[i];
		auto& runtime_file = streams.runtime_file[i];
		
		if (layout.version != MeshRuntimeDataLayout::current_version) {
			if (layout.file_guid == 0) {
				layout.file_guid = GenerateRandomNumber64(asset_system->guid_random_seed);
			}
			
			if (runtime_file.file.handle != nullptr) {
				InvalidateMeshStreaming(system, record_context, entity_array, streams, (u32)i);
				SystemCloseFile(runtime_file.file);
				runtime_file = {};
			}
			
			auto result = ImportMeshFile(alloc, thread_pool, streams.source_data[i], layout.file_guid);
			if (result.success) {
				layout = result.layout;
				
				auto& aabb = streams.aabb[i];
				aabb.min = result.aabb_min;
				aabb.max = result.aabb_max;
				
				auto& material_table = streams.material_table[i];
				material_table.materials.count = result.material_count;
			}
		}
		
		runtime_file.file = SystemOpenFile(alloc, StringFormat(alloc, "./Assets/Runtime/%x..bin"_sl, layout.file_guid), OpenFileFlags::Read | OpenFileFlags::Async);
	}
}
