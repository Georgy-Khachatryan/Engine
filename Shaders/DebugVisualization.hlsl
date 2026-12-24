#include "Basic.hlsl"

#if defined(DEBUG_VISUALIZATION)
#include "Generated/MeshData.hlsl"
#include "Generated/LightData.hlsl"
#include "MeshletVertexDecoding.hlsl"
#include "LightingHashTables.hlsl"
#include "LightGridSampling.hlsl"

compile_const u32 thread_group_size = 16;

float4 TransformModelToClipSpace(MeshletVertex vertex, GpuTransform model_to_world, GpuMeshAssetData mesh_asset, MeshletHeader meshlet, float3x4 world_to_view, float4 view_to_clip_coef) {
	float3 model_space_position = DecodeMeshletVertexPosition(vertex.position, mesh_asset, meshlet);
	return TransformModelToClipSpace(model_space_position, model_to_world, world_to_view, view_to_clip_coef);
}

[ThreadGroupSize(thread_group_size * thread_group_size, 1, 1)]
void MainCS(uint2 group_id : SV_GroupID, uint thread_index : SV_GroupIndex) {
	uint2  thread_id = group_id * thread_group_size + MortonDecode(thread_index);
	float2 thread_uv = (thread_id + 0.5 - scene.jitter_offset_pixels) * scene.inv_render_target_size;
	
	float3 result = 0.0;
	float depth = depth_stencil[thread_id];
	
	switch (constants.mode) {
	case DebugVisualizationMode::Albedo: {
		float4 albedo_metalness = gb_albedo_metalness[thread_id];
		result = albedo_metalness.xyz;
		break;
	} case DebugVisualizationMode::Normal: {
		float4 normal_roughness = gb_normal_roughness[thread_id];
		float3 world_space_normal = DecodeHemiOctahedralMap01(normal_roughness.xy) * float3(1.0, 1.0, normal_roughness.w * 2.0 - 1.0);
		result = world_space_normal * 0.5 + 0.5;
		break;
	} case DebugVisualizationMode::Roughness: {
		float4 normal_roughness = gb_normal_roughness[thread_id];
		result = PlasmaHeatMap(normal_roughness.z);
		break;
	} case DebugVisualizationMode::Metalness: {
		float4 albedo_metalness = gb_albedo_metalness[thread_id];
		result = PlasmaHeatMap(albedo_metalness.w);
		break;
	} case DebugVisualizationMode::Depth: {
		float3 view_space_position = TransformScreenUvToViewSpace(thread_uv, depth, scene.clip_to_view_coef);
		result = PlasmaHeatMap(sin(log2(view_space_position.z) * TAU) * 0.5 + 0.5);
		break;
	} case DebugVisualizationMode::VertexNormal:
	case DebugVisualizationMode::VertexTangent:
	case DebugVisualizationMode::VertexTexcoord:
	case DebugVisualizationMode::TriangleID:
	case DebugVisualizationMode::MeshletID:
	case DebugVisualizationMode::MeshEntityID:
	case DebugVisualizationMode::GeometryID:
	case DebugVisualizationMode::MaterialID:
	case DebugVisualizationMode::LevelOfDetail: {
		uint scene_primitive_id = visibility_buffer[thread_id];
		if (scene_primitive_id == 0) break;
		
		u32 visible_meshlet_index = (scene_primitive_id >> 7) - 1;
		uint2 meshlet_instance    = visible_meshlets[visible_meshlet_index];
		u32 meshlet_header_offset = meshlet_instance.x;
		u32 mesh_entity_index     = meshlet_instance.y;
		u32 triangle_index        = (scene_primitive_id & 0x7F);
		
		GpuMeshEntityData mesh_entity = mesh_entity_data[mesh_entity_index];
		GpuMeshAssetData  mesh_asset  = mesh_asset_data[mesh_entity.mesh_asset_index];
		
		MeshletHeader meshlet = mesh_asset_buffer.Load<MeshletHeader>(meshlet_header_offset);
		MeshletBufferOffsets offsets = ComputeMeshletBufferOffsets(meshlet, meshlet_header_offset);
		
		uint3 indices = LoadMeshletIndexBuffer(mesh_asset_buffer, offsets.index_buffer_offset, triangle_index);
		MeshletVertex v0 = LoadMeshletVertexBuffer(mesh_asset_buffer, offsets.vertex_buffer_offset, indices.x);
		MeshletVertex v1 = LoadMeshletVertexBuffer(mesh_asset_buffer, offsets.vertex_buffer_offset, indices.y);
		MeshletVertex v2 = LoadMeshletVertexBuffer(mesh_asset_buffer, offsets.vertex_buffer_offset, indices.z);
		
		GpuTransform model_to_world = mesh_transforms[mesh_entity_index];
		float4 p0 = TransformModelToClipSpace(v0, model_to_world, mesh_asset, meshlet, scene.world_to_view, scene.view_to_clip_coef);
		float4 p1 = TransformModelToClipSpace(v1, model_to_world, mesh_asset, meshlet, scene.world_to_view, scene.view_to_clip_coef);
		float4 p2 = TransformModelToClipSpace(v2, model_to_world, mesh_asset, meshlet, scene.world_to_view, scene.view_to_clip_coef);
		
		BarycentricsWithDerivatives b = ComputeBarycentricsWithDerivatives(p0, p1, p2, ScreenUvToNdc(thread_uv), scene.inv_render_target_size);
		
		switch (constants.mode) {
		case DebugVisualizationMode::VertexNormal: {
			float3 model_space_normal = DecodeAndInterpolateUnitVector(b.barycentrics, v0.normal, v1.normal, v2.normal);
			float3 world_space_normal = QuatMul(model_to_world.rotation, model_space_normal);
			result = world_space_normal * 0.5 + 0.5;
			break;
		} case DebugVisualizationMode::VertexTangent: {
			float3 model_space_tangent = DecodeAndInterpolateUnitVector(b.barycentrics, v0.tangent, v1.tangent, v2.tangent);
			float3 world_space_tangent = QuatMul(model_to_world.rotation, model_space_tangent);
			result = world_space_tangent * 0.5 + 0.5;
			break;
		} case DebugVisualizationMode::VertexTexcoord: {
			float2 texcoord = BarycentricInterpolation<float2>(b.barycentrics, v0.texcoord, v1.texcoord, v2.texcoord);
			result = float3(frac(texcoord), 0.0);
			break;
		} case DebugVisualizationMode::TriangleID: {
			result = RandomColor(triangle_index);
			break;
		} case DebugVisualizationMode::MeshletID: {
			result = RandomColor(meshlet_header_offset);
			break;
		} case DebugVisualizationMode::MeshEntityID: {
			result = RandomColor(mesh_entity_index);
			break;
		} case DebugVisualizationMode::GeometryID: {
			result = PlasmaHeatMap(meshlet.geometry_index * rcp(GpuMeshEntityData::max_materials - 1));
			break;
		} case DebugVisualizationMode::MaterialID: {
			result = RandomColor(mesh_entity.material_table[meshlet.geometry_index]);
			break;
		} case DebugVisualizationMode::LevelOfDetail: {
			u32 level_of_detail_index = (meshlet.packed_data >> 8);
			result = PlasmaHeatMap(Pow2(1.0 - level_of_detail_index * rcp(15.0)));
			break;
		} default: {
			break;
		}
		}
		
		break;
	} case DebugVisualizationMode::RadianceCache: {
	case DebugVisualizationMode::RadianceCacheCellID:
		float4 normal_roughness = gb_normal_roughness[thread_id];
		float3 world_space_normal = DecodeHemiOctahedralMap01(normal_roughness.xy) * float3(1.0, 1.0, normal_roughness.w * 2.0 - 1.0);
		
		float3 view_space_position  = TransformScreenUvToViewSpace(thread_uv, depth, scene.clip_to_view_coef);
		float3 world_space_position = mul(scene.view_to_world, float4(view_space_position, 1.0));
		
		world_space_position += ComputeNormalBiasFromDepth(world_space_normal, view_space_position.z);
		
		RadianceHashTableKey key = BuildRadianceHashTableKey(world_space_position, scene.world_space_camera_position, world_space_normal);
		if (constants.mode == DebugVisualizationMode::RadianceCache) {
			HashTableFindResult find_result = HashTableFind(radiance_hash_table_keys, key, LightingConstants::radiance_hash_table_size);
			if (find_result.is_found) {
				u32 src_index  = find_result.hash_index;
				u32 src_offset = src_index * sizeof(float16x4);
				
				result = radiance_hash_table_values.Load<float16x3>(src_offset).xyz * scene.exposure_estimate;
			}
		} else {
			result = RandomColor(key.hash);
		}
		
		break;
	} case DebugVisualizationMode::LightCullingGrid: {
	case DebugVisualizationMode::LightCullingGridCellID:
		float4 normal_roughness = gb_normal_roughness[thread_id];
		float3 world_space_normal = DecodeHemiOctahedralMap01(normal_roughness.xy) * float3(1.0, 1.0, normal_roughness.w * 2.0 - 1.0);
		
		float3 view_space_position  = TransformScreenUvToViewSpace(thread_uv, depth, scene.clip_to_view_coef);
		float3 world_space_position = mul(scene.view_to_world, float4(view_space_position, 1.0));
		
		world_space_position += ComputeNormalBiasFromDepth(world_space_normal, view_space_position.z);
		
		u32 cell_offset = ComputeLightGridCellOffset(world_space_position);
		if (constants.mode == DebugVisualizationMode::LightCullingGrid) {
			u32 light_count = light_culling_grid[cell_offset];
			result = ViridisHeatMap((float)light_count * constants.heatmap_scale * rcp((float)LightCullingConstants::max_lights_per_cell));
		} else {
			result = RandomColor(cell_offset);
		}
		
		break;
	} case DebugVisualizationMode::VisibleLightTiles: {
		uint2 tile_id = thread_id / LightingConstants::visible_light_tile_size;
		uint2 tile_list_size = scene.visible_light_tile_list_size;
		
		u32 tile_index  = (tile_list_size.x * tile_id.y + tile_id.x) + (scene.frame_index & 0x1 ? 0 : tile_list_size.x * tile_list_size.y);
		u32 tile_offset = tile_index * LightingConstants::visible_light_tile_area;
		
		u32 light_count = 0;
		for (u32 i = 0; i < LightingConstants::visible_light_tile_area; i += 1) {
			if (visible_light_tile_list[tile_offset + i] == u32_max) break;
			light_count += 1;
		}
		
		result = ViridisHeatMap((float)light_count * constants.heatmap_scale * rcp((float)LightingConstants::visible_light_tile_area));
		
		if (any((thread_id % LightingConstants::visible_light_tile_size) == 0)) {
			result = 0.0;
		}
		
		break;
	} case DebugVisualizationMode::DiffuseLighting: {
		result = denoised_diffuse_lighting[thread_id] * scene.exposure_estimate;
		break;
	} case DebugVisualizationMode::SpecularLighting: {
		result = denoised_specular_lighting[thread_id] * scene.exposure_estimate;
		break;
	} default: {
		break;
	}
	}
	
	scene_radiance[thread_id] = float4(depth == 0.0 ? 0.0 : result, 1.0);
}
#endif // defined(DEBUG_VISUALIZATION)


