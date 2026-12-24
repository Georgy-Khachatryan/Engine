#include "Basic/Basic.h"
#include "EntitySystem/EntitySystem.h"
#include "GraphicsApi/GraphicsApi.h"
#include "GraphicsApi/RecordContext.h"
#include "RenderPasses.h"
#include "RenderPassArray.h"

static void BuildResourceTable(RecordContext* record_context, WorldEntitySystem* world_system, RendererWorld* renderer_world, uint2 render_target_size) {
	using ID    = VirtualResourceID;
	using Flags = CreateResourceFlags;
	auto& table = *record_context->resource_table;
	
	auto* mesh_entities = QueryEntityTypeArray<MeshEntityType>(*world_system);
	
	table.Set(ID::TransmittanceLut,      TextureSize(TextureFormat::R16G16B16A16_FLOAT, AtmosphereConstants::transmittance_lut_size));
	table.Set(ID::MultipleScatteringLut, TextureSize(TextureFormat::R16G16B16A16_FLOAT, AtmosphereConstants::multiple_scattering_lut_size));
	table.Set(ID::SkyPanoramaLut,        TextureSize(TextureFormat::R16G16B16A16_FLOAT, AtmosphereConstants::sky_panorama_lut_size));
	table.Set(ID::AverageSkyIrradiance,  TextureSize(TextureFormat::R16G16B16A16_FLOAT, uint2(1, 1)));
	
	table.Set(ID::SdfCloudVolume,              TextureSize(TextureFormat::R8_UNORM,    CloudConstants::cloud_volume_size));
	table.Set(ID::SdfCloudVolumeTransientMask, TextureSize(TextureFormat::R8_UINT,     CloudConstants::mask_volume_size_bits));
	table.Set(ID::SdfCloudVolumeMask,          TextureSize(TextureFormat::R32G32_UINT, CloudConstants::mask_volume_size_blocks));
	
	table.Set(ID::CloudOpticalDepthVolume,      TextureSize(TextureFormat::R16_FLOAT,    CloudConstants::lighting_volume_size));
	table.Set(ID::CloudRadianceTransferVolume0, TextureSize(TextureFormat::R16G16_FLOAT, CloudConstants::lighting_volume_size, 3));
	table.Set(ID::CloudRadianceTransferVolume1, TextureSize(TextureFormat::R16G16_FLOAT, CloudConstants::lighting_volume_size, 3));
	table.Set(ID::CloudSampleCountVolume,       TextureSize(TextureFormat::R16_UINT,     CloudConstants::sample_count_volume_size));
	
	table.Set(ID::FogRadianceTransferVolume0, TextureSize(TextureFormat::R16G16_FLOAT, FogConstants::lighting_volume_size));
	table.Set(ID::FogRadianceTransferVolume1, TextureSize(TextureFormat::R16G16_FLOAT, FogConstants::lighting_volume_size));
	
	table.Set(ID::FogEpipolarShadowMap, TextureSize(TextureFormat::R32_FLOAT, uint2(FogConstants::shadow_map_size, FogConstants::shadow_map_size)));
	
	table.Set(ID::CloudShadowMap0, TextureSize(TextureFormat::R11G11B10_FLOAT, uint2(CloudConstants::shadow_map_size, CloudConstants::shadow_map_size)));
	table.Set(ID::CloudShadowMap1, TextureSize(TextureFormat::R11G11B10_FLOAT, uint2(CloudConstants::shadow_map_size, CloudConstants::shadow_map_size)));
	table.Set(ID::TransientCloudShadowMap, TextureSize(TextureFormat::R11G11B10_FLOAT, uint2(CloudConstants::shadow_map_size, CloudConstants::shadow_map_size)));
	
	table.SwapHistory(ID::CloudRadianceTransferVolume0, ID::CloudRadianceTransferVolume1);
	table.SwapHistory(ID::FogRadianceTransferVolume0, ID::FogRadianceTransferVolume1);
	table.SwapHistory(ID::CloudShadowMap0, ID::CloudShadowMap1);
	
	table.Set(ID::CloudCullingCommands,          CloudCullingConstants::culling_command_count    * sizeof(uint2));
	table.Set(ID::CloudCullingIndirectArguments, (u32)CloudCullingIndirectArgumentsLayout::Count * sizeof(uint4));
	table.Set(ID::CloudCullingGrid,              CloudCullingConstants::grid_element_count       * sizeof(u32));
	
	table.Set(ID::VisibleMeshlets,             MeshletConstants::visible_meshlet_buffer_size         * sizeof(uint2));
	table.Set(ID::MeshEntityCullingCommands,   MeshletConstants::mesh_entity_culling_command_count   * sizeof(u32));
	table.Set(ID::MeshletGroupCullingCommands, MeshletConstants::meshlet_group_culling_command_count * sizeof(uint2));
	table.Set(ID::MeshletCullingCommands,      MeshletConstants::meshlet_culling_command_count       * sizeof(uint2));
	
	table.Set(ID::RtVisibleMeshlets,             MeshletConstants::max_total_blas_meshlets                * sizeof(uint2));
	table.Set(ID::RtMeshletGroupCullingCommands, MeshletConstants::rt_meshlet_group_culling_command_count * sizeof(uint2));
	table.Set(ID::RtMeshletCullingCommands,      MeshletConstants::rt_meshlet_culling_command_count       * sizeof(uint2));
	
	table.Set(ID::MeshletIndirectArguments,    (u32)MeshletCullingIndirectArgumentsLayout::Count     * sizeof(uint4));
	table.Set(ID::InstanceMeshletCounts,       mesh_entities->capacity * sizeof(u32));
	table.Set(ID::TlasMeshInstances,           mesh_entities->capacity * 64u);
	table.Set(ID::MeshletRtasIndirectArguments, (u32)MeshletRtasIndirectArgumentsLayout::Count * sizeof(u32));
	
	auto tlas_requirements = GetTlasMemoryRequirements(record_context->context, { mesh_entities->capacity });
	table.Set(ID::SceneTLAS, AlignUp(tlas_requirements.rtas_max_size_bytes, gpu_memory_page_size), Flags::UAV | Flags::RTAS);
	
	table.Set(ID::SceneRadiance,       TextureSize(TextureFormat::R16G16B16A16_FLOAT, render_target_size), Flags::UAV | Flags::RTV);
	table.Set(ID::DepthStencil,        TextureSize(TextureFormat::D32_FLOAT,          render_target_size), Flags::DSV);
	table.Set(ID::DepthStencilHistory, TextureSize(TextureFormat::D32_FLOAT,          render_target_size), Flags::DSV);
	table.Set(ID::MotionVectors,       TextureSize(TextureFormat::R16G16_FLOAT,       render_target_size), Flags::UAV);
	table.Set(ID::DepthMotionVectors,  TextureSize(TextureFormat::R16_FLOAT,          render_target_size), Flags::UAV);
	table.Set(ID::VisibilityBuffer,    TextureSize(TextureFormat::R32_UINT,           render_target_size), Flags::RTV);
	table.Set(ID::SceneRadianceResult, TextureSize(TextureFormat::R16G16B16A16_FLOAT, render_target_size), Flags::UAV);
	
	table.Set(ID::GBufferAlbedoMetalness, TextureSize(TextureFormat::R8G8B8A8_UNORM_SRGB, render_target_size), Flags::UAV);
	table.Set(ID::GBufferNormalRoughness, TextureSize(TextureFormat::R10G10B10A2_UNORM,   render_target_size), Flags::UAV);
	
	table.Set(ID::ReferencePathTracerRadiance,  TextureSize(TextureFormat::R32G32B32A32_FLOAT, render_target_size), Flags::UAV);
	table.Set(ID::GgxSingleScatteringEnergyLUT, TextureSize(TextureFormat::R10G10B10A2_UNORM, 32, 32), Flags::UAV);
	table.Set(ID::GgxPreintegratedBrdfLUT,      TextureSize(TextureFormat::R16G16_UNORM, 32, 32), Flags::UAV);
	
	table.Set(ID::CullingHZB, BuildHzbRenderPass::ComputeCullingHzbSize(render_target_size));
	table.Set(ID::ParallelReductionState, ParallelReductionSettings::build_state_size);
	
	table.Set(ID::LightCullingCommands,          LightCullingConstants::culling_command_count     * sizeof(uint2));
	table.Set(ID::LightCullingIndirectArguments, LightCullingConstants::culling_command_bin_count * sizeof(uint4));
	table.Set(ID::LightCullingGrid,              LightCullingConstants::grid_element_count        * sizeof(u32));
	
	table.Set(ID::LuminanceHistogram, ExposureSettings::histogram_bucket_count * sizeof(u32) + sizeof(u32));
	table.Set(ID::Exposure,           ExposureSettings::exposure_buffer_size * sizeof(float));
	table.Set(ID::ExposureTexture,    TextureSize(TextureFormat::R32_FLOAT, 1, 1)); // Used only for third party SDKs.
	
	table.Set(ID::DebugGeometryDepthStencil, TextureSize(TextureFormat::D32_FLOAT, render_target_size), Flags::DSV);
	table.Set(ID::DebugMeshInstances, DebugGeometrySettings::debug_mesh_instance_count * sizeof(DebugMeshInstance) * (u32)DebugMeshInstanceType::Count);
	table.Set(ID::DebugGeometryIndirectArguments, (u32)DebugMeshInstanceType::Count * 20u);
	
	auto visible_light_tile_list_size = DivideAndRoundUp(render_target_size, LightingConstants::visible_light_tile_size);
	table.Set(ID::VisibleLightTileList,      visible_light_tile_list_size.x * visible_light_tile_list_size.y * LightingConstants::visible_light_tile_area * sizeof(u32) * 2u);
	
	table.Set(ID::IndirectDiffuseTileCDF,    TextureSize(TextureFormat::R16_FLOAT, uint2(LightingConstants::cdf_hash_table_atlas_size, LightingConstants::cdf_hash_table_atlas_size), 1, LightingConstants::cdf_mip_count), Flags::UAV);
	table.Set(ID::IndirectDiffuseDirections, TextureSize(TextureFormat::R32_UINT,  uint2(LightingConstants::cdf_hash_table_atlas_size, LightingConstants::cdf_hash_table_atlas_size)), Flags::UAV);
	table.Set(ID::TileCdfSolidAngle,         TextureSize(TextureFormat::R16_FLOAT, uint2(LightingConstants::cdf_tile_size,             LightingConstants::cdf_tile_size)),             Flags::UAV);
	
	table.Set(ID::IndirectDiffuse, TextureSize(TextureFormat::R9G9B9E5_FLOAT, render_target_size), Flags::UAV);
	table.Set(ID::IndirectSpecular, TextureSize(TextureFormat::R9G9B9E5_FLOAT, render_target_size), Flags::UAV);
	
	table.Set(ID::RadianceHashTableKeys,   LightingConstants::radiance_hash_table_size * sizeof(u64) * 2u);
	table.Set(ID::RadianceHashTableValues, LightingConstants::radiance_hash_table_size * sizeof(u64) * 2u);
	
	table.Set(ID::CdfHashTableKeys,   LightingConstants::cdf_hash_table_size * sizeof(u64) * 2u);
	table.Set(ID::CdfHashTableValues, LightingConstants::cdf_hash_table_size * sizeof(u32));
	
	table.Set(ID::DenoiserDisocclusionMask,  TextureSize(TextureFormat::R8_UINT,        render_target_size), Flags::UAV);
	table.Set(ID::DenoiserRadianceHistoryS0, TextureSize(TextureFormat::R9G9B9E5_FLOAT, render_target_size), Flags::UAV);
	table.Set(ID::DenoiserRadianceHistoryS1, TextureSize(TextureFormat::R9G9B9E5_FLOAT, render_target_size), Flags::UAV);
	table.Set(ID::DenoiserRadianceHistoryD0, TextureSize(TextureFormat::R9G9B9E5_FLOAT, render_target_size), Flags::UAV);
	table.Set(ID::DenoiserRadianceHistoryD1, TextureSize(TextureFormat::R9G9B9E5_FLOAT, render_target_size), Flags::UAV);
	table.Set(ID::DenoiserRadianceSourceS,   TextureSize(TextureFormat::R9G9B9E5_FLOAT, render_target_size), Flags::UAV);
	table.Set(ID::DenoiserRadianceSourceD,   TextureSize(TextureFormat::R9G9B9E5_FLOAT, render_target_size), Flags::UAV);
	table.Set(ID::DenoiserAccumulatedFrameCount0,  TextureSize(TextureFormat::R8_UNORM, render_target_size), Flags::UAV);
	table.Set(ID::DenoiserAccumulatedFrameCount1,  TextureSize(TextureFormat::R8_UNORM, render_target_size), Flags::UAV);
	table.Set(ID::DenoiserVariance0,     TextureSize(TextureFormat::R16G16B16A16_FLOAT, render_target_size), Flags::UAV);
	table.Set(ID::DenoiserVariance1,     TextureSize(TextureFormat::R16G16B16A16_FLOAT, render_target_size), Flags::UAV);
	
	table.SwapHistory(ID::DepthStencil,                   ID::DepthStencilHistory);
	table.SwapHistory(ID::DenoiserAccumulatedFrameCount0, ID::DenoiserAccumulatedFrameCount1);
	table.SwapHistory(ID::DenoiserVariance0,              ID::DenoiserVariance1);
	
	// TODO: Do we want to allocate these resources externally so we don't allocate/deallocate them all the time?
	u32 height_field_size      = 2048;
	u32 height_field_mip_count = Math::Min(FirstBitHigh32(height_field_size) + 1, ParallelReductionSettings::max_mip_count + 1);
	table.Set(ID::TerrainHeightField0, TextureSize(TextureFormat::R32_FLOAT,    uint2(height_field_size, height_field_size), 1, height_field_mip_count));
	table.Set(ID::TerrainHeightField1, TextureSize(TextureFormat::R32_FLOAT,    uint2(height_field_size, height_field_size), 1, height_field_mip_count));
	table.Set(ID::TerrainMask0,        TextureSize(TextureFormat::R16_UNORM,    uint2(height_field_size, height_field_size), 1, height_field_mip_count));
	table.Set(ID::TerrainMask1,        TextureSize(TextureFormat::R16_UNORM,    uint2(height_field_size, height_field_size), 1, height_field_mip_count));
	table.Set(ID::TerrainPreviewMask,  TextureSize(TextureFormat::R8_UNORM,     uint2(height_field_size, height_field_size), 1, height_field_mip_count));
	table.Set(ID::TerrainFlowField,    TextureSize(TextureFormat::R16G16_FLOAT, uint2(height_field_size, height_field_size), 1, height_field_mip_count));
	table.Set(ID::TerrainFlowFieldX,   TextureSize(TextureFormat::R32_SINT,     uint2(height_field_size, height_field_size), 1, height_field_mip_count));
	table.Set(ID::TerrainFlowFieldY,   TextureSize(TextureFormat::R32_SINT,     uint2(height_field_size, height_field_size), 1, height_field_mip_count));
	table.Set(ID::TerrainFlowFieldW,   TextureSize(TextureFormat::R32_SINT,     uint2(height_field_size, height_field_size), 1, height_field_mip_count));
	table.Set(ID::TerrainErosionField, TextureSize(TextureFormat::R32_SINT,     uint2(height_field_size, height_field_size), 1, height_field_mip_count));
	
	auto& output_settings = renderer_world->output_settings;
	if (output_settings.mode == SceneOutputMode::ExternalRenderTarget) {
		table.Set(ID::ExternalOutput, output_settings.external.resource, output_settings.external.size);
	}
}

