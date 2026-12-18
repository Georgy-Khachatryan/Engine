#ifndef LIGHTGRIDSAMPLING_HLSL
#define LIGHTGRIDSAMPLING_HLSL

u32 EncodeLightGridCellIndex(uint3 cell_coordinates) {
	return cell_coordinates.x | (cell_coordinates.y << 4) | (cell_coordinates.z << 8);
}

uint3 DecodeLightGridCellIndex(u32 index) {
	return uint3(index >> 0, index >> 4, index >> 8) & 0xF;
}

u32 ComputeLightGridCellOffset(float3 world_space_position) {
	u32 cascade_index = u32_max;
	for (u32 i = 0; (i < scene.light_grid_cascade_descs.count) && (cascade_index == u32_max); i += 1) {
		float4 cascade_desc   = scene.light_grid_cascade_descs[i];
		float3 cascade_offset = world_space_position - cascade_desc.xyz;
		if (all(cascade_offset >= 0.0) && all(cascade_offset < cascade_desc.w)) {
			cascade_index = i;
		}
	}
	
	u32 cell_offset = LightCullingConstants::default_cell_offset;
	if (cascade_index != u32_max) {
		float4 cascade_desc   = scene.light_grid_cascade_descs[cascade_index];
		float3 cascade_offset = world_space_position - cascade_desc.xyz;
		
		float grid_cell_size   = LightCullingConstants::grid_cell_size * (1u << cascade_index);
		uint3 cell_coordinates = (uint3)floor(cascade_offset / grid_cell_size);
		
		uint cell_index = EncodeLightGridCellIndex(cell_coordinates);
		cell_offset = cell_index * LightCullingConstants::max_elements_per_cell + cascade_index * LightCullingConstants::max_elements_per_cascade;
	}
	
	return cell_offset;
}

#endif // LIGHTGRIDSAMPLING_HLSL