#if defined(DEBUG_READBACK)
#include "Generated/MeshData.hlsl"
#include "Generated/DebugVisualizationData.hlsl"

[ThreadGroupSize(1, 1, 1)]
void MainCS() {
	DebugCursorReadback result;
	result.world_space_position = 0.0;
	result.world_space_normal   = 0.0;
	result.mesh_entity_index    = u32_max;
	result.mesh_entity_geometry_index = u32_max;
	
	float depth = depth_stencil[scene.mouse_cursor_position];
	if (depth != 0.0) {
		float2 thread_uv = (scene.mouse_cursor_position + 0.5) * scene.inv_render_target_size;
		float3 view_space_position = TransformScreenUvToViewSpace(thread_uv, depth, scene.clip_to_view_coef, scene.jitter_offset_ndc);
		result.world_space_position = mul(scene.view_to_world, float4(view_space_position, 1.0));
		
		float4 normal_roughness = gb_normal_roughness[scene.mouse_cursor_position];
		result.world_space_normal = DecodeHemiOctahedralMap01(normal_roughness.xy) * float3(1.0, 1.0, normal_roughness.w * 2.0 - 1.0);
	}
	
	uint scene_primitive_id = visibility_buffer[scene.mouse_cursor_position];
	if (scene_primitive_id != 0) {
		u32 visible_meshlet_index = (scene_primitive_id >> 7) - 1;
		uint2 meshlet_instance    = visible_meshlets[visible_meshlet_index];
		u32 meshlet_header_offset = meshlet_instance.x;
		u32 mesh_entity_index     = meshlet_instance.y;
		u32 triangle_index        = (scene_primitive_id & 0x7F);
		
		MeshletHeader meshlet = mesh_asset_buffer.Load<MeshletHeader>(meshlet_header_offset);
		result.mesh_entity_index = mesh_entity_index;
		result.mesh_entity_geometry_index = meshlet.geometry_index;
	}
	
	readback_buffer.Store(0, result);
}
#endif // defined(DEBUG_READBACK)

#if defined(DEBUG_SCREENSHOT)
compile_const u32 thread_group_size = 16;

[ThreadGroupSize(thread_group_size * thread_group_size, 1, 1)]
void MainCS(uint2 group_id : SV_GroupID, uint thread_index : SV_GroupIndex) {
	uint2 thread_id = group_id * thread_group_size + MortonDecode(thread_index);
	
	u32 result = EncodeR8G8B8A8_UNORM_SRGB(saturate(scene_radiance[thread_id]));
	u32 offset = thread_id.y * constants.row_pitch + thread_id.x * sizeof(u32);
	
	readback_buffer.Store(offset, result);
}
#endif // defined(DEBUG_SCREENSHOT)
