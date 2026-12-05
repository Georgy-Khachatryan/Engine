#include "Basic.hlsl"

#if defined(UPDATE_PAGE_TABLE)
groupshared uint gs_page_residency_mask[MeshletPageHeader::max_page_residency_mask_size];
groupshared uint gs_rtas_residency_mask[MeshletPageHeader::max_page_residency_mask_size];

compile_const uint thread_group_size = 256;

[ThreadGroupSize(thread_group_size, 1, 1)]
void MainCS(uint group_id : SV_GroupID, uint thread_index : SV_GroupIndex) {
	MeshletPageTableUpdateCommand page_table_command = page_table_commands[group_id];
	GpuMeshAssetData mesh_asset = mesh_asset_data[page_table_command.mesh_asset_index];
	if (mesh_asset.meshlet_group_buffer_offset == u32_max) return;
	
	uint page_residency_mask_size   = DivideAndRoundUp(mesh_asset.meshlet_page_count, 32u);
	uint page_residency_mask_offset = mesh_asset.meshlet_group_buffer_offset + mesh_asset.meshlet_group_count * sizeof(MeshletGroup);
	uint rtas_residency_mask_offset = page_residency_mask_offset + page_residency_mask_size * sizeof(uint);
	uint page_table_offset          = rtas_residency_mask_offset + page_residency_mask_size * sizeof(uint);
	
	if (thread_index < page_residency_mask_size) {
		gs_page_residency_mask[thread_index] = mesh_asset_buffer.Load(page_residency_mask_offset + thread_index * sizeof(uint));
		gs_rtas_residency_mask[thread_index] = mesh_asset_buffer.Load(rtas_residency_mask_offset + thread_index * sizeof(uint));
	}
	_Static_assert(MeshletPageHeader::max_page_residency_mask_size <= thread_group_size, "Page residency mask size is too large to be loaded using a single thread group.");
	
	GroupMemoryBarrierWithGroupSync();
	
	for (uint command_index = thread_index; command_index < page_table_command.page_command_count; command_index += thread_group_size) {
		MeshletPageUpdateCommand page_command = page_commands[page_table_command.page_command_offset + command_index];
		
		uint asset_page_index = page_command.asset_page_index;
		if (page_command.type == MeshletPageUpdateCommandType::PageIn) {
			GsBitArraySetBit(gs_page_residency_mask, asset_page_index);
		} else if (page_command.type == MeshletPageUpdateCommandType::RtasIn) {
			GsBitArraySetBit(gs_rtas_residency_mask, asset_page_index);
		} else if (page_command.type == MeshletPageUpdateCommandType::PageOut) {
			GsBitArrayResetBit(gs_page_residency_mask, asset_page_index);
			GsBitArrayResetBit(gs_rtas_residency_mask, asset_page_index);
		}
		
		uint runtime_page_offset = (uint)page_command.runtime_page_index * MeshletPageHeader::page_size;
		if (page_command.type == MeshletPageUpdateCommandType::PageIn) {
			mesh_asset_buffer.Store(page_table_offset + asset_page_index * sizeof(uint), runtime_page_offset);
		}
		
		if (page_command.type == MeshletPageUpdateCommandType::PageIn) {
			page_header_readback[page_command.readback_index] = mesh_asset_buffer.Load<MeshletPageHeader>(runtime_page_offset);
		}
	}
	
	GroupMemoryBarrierWithGroupSync();
	
	if (thread_index < page_residency_mask_size) {
		mesh_asset_buffer.Store(page_residency_mask_offset + thread_index * sizeof(uint), gs_page_residency_mask[thread_index]);
		mesh_asset_buffer.Store(rtas_residency_mask_offset + thread_index * sizeof(uint), gs_rtas_residency_mask[thread_index]);
	}
	
	for (uint meshlet_group_index = thread_index; meshlet_group_index < mesh_asset.meshlet_group_count; meshlet_group_index += thread_group_size) {
		uint meshlet_group_offset = mesh_asset.meshlet_group_buffer_offset + meshlet_group_index * sizeof(MeshletGroup);
		MeshletGroup group = mesh_asset_buffer.Load<MeshletGroup>(meshlet_group_offset);
		
		uint group_residency_mask = MeshletGroupResidencyMask::Page | MeshletGroupResidencyMask::RTAS;
		for (uint page_index = group.page_index; page_index < (group.page_index + group.page_count); page_index += 1) {
			if (GsBitArrayTestBit(gs_page_residency_mask, page_index) == false) group_residency_mask &= ~MeshletGroupResidencyMask::Page;
			if (GsBitArrayTestBit(gs_rtas_residency_mask, page_index) == false) group_residency_mask &= ~MeshletGroupResidencyMask::RTAS;
		}
		
		if (group.residency_mask != group_residency_mask) {
			mesh_asset_buffer.Store<u16>(meshlet_group_offset + MeshletGroup::offset_of_residency_mask, (u16)group_residency_mask);
		}
	}
}
#endif // defined(UPDATE_PAGE_TABLE)

#if defined(CLEAR_PAGE_TABLE)
[ThreadGroupSize(MeshletPageHeader::max_page_residency_mask_size, 1, 1)]
void MainCS(uint group_id : SV_GroupID, uint thread_index : SV_GroupIndex) {
	u32 mesh_asset_index = mesh_asset_indices[group_id];
	GpuMeshAssetData mesh_asset = mesh_asset_data[mesh_asset_index];
	if (mesh_asset.meshlet_group_buffer_offset == u32_max) return;
	
	uint page_residency_mask_size   = DivideAndRoundUp(mesh_asset.meshlet_page_count, 32u);
	uint page_residency_mask_offset = mesh_asset.meshlet_group_buffer_offset + mesh_asset.meshlet_group_count * sizeof(MeshletGroup);
	uint rtas_residency_mask_offset = page_residency_mask_offset + page_residency_mask_size * sizeof(uint);
	
	if (thread_index < page_residency_mask_size) {
		mesh_asset_buffer.Store(page_residency_mask_offset + thread_index * sizeof(uint), 0u);
		mesh_asset_buffer.Store(rtas_residency_mask_offset + thread_index * sizeof(uint), 0u);
	}
}
#endif // defined(CLEAR_PAGE_TABLE)