static void CopyCurrentToPreviousSceneConstants(SceneConstants& scene) {
	scene.prev_view_to_clip_coef = scene.view_to_clip_coef;
	scene.prev_clip_to_view_coef = scene.clip_to_view_coef;
	scene.prev_view_to_world     = scene.view_to_world;
	scene.prev_world_to_view     = scene.world_to_view;
	
	scene.prev_render_target_size     = scene.render_target_size;
	scene.inv_prev_render_target_size = scene.inv_render_target_size;
	
	scene.prev_jitter_offset_pixels = scene.jitter_offset_pixels;
	scene.prev_jitter_offset_ndc    = scene.jitter_offset_ndc;
	
	scene.prev_world_space_camera_position = scene.world_space_camera_position;
}

static void CreateSceneConstants(RecordContext* record_context, uint2 render_target_size, WorldEntitySystem* world_system, AssetEntitySystem* asset_system, WorldEntityQuery world_entity, CameraEntityQuery camera_entity, Array<GpuComponentUploadBuffer>& gpu_uploads) {
	auto& renderer_world = *world_entity.renderer_world;
	auto& scene  = renderer_world.scene_constants;
	auto& camera = *camera_entity.camera;
	
	bool is_temporal_reset = (scene.frame_index == 0);
	
	if (is_temporal_reset == false) CopyCurrentToPreviousSceneConstants(scene);
	
	scene.render_target_size     = float2(render_target_size);
	scene.inv_render_target_size = float2(1.f) / scene.render_target_size;
	if (camera.transform_type == CameraTransformType::Perspective) {
		scene.view_to_clip_coef = Math::PerspectiveViewToClip(camera.vertical_fov_degrees * Math::degrees_to_radians, renderer_world.window_size, camera.near_depth);
		scene.clip_to_view_coef = Math::ViewToClipInverse(scene.view_to_clip_coef);
	} else {
		scene.view_to_clip_coef = Math::OrthographicViewToClip(renderer_world.window_size * camera.vertical_fov_degrees * (1.f / renderer_world.window_size.x), 1024.f);
		scene.clip_to_view_coef = Math::ViewToClipInverse(scene.view_to_clip_coef);
	}
	
	auto world_space_camera_position = camera_entity.position->position;
	auto view_to_world_rotation = Math::QuatToRotationMatrix(camera_entity.rotation->rotation);
	scene.view_to_world.r0 = float4(view_to_world_rotation.r0, world_space_camera_position.x);
	scene.view_to_world.r1 = float4(view_to_world_rotation.r1, world_space_camera_position.y);
	scene.view_to_world.r2 = float4(view_to_world_rotation.r2, world_space_camera_position.z);
	
	auto world_to_view_rotation = Math::Transpose(view_to_world_rotation);
	auto view_space_camera_position = world_to_view_rotation * world_space_camera_position;
	scene.world_to_view.r0 = float4(world_to_view_rotation.r0, -view_space_camera_position.x);
	scene.world_to_view.r1 = float4(world_to_view_rotation.r1, -view_space_camera_position.y);
	scene.world_to_view.r2 = float4(world_to_view_rotation.r2, -view_space_camera_position.z);
	
	if (renderer_world.debug_freeze_culling_camera.enabled == false) {
		scene.culling_prev_world_to_view     = scene.culling_world_to_view;
		scene.culling_prev_view_to_clip_coef = scene.culling_view_to_clip_coef;
		
		scene.culling_world_to_view     = scene.world_to_view;
		scene.culling_view_to_clip_coef = scene.view_to_clip_coef;
		scene.meshlet_world_to_pixel_scale = scene.view_to_clip_coef.x * scene.render_target_size.x * 0.5f / Math::Max(renderer_world.meshlet_target_error_pixels, 1.f);
		scene.world_space_camera_position  = world_space_camera_position;
		
		auto culling_hzb_size = GetTextureSize(record_context, VirtualResourceID::CullingHZB);
		scene.culling_hzb_size     = float2(culling_hzb_size);
		scene.inv_culling_hzb_size = float2(1.f) / scene.culling_hzb_size;
		
		renderer_world.debug_freeze_culling_camera.view_to_world_rotation = camera_entity.rotation->rotation;
	}
	
	if (is_temporal_reset) CopyCurrentToPreviousSceneConstants(scene);
	
	
	if (world_entity.anti_aliasing_settings->method != AntiAliasingMethod::None) {
		u32 jitter_frame_index = (record_context->frame_index % 16);
		scene.jitter_offset_pixels = float2(Math::HaltonSequence(jitter_frame_index, 2), Math::HaltonSequence(jitter_frame_index, 3)) - 0.5f;
		scene.jitter_offset_ndc    = scene.jitter_offset_pixels * float2(2.f, 2.f) / scene.render_target_size;
	} else {
		scene.jitter_offset_pixels = 0.f;
		scene.jitter_offset_ndc    = 0.f;
	}
	
	u64 blue_noise_offset_hash = ComputeHash64(record_context->frame_index / 32u);
	scene.blue_noise_base_offset = uint2((u32)blue_noise_offset_hash, (u32)(blue_noise_offset_hash >> 32u));
	
	
	scene.frame_index           = (u32)record_context->frame_index;
	scene.mouse_cursor_position = renderer_world.mouse_cursor_position;
	scene.feature_flags         = SceneFeatureFlags::None;
	
	scene.exposure_estimate      = renderer_world.automatic_exposure_histogram.final_exposure;
	scene.exposure_history_ratio = scene.exposure_estimate * scene.inv_exposure_estimate;
	scene.inv_exposure_estimate  = 1.f / scene.exposure_estimate;
	
	scene.texture_world_to_pixel_scale = scene.view_to_clip_coef.x * scene.render_target_size.x * 0.5f;
	
	
	{
		bool should_reset_path_tracer =
			renderer_world.reset_reference_path_tracer ||
			memcmp(&scene.view_to_world, &scene.prev_view_to_world, sizeof(float3x4)) != 0 ||
			memcmp(&scene.view_to_clip_coef, &scene.prev_view_to_clip_coef, sizeof(float4)) != 0 ||
			memcmp(&scene.render_target_size, &scene.prev_render_target_size, sizeof(float2)) != 0 ||
			gpu_uploads.count != 0;
		
		scene.reference_path_tracer_percent = renderer_world.reference_path_tracer_percent;
		
		if (should_reset_path_tracer) {
			renderer_world.reset_reference_path_tracer = false;
			scene.path_tracer_accumulated_frame_count = 0;
		}
		
		if (renderer_world.reference_path_tracer_percent != 0.f) {
			scene.path_tracer_accumulated_frame_count += 1;
		} else {
			scene.path_tracer_accumulated_frame_count = 0;
		}
	}
	
	
	if (world_entity.global_light_entity->guid != 0) {
		auto global_light_entity = QueryEntityByGUID<LightEntityQuery>(*world_system, world_entity.global_light_entity->guid);
		scene.global_light_entity_index = global_light_entity.entity_id.index;
		
		scene.atmosphere.world_space_sun_direction = global_light_entity.rotation->rotation * float3(0.f, 0.f, 1.f);
		scene.atmosphere.sun_color                 = global_light_entity.light->color;
		scene.atmosphere.sun_irradiance            = global_light_entity.light->irradiance;
	} else {
		scene.global_light_entity_index = u32_max;
		
		scene.atmosphere.sun_color      = 0.f;
		scene.atmosphere.sun_irradiance = 0.f;
	}
	
	{
		auto& cloud_settings = *world_entity.cloud_settings;
		
		if (cloud_settings.is_enabled) {
			scene.feature_flags |= SceneFeatureFlags::Clouds;
		}
		
		scene.clouds.world_space_size        = float3(CloudConstants::cloud_volume_size) * cloud_settings.voxel_size_meters;
		scene.clouds.world_space_position    = cloud_settings.world_space_position - scene.clouds.world_space_size * 0.5f;
		scene.clouds.inv_world_space_size    = float3(1.f) / scene.clouds.world_space_size;
		scene.clouds.scattering_coefficients = cloud_settings.scattering_coefficients;
		scene.clouds.absorption_coefficients = cloud_settings.absorption_coefficients;
		scene.clouds.extinction_coefficients = cloud_settings.scattering_coefficients + cloud_settings.absorption_coefficients;
		scene.clouds.dual_hg_parameters      = cloud_settings.dual_hg_parameters;
		scene.clouds.density_noise_scale     = 1.f / Math::Max(cloud_settings.density_noise_tiling, 1.f);
		scene.clouds.absorption_probability  = scene.clouds.absorption_coefficients / scene.clouds.extinction_coefficients;
		scene.clouds.scattering_probability  = scene.clouds.scattering_coefficients / scene.clouds.extinction_coefficients;
		scene.clouds.inv_extinction_coefficients = 1.f / scene.clouds.extinction_coefficients;
		
		auto density_noise_offset = -renderer_world.time * (double)cloud_settings.density_noise_scroll_speed * (double)scene.clouds.density_noise_scale;
		scene.clouds.density_noise_offset = float2(
			(float)fmod(cos(cloud_settings.density_noise_scroll_heading) * density_noise_offset, 1.0),
			(float)fmod(sin(cloud_settings.density_noise_scroll_heading) * density_noise_offset, 1.0)
		);
		
		if (cloud_settings.density_noise.guid != 0) {
			auto asset = QueryEntityByGUID<TextureAssetType>(*asset_system, cloud_settings.density_noise.guid);
			auto size = asset.runtime_data_layout->size;
			
			asset.cpu_streaming_requests->RequestMinimumResidency(size.x);
			
			float lighting_volume_voxel_size       = scene.clouds.world_space_size.x / CloudConstants::lighting_volume_size.x;
			float noise_texels_per_meter           = (float)size.x * scene.clouds.density_noise_scale;
			float lighting_volume_noise_mip_offset = roundf(log2f(lighting_volume_voxel_size * noise_texels_per_meter));
			float raymarch_noise_mip_scale         = noise_texels_per_meter * (scene.clip_to_view_coef.x * scene.inv_render_target_size.x * 2.f);
			
			scene.clouds.lighting_volume_noise_mip_offset = lighting_volume_noise_mip_offset;
			scene.clouds.raymarch_noise_mip_scale         = raymarch_noise_mip_scale;
			scene.clouds.density_noise_index              = asset.descriptor_allocation->index;
		} else {
			scene.clouds.density_noise_index = 0;
		}
		
		{
			float3x3 world_to_view_rotation = Math::BuildOrthonormalBasis(scene.atmosphere.world_space_sun_direction);
			float3x3 view_to_world_rotation = Math::Transpose(world_to_view_rotation);
			
			float3 cloud_aabb_min = scene.clouds.world_space_position;
			float3 cloud_aabb_max = scene.clouds.world_space_position + scene.clouds.world_space_size;
			
			float3 aabb_min = +FLT_MAX;
			float3 aabb_max = -FLT_MAX;
			for (u32 i = 0; i < 8; i += 1) {
				auto uv_corner = float3(uint3(i, i >> 1, i >> 2) & 0x1);
				auto world_space_corner = Math::Lerp(cloud_aabb_min, cloud_aabb_max, uv_corner);
				auto shadow_view_space_corner = world_to_view_rotation * world_space_corner;
				
				aabb_min = Math::Min(aabb_min, shadow_view_space_corner);
				aabb_max = Math::Max(aabb_max, shadow_view_space_corner);
			}
			
			float3 view_space_shadow_position = float3((aabb_min.xy + aabb_max.xy) * 0.5f, aabb_min.z);
			scene.clouds.world_to_view.r0 = float4(world_to_view_rotation.r0, -view_space_shadow_position.x);
			scene.clouds.world_to_view.r1 = float4(world_to_view_rotation.r1, -view_space_shadow_position.y);
			scene.clouds.world_to_view.r2 = float4(world_to_view_rotation.r2, -view_space_shadow_position.z);
			
			float3 world_space_shadow_position = view_to_world_rotation * view_space_shadow_position;
			scene.clouds.view_to_world.r0 = float4(view_to_world_rotation.r0, world_space_shadow_position.x);
			scene.clouds.view_to_world.r1 = float4(view_to_world_rotation.r1, world_space_shadow_position.y);
			scene.clouds.view_to_world.r2 = float4(view_to_world_rotation.r2, world_space_shadow_position.z);
			
			scene.clouds.view_to_clip_coef = Math::OrthographicViewToClip(aabb_max.xy - aabb_min.xy, aabb_max.z - aabb_min.z);
			scene.clouds.clip_to_view_coef = Math::ViewToClipInverse(scene.clouds.view_to_clip_coef);
		}
	}
	
	{
		auto& fog_settings = *world_entity.fog_settings;
		
		if (fog_settings.is_enabled) {
			scene.feature_flags |= SceneFeatureFlags::Fog;
		}
		
		scene.fog.world_space_size        = float3(CloudConstants::cloud_volume_size) * fog_settings.voxel_size_meters;
		scene.fog.world_space_position    = fog_settings.world_space_position - scene.fog.world_space_size * 0.5f;
		scene.fog.inv_world_space_size    = float3(1.f) / scene.fog.world_space_size;
		scene.fog.scattering_coefficients = fog_settings.scattering_coefficients;
		scene.fog.absorption_coefficients = fog_settings.absorption_coefficients;
		scene.fog.extinction_coefficients = fog_settings.scattering_coefficients + fog_settings.absorption_coefficients;
		scene.fog.height_falloff          = Math::LOG_E_TWO / fog_settings.half_density_height;
		scene.fog.absorption_probability  = scene.fog.absorption_coefficients / scene.fog.extinction_coefficients;
		scene.fog.scattering_probability  = scene.fog.scattering_coefficients / scene.fog.extinction_coefficients;
		scene.fog.inv_extinction_coefficients = 1.f / scene.fog.extinction_coefficients;
		
		float max_height = logf(CloudConstants::extinction_coefficients_threshold * scene.fog.inv_extinction_coefficients) / -scene.fog.height_falloff;
		scene.fog.world_space_size.z     = Math::Min(scene.fog.world_space_size.z, max_height);
		scene.fog.inv_world_space_size.z = 1.f / scene.fog.world_space_size.z;
	}
	
	for (u32 i = 0; i < LightCullingConstants::grid_cascade_count; i += 1) {
		float grid_cell_size_next_level = LightCullingConstants::grid_cell_size * (1u << Math::Min(i + 1u, LightCullingConstants::grid_cascade_count - 1));
		float grid_cell_size            = LightCullingConstants::grid_cell_size * (1u << i);
		
		auto& cascade_desc = scene.light_grid_cascade_descs[i];
		cascade_desc.w = grid_cell_size * LightCullingConstants::grid_size_cells;
		cascade_desc.x = roundf(scene.world_space_camera_position.x / grid_cell_size_next_level) * grid_cell_size_next_level - cascade_desc.w * 0.5f;
		cascade_desc.y = roundf(scene.world_space_camera_position.y / grid_cell_size_next_level) * grid_cell_size_next_level - cascade_desc.w * 0.5f;
		cascade_desc.z = roundf(scene.world_space_camera_position.z / grid_cell_size_next_level) * grid_cell_size_next_level - cascade_desc.w * 0.5f;
	}
	
	
	scene.radiance_hash_table_distance_to_cell_size_scale   = world_entity.lighting_settings->radiance_hash_table_target_cell_size_pixels * (scene.clip_to_view_coef.x * scene.inv_render_target_size.x * 2.f);
	scene.cdf_hash_table_distance_to_cell_size_scale        = world_entity.lighting_settings->cdf_hash_table_target_cell_size_pixels      * (scene.clip_to_view_coef.x * scene.inv_render_target_size.x * 2.f);
	
	scene.radiance_cache_target_size = float2(AlignUp(DivideAndRoundUp(render_target_size, LightingConstants::radiance_cache_strata_size), 16u));
	scene.inv_radiance_cache_target_size = float2(1.f) / scene.radiance_cache_target_size;
	
	scene.indirect_lighting_min_roughness = world_entity.lighting_settings->indirect_lighting_min_roughness;
	
	scene.visible_light_tile_list_size = DivideAndRoundUp(render_target_size, LightingConstants::visible_light_tile_size);
	scene.wrs_min_light_weight = world_entity.lighting_settings->wrs_min_light_weight;
	
	// TODO: Support orthographic cameras.
	if (Math::IsPerspectiveMatrix(scene.view_to_clip_coef)) {
		compile_const float2 corners_uv[4] = {
			float2(0.f, 0.f),
			float2(1.f, 0.f),
			float2(0.f, 1.f),
			float2(1.f, 1.f),
		};
		
		compile_const float shadow_map_size     = (float)FogConstants::shadow_map_size;
		compile_const float inv_shadow_map_size = 1.f / shadow_map_size;
		
		float3 world_space_direction = scene.atmosphere.world_space_sun_direction;
		float3 view_space_direction  = scene.world_to_view * float4(world_space_direction, 0.f);
		float4 clip_space_direction  = Math::TransformViewToClipSpaceDirection(view_space_direction, scene.view_to_clip_coef);
		
		float2 sun_direction_uv = Math::NdcToScreenUv(clip_space_direction.xy / clip_space_direction.w);
		scene.fog.sun_direction_uv = sun_direction_uv;
		
		u32 valid_edge_mask = 0;
		valid_edge_mask |= Math::Cross(corners_uv[0] - sun_direction_uv, corners_uv[1] - sun_direction_uv) > 0.f ? 0x1 : 0x0;
		valid_edge_mask |= Math::Cross(corners_uv[1] - sun_direction_uv, corners_uv[3] - sun_direction_uv) > 0.f ? 0x2 : 0x0;
		valid_edge_mask |= Math::Cross(corners_uv[3] - sun_direction_uv, corners_uv[2] - sun_direction_uv) > 0.f ? 0x4 : 0x0;
		valid_edge_mask |= Math::Cross(corners_uv[2] - sun_direction_uv, corners_uv[0] - sun_direction_uv) > 0.f ? 0x8 : 0x0;
		
		float edge_texel_sizes[4] = {};
		float edge_texel_size_sum = 0.f;
		for (u32 i = 0; i < 4; i += 1) {
			edge_texel_sizes[i] = edge_texel_size_sum;
			
			bool is_valid_edge = (valid_edge_mask & (1u << i)) != 0;
			edge_texel_size_sum += is_valid_edge ? (float)render_target_size[i & 0x1] : 0.f;
		}
		
		float epipolar_shadow_u_ranges[5] = {};
		for (u32 i = 0; i < 4; i += 1) {
			epipolar_shadow_u_ranges[i] = roundf((edge_texel_sizes[i] / edge_texel_size_sum) * shadow_map_size) * inv_shadow_map_size;
		}
		epipolar_shadow_u_ranges[4] = 1.f;
		
		for (u32 i = 0; i < 4; i += 1) {
			auto packed_range = Math::EncodeR16G16_FLOAT(float2(epipolar_shadow_u_ranges[i], epipolar_shadow_u_ranges[i + 1]));
			
			// Flip the direction of the bottom and left edges.
			packed_range = i >= 2 ? float16x2(packed_range.y, packed_range.x) : packed_range;
			
			memcpy(&scene.fog.epipolar_shadow_u_ranges[i], &packed_range, sizeof(u32));
		}
	} else {
		scene.fog.sun_direction_uv         = {};
		scene.fog.epipolar_shadow_u_ranges = {};
	}
	
	auto gpu_scene_constants = AllocateGpuComponentUploadBuffer(record_context, 1, world_entity.gpu_scene_constants);
	AppendGpuTransferCommand(gpu_scene_constants, 0, scene);
	ArrayAppend(gpu_uploads, record_context->alloc, gpu_scene_constants);
}

void BuildRenderPassesForFrame(RendererContext* renderer_context, RecordContext* record_context, WorldEntitySystem* world_system, AssetEntitySystem* asset_system, u64 world_entity_guid, Array<GpuComponentUploadBuffer> gpu_uploads, u32 view_index, u32 view_count) {
	ProfilerScope("BuildRenderPassesForFrame");
	
	auto world_entity  = QueryEntityByGUID<WorldEntityQuery>(*world_system,  world_entity_guid);
	auto camera_entity = QueryEntityByGUID<CameraEntityQuery>(*world_system, world_entity.camera_entity->guid);
	auto& renderer_world = *world_entity.renderer_world;
	
	// Clamp render target size to a reasonable minimum. Aspect ratio for view to clip is still computed using unclamped values.
	uint2 render_target_size = uint2((u32)Math::Max(renderer_world.window_size.x, 32.f), (u32)Math::Max(renderer_world.window_size.y, 32.f));
	
	BuildResourceTable(record_context, world_system, &renderer_world, render_target_size);
	CreateSceneConstants(record_context, render_target_size, world_system, asset_system, world_entity, camera_entity, gpu_uploads);
	
	
	RenderPassArray render_passes;
	render_passes.alloc                = record_context->alloc;
	render_passes.frame_index          = record_context->frame_index;
	render_passes.view_index           = view_index;
	render_passes.enable_async_compute = renderer_world.enable_async_compute;
	
	bool is_first_view = (view_index == 0);
	bool is_last_view  = (view_index == view_count - 1);
	
	auto& last_frame_submit_end = renderer_context->last_frame_submit_end;
	if (last_frame_submit_end.submit_index == 0) {
		last_frame_submit_end = render_passes.AddSignal(CommandQueueType::Graphics);
	}
	render_passes.AddWait(CommandQueueType::Compute, last_frame_submit_end);
	
	{
		render_passes.PushQueue(CommandQueueType::Compute);
		defer{ render_passes.PopQueue(); };
		
		auto& entity_system_update = render_passes.Add<EntitySystemUpdateRenderPass>();
		entity_system_update.world_system = world_system;
		entity_system_update.asset_system = asset_system;
		entity_system_update.gpu_uploads  = gpu_uploads;
		
		auto& meshlet_clear_buffers = render_passes.Add<MeshletClearBuffersRenderPass>();
		meshlet_clear_buffers.world_system              = world_system;
		meshlet_clear_buffers.global_light_entity_index = renderer_world.scene_constants.global_light_entity_index;
		meshlet_clear_buffers.clear_streaming_feedback  = is_first_view; // Streaming feedback buffers are shared across all views. Clear only for the first view.
		
		auto& debug_geometry_clear_buffers = render_passes.Add<DebugGeometryClearBuffersRenderPass>();
		debug_geometry_clear_buffers.debug_geometry_buffer = &renderer_context->debug_geometry_buffer;
		
		// Streaming system updates.
		if (is_first_view) {
			auto& update_mesh_asset_allocations = render_passes.Add<UpdateMeshAssetAllocationsRenderPass>();
			update_mesh_asset_allocations.mesh_streaming_system = renderer_context->mesh_streaming_system;
			
			auto& update_meshlet_page_table = render_passes.Add<UpdateMeshletPageTableRenderPass>();
			update_meshlet_page_table.meshlet_streaming_system = renderer_context->meshlet_streaming_system;
			
			auto& meshlet_rtas_decode_vertex_buffer = render_passes.Add<MeshletRtasDecodeVertexBufferRenderPass>();
			meshlet_rtas_decode_vertex_buffer.meshlet_streaming_system = renderer_context->meshlet_streaming_system;
			
			auto& meshlet_rtas_build = render_passes.Add<MeshletRtasBuildRenderPass>();
			meshlet_rtas_build.meshlet_streaming_system  = renderer_context->meshlet_streaming_system;
			meshlet_rtas_build.mesh_asset_buffer_address = renderer_context->mesh_asset_buffer_address;
			meshlet_rtas_build.scratch_buffer_address    = renderer_context->streaming_scratch_buffer_address;
			
			auto& meshlet_rtas_write_offsets = render_passes.Add<MeshletRtasWriteOffsetsRenderPass>();
			meshlet_rtas_write_offsets.meshlet_streaming_system    = renderer_context->meshlet_streaming_system;
			meshlet_rtas_write_offsets.meshlet_rtas_buffer_address = renderer_context->meshlet_rtas_buffer_address;
			
			auto& meshlet_rtas_update_offsets = render_passes.Add<MeshletRtasUpdateOffsetsRenderPass>();
			meshlet_rtas_update_offsets.meshlet_streaming_system    = renderer_context->meshlet_streaming_system;
			meshlet_rtas_update_offsets.meshlet_rtas_buffer_address = renderer_context->meshlet_rtas_buffer_address;
			
			auto& meshlet_allocate_streaming_feedback = render_passes.Add<MeshletAllocateStreamingFeedbackRenderPass>();
			meshlet_allocate_streaming_feedback.asset_system = asset_system;
		}
		
		render_passes.Add<TransmittanceLutRenderPass>();
		render_passes.Add<MultipleScatteringLutRenderPass>();
		render_passes.Add<SkyPanoramaLutRenderPass>();
	}
	
	render_passes.AddWait(CommandQueueType::Graphics, render_passes.AddSignal(CommandQueueType::Compute));
	
	{
		render_passes.PushQueue(CommandQueueType::Compute);
		defer{ render_passes.PopQueue(); };
		
		{
			auto& light_entity_culling = render_passes.Add<LightEntityCullingRenderPass>();
			light_entity_culling.world_system = world_system;
			
			render_passes.Add<LightCullingRenderPass>();
			render_passes.Add<LightListRenderPass>();
		}
		
		{
			auto& raytracing_mesh_entity_culling = render_passes.Add<MeshEntityCullingRenderPass>("RaytracingMeshEntityCulling"_sl);
			raytracing_mesh_entity_culling.pass = MeshletCullingPass::Raytracing;
			raytracing_mesh_entity_culling.world_system = world_system;
			
			render_passes.Add<MeshletGroupCullingRenderPass>("RaytracingMeshletGroupCulling"_sl).pass = MeshletCullingPass::Raytracing;
			render_passes.Add<MeshletCullingRenderPass>("RaytracingMeshletCulling"_sl).pass = MeshletCullingPass::Raytracing;
		}
		
		{
			auto& meshlet_blas_build_indirect_arguments = render_passes.Add<MeshletBlasBuildIndirectArgumentsRenderPass>();
			meshlet_blas_build_indirect_arguments.world_system = world_system;
			meshlet_blas_build_indirect_arguments.scratch_buffer_address = renderer_context->streaming_scratch_buffer_address;
			
			auto& meshlet_blas_write_addresses = render_passes.Add<MeshletBlasWriteAddressesRenderPass>();
			meshlet_blas_write_addresses.meshlet_rtas_buffer_address = renderer_context->meshlet_rtas_buffer_address;
			
			auto& build_tlas = render_passes.Add<BuildTlasRenderPass>();
			build_tlas.world_system = world_system;
		}
	}
	
	{
		render_passes.Add<MeshEntityCullingRenderPass>().world_system = world_system;
		render_passes.Add<MeshletGroupCullingRenderPass>();
		render_passes.Add<MeshletCullingRenderPass>();
		render_passes.Add<VisibilityBufferLaydownRenderPass>();
	}
	
	if (renderer_world.debug_freeze_culling_camera.enabled == false) {
		render_passes.Add<BuildHzbRenderPass>();
		
		render_passes.Add<MeshEntityCullingRenderPass>("DisocclusionMeshEntityCulling"_sl).pass = MeshletCullingPass::Disocclusion;
		render_passes.Add<MeshletGroupCullingRenderPass>("DisocclusionMeshletGroupCulling"_sl).pass = MeshletCullingPass::Disocclusion;
		render_passes.Add<MeshletCullingRenderPass>("DisocclusionMeshletCulling"_sl).pass = MeshletCullingPass::Disocclusion;
		render_passes.Add<VisibilityBufferLaydownRenderPass>("DisocclusionVisibilityBufferLaydown"_sl).pass = MeshletCullingPass::Disocclusion;
		
		render_passes.Add<BuildHzbRenderPass>();
	}
	
	render_passes.Add<VisibilityBufferResolveRenderPass>();
	
	// TODO: Generate energy compensation LUT once on startup, or save it as dds and load it from disk.
	render_passes.Add<EnergyCompensationLutRenderPass>();
	render_passes.Add<DenoiserDisocclusionMaskRenderPass>();
	
	if (renderer_world.enable_debug_readback) {
		auto& debug_redback = render_passes.Add<DebugReadbackRenderPass>();
		debug_redback.readback_queue = &renderer_world.debug_readback_queue;
	} else {
		renderer_world.debug_readback_queue = {};
	}
	
	
	render_passes.AddWait(CommandQueueType::Graphics, render_passes.AddSignal(CommandQueueType::Compute)); 
	
	{
		render_passes.PushQueue(CommandQueueType::Compute);
		defer{ render_passes.PopQueue(); };
		
		{
			auto& cloud_entity_culling = render_passes.Add<CloudEntityCullingRenderPass>();
			cloud_entity_culling.world_system = world_system;
			
			render_passes.Add<CloudCullingRenderPass>();
			render_passes.Add<BuildCloudUpdateListRenderPass>();
			
			auto& composite_cloud_volume = render_passes.Add<CompositeCloudVolumeRenderPass>();
			composite_cloud_volume.world_system = world_system;
			
			render_passes.Add<BuildCloudVolumeMaskRenderPass>();
		}
		
		{
			render_passes.Add<CloudOpticalDepthVolumeRenderPass>();
			render_passes.Add<RadianceTransferVolumeRenderPass>();
			render_passes.Add<CloudShadowMapFilterRenderPass>();
			render_passes.Add<FogEpipolarShadowMapRenderPass>();
		}
	}
	
	render_passes.Add<AtmosphereCompositeRenderPass>();
	
	
	auto& copy_meshlet_culling_statistics = render_passes.Add<CopyMeshletCullingStatisticsRenderPass>();
	copy_meshlet_culling_statistics.readback_queue = &renderer_world.meshlet_culling_statistics_readback_queue;
	
	// Streaming feedback buffers are shared across all views. Readback only for the last view.
	if (is_last_view) {
		auto& copy_streaming_feedback = render_passes.Add<CopyStreamingFeedbackRenderPass>();
		copy_streaming_feedback.meshlet_streaming_feedback_queue = &renderer_context->meshlet_streaming_feedback_queue;
		copy_streaming_feedback.mesh_streaming_feedback_queue    = &renderer_context->mesh_streaming_feedback_queue;
		copy_streaming_feedback.texture_streaming_feedback_queue = &renderer_context->texture_streaming_feedback_queue;
	}
	
	{
		render_passes.Add<RadianceCacheTraceRenderPass>();
		render_passes.Add<RadianceCacheUpdateRenderPass>();
		
		render_passes.Add<IndirectDiffuseRenderPass>();
		render_passes.Add<IndirectSpecularRenderPass>();
		
		render_passes.Add<UpdateCdfHashTableRenderPass>();
		render_passes.Add<IndirectDiffuseTileCdfRenderPass>();
	}
	
	{
		render_passes.Add<DeferredLightingRenderPass>();
		render_passes.Add<BuildVisibleLightTileListRenderPass>();
	}
	
	{
		render_passes.Add<LightingTemporalDenoiserRenderPass>();
		render_passes.Add<LightingSpatialDenoiserRenderPass>();
	}
	
	render_passes.AddWait(CommandQueueType::Graphics, render_passes.AddSignal(CommandQueueType::Compute)); 
	
	render_passes.Add<VolumeRaymarchRenderPass>();
	
	if (renderer_world.reference_path_tracer_percent != 0.f) {
		render_passes.Add<ReferencePathTracerRenderPass>();
	}
	
	if (renderer_world.enable_terrain_editor_preview) {
		render_passes.Add<TerrainEditorLayersRenderPass>().world_system = world_system;
		render_passes.Add<TerrainEditorBuildPreviewRenderPass>().world_system = world_system;
		render_passes.Add<TerrainEditorTracePreviewRenderPass>().world_system = world_system;
	} else {
		TerrainEditorLayersRenderPass::InvalidateBuildStates(world_system);
	}
	
	
	bool enable_debug_visalization = (renderer_world.debug_visualization_mode != DebugVisualizationMode::None);
	bool is_hdr_debug_visalization = ((u32)DebugVisualizationMode::HdrOutput & (1u << (u32)renderer_world.debug_visualization_mode)) != 0;
	{
		auto& debug_geometry = render_passes.Add<DebugGeometryRenderPass>();
		debug_geometry.debug_mesh_instance_arrays = renderer_world.debug_mesh_instance_arrays;
		debug_geometry.debug_geometry_buffer      = &renderer_context->debug_geometry_buffer;
		
		if (enable_debug_visalization && is_hdr_debug_visalization) {
			auto& debug_visualization = render_passes.Add<DebugVisualizationRenderPass>();
			debug_visualization.scene_radiance = VirtualResourceID::SceneRadiance;
			debug_visualization.mode           = renderer_world.debug_visualization_mode;
			debug_visualization.heatmap_scale  = renderer_world.debug_visualization_heatmap_scale;
		}
	}
	
	
	auto scene_radiance = VirtualResourceID::SceneRadianceResult;
	if (world_entity.anti_aliasing_settings->method == AntiAliasingMethod::DLSS) {
		auto& dlss = render_passes.Add<DlssRenderPass>();
		dlss.jitter_offset_pixels = renderer_world.scene_constants.jitter_offset_pixels;
		dlss.exposure_estimate    = renderer_world.scene_constants.exposure_estimate;
	} else if (world_entity.anti_aliasing_settings->method == AntiAliasingMethod::XeSS) { 
		auto& xess = render_passes.Add<XessRenderPass>();
		xess.jitter_offset_pixels = renderer_world.scene_constants.jitter_offset_pixels;
		xess.exposure_estimate    = renderer_world.scene_constants.exposure_estimate;
	} else {
		scene_radiance = VirtualResourceID::SceneRadiance;
	}
	
	auto& automatic_exposure = render_passes.Add<AutomaticExposureRenderPass>();
	automatic_exposure.exposure_settings = *world_entity.exposure_settings;
	automatic_exposure.delta_time        = renderer_world.delta_time;
	automatic_exposure.automatic_exposure_readback_queue = &renderer_world.automatic_exposure_readback_queue;
	
	auto& tone_mapping = render_passes.Add<ToneMappingRenderPass>();
	tone_mapping.tone_mapping_settings = *world_entity.tone_mapping_settings;
	tone_mapping.scene_radiance        = scene_radiance;
	
	
	{
		if (enable_debug_visalization && is_hdr_debug_visalization == false) {
			auto& debug_visualization = render_passes.Add<DebugVisualizationRenderPass>();
			debug_visualization.scene_radiance = scene_radiance;
			debug_visualization.mode           = renderer_world.debug_visualization_mode;
			debug_visualization.heatmap_scale  = renderer_world.debug_visualization_heatmap_scale;
		}
		
		if (renderer_world.output_screenshot_state.readback_state != ScreenshotReadbackState::None) {
			auto& screenshot_readback = render_passes.Add<DebugScreenshotReadbackRenderPass>();
			screenshot_readback.state = &renderer_world.output_screenshot_state;
			screenshot_readback.render_target_id = scene_radiance;
		}
	}
	
	
	auto& output_settings = renderer_world.output_settings;
	
	auto scene_output = scene_radiance;
	if (output_settings.mode == SceneOutputMode::ExternalRenderTarget) {
		tone_mapping.external_output = VirtualResourceID::ExternalOutput;
		tone_mapping.output_offset   = output_settings.external.output_offset;
		scene_output = VirtualResourceID::ExternalOutput;
	}
	
	CreateResourceDescriptor(record_context, HLSL::Texture2D<float4>(scene_output), output_settings.descriptor_index);
	
	last_frame_submit_end = render_passes.AddSignal(CommandQueueType::Graphics);
	
	if (is_last_view) {
		render_passes.Add<ImGuiRenderPass>();
	}
	
	ReplayRenderPasses(render_passes, record_context);
}

GpuComponentUploadBuffer AllocateGpuComponentUploadBuffer(RecordContext* record_context, u32 stride, u32 count, GpuAddress dst_data_gpu_address, GpuAddress dst_prev_data_gpu_address) {
	auto [data_gpu_address,    data_cpu_address]    = AllocateTransientUploadBuffer<u8,  16u>(record_context, count * stride);
	auto [indices_gpu_address, indices_cpu_address] = AllocateTransientUploadBuffer<u32, 16u>(record_context, count);
	
	GpuComponentUploadBuffer result;
	result.count  = 0;
	result.stride = stride;
	result.data_cpu_address     = data_cpu_address;
	result.indices_cpu_address  = indices_cpu_address;
	result.data_gpu_address     = data_gpu_address;
	result.indices_gpu_address  = indices_gpu_address;
	result.dst_data_gpu_address = dst_data_gpu_address;
	result.dst_prev_data_gpu_address = dst_prev_data_gpu_address;
	
	return result;
}
