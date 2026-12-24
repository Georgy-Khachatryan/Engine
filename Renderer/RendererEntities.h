#pragma once
#include "Basic/Basic.h"
#include "Basic/BasicMath.h"
#include "EntitySystem/EntitySystem.h"
#include "EntitySystem/Components.h"
#include "GraphicsApi/GraphicsApiTypes.h"

struct CloudVolumeEntityType;
struct DebugMeshInstanceArray;
struct GpuComponentUploadBuffer;
struct LightEntityType;
struct MeshEntityType;
struct RecordContext;
struct TextureAssetType;

NOTES(Meta::HlslFile{ "SceneData.hlsl"_sl })
struct AtmosphereConstants {
	compile_const u32   thread_group_size            = 16;
	compile_const uint2 transmittance_lut_size       = uint2(256, 64);
	compile_const uint2 multiple_scattering_lut_size = uint2(32, 32);
	compile_const uint2 sky_panorama_lut_size        = uint2(192, 128);
	
	float bottom_radius = 6360.f; // Radius of the planet (center to ground), km.
	float top_radius    = 6460.f; // Maximum considered atmosphere height (center to atmosphere top), km.
	
	float sun_disk_cos_outer_angle = 0.9999572f; // cos(0.53dg)
	float sun_disk_cos_inner_angle = 0.9999649f; // cos(0.48dg)
	
	// Rayleigh scattering exponential distribution scale in the atmosphere.
	float  rayleigh_density_exp_scale = -1.f / 8.f;
	float3 rayleigh_scattering        = float3(0.005802f, 0.013558f, 0.033100f); // 1/km
	
	// Mie scattering exponential distribution scale in the atmosphere
	float  mie_density_exp_scale = -1.f / 1.2f;
	float3 mie_scattering = float3(0.003996f, 0.003996f, 0.003996f); // 1/km
	float3 mie_absorption = float3(0.000444f, 0.000444f, 0.000444f); // 1/km
	float  mie_phase_g    = 0.8f;
	
	// Ozone layer (no scattering, absorption only). Two layers, the first one below layer_height, the second one is above.
	float2 ozone_density_scale  = float2(+1.f / 15.f, -1.f / 15.f);
	float2 ozone_density_offset = float2(-2.f /  3.f,  8.f /  3.f);
	float3 ozone_absorption     = float3(0.000650f, 0.001881f, 0.000085f);
	float  ozone_density_layer_height = 25.f; // km
	
	float3 world_space_sun_direction = float3(1.f, 0.f, 0.f);
	float sun_irradiance = 30.f; // W/m^2
	
	float3 sun_color = 1.f;
	float sun_disk_radiance = 30.f; // W/(m^2*sr)
};

NOTES(Meta::HlslFile{ "CloudData.hlsl"_sl })
struct CloudConstants {
	compile_const uint3 cloud_volume_size        = uint3(512, 512, 64);
	compile_const uint3 lighting_volume_size     = cloud_volume_size / 2;
	compile_const uint3 sample_count_volume_size = lighting_volume_size / 4;
	compile_const uint3 culling_volume_size      = cloud_volume_size / 8;
	compile_const uint3 mask_volume_size_bits    = cloud_volume_size / 4;
	compile_const uint3 mask_volume_size_blocks  = cloud_volume_size / 16;
	compile_const u32   shadow_map_size          = 512;
	
	compile_const float transmittance_threshold           = 1.f / 8192.f;
	compile_const float extinction_coefficients_threshold = 1.f / 8192.f;
	
	
	float3x4 world_to_view;
	float3x4 view_to_world;
	float4 view_to_clip_coef;
	float4 clip_to_view_coef;
	
	float absorption_probability      = 0.f;
	float scattering_probability      = 0.f;
	float inv_extinction_coefficients = 0.f;
	u32   padding_0                   = 0;
	
	float3 world_space_position;
	float scattering_coefficients = 0.f;
	
	float3 world_space_size       = 0.f;
	float absorption_coefficients = 0.f;
	
	float3 inv_world_space_size   = 0.f;
	float extinction_coefficients = 0.f;
	
	u32    density_noise_index  = 0;
	float  density_noise_scale  = 0.f;
	float2 density_noise_offset = 0.f;
	
	float3 dual_hg_parameters = 0.f;
	u32    padding_1          = 0;
	
	float lighting_volume_noise_mip_offset = 0.f;
	float raymarch_noise_mip_scale         = 0.f;
	uint2 padding_2                        = 0;
};

NOTES(Meta::HlslFile{ "FogData.hlsl"_sl })
struct FogConstants {
	compile_const uint3 lighting_volume_size    = uint3(32, 32, 4);
	compile_const u32   shadow_map_size         = 512;
	compile_const float opaque_shadow_max_depth = 1024.f;
	
	uint4  epipolar_shadow_u_ranges = 0;
	float2 sun_direction_uv         = 0.f;
	uint2  padding_0                = 0;
	
	float absorption_probability      = 0.f;
	float scattering_probability      = 0.f;
	float inv_extinction_coefficients = 0.f;
	float height_falloff              = 0.f;
	
	float3 world_space_position;
	float scattering_coefficients = 0.f;
	
	float3 world_space_size       = 0.f;
	float absorption_coefficients = 0.f;
	
	float3 inv_world_space_size   = 0.f;
	float extinction_coefficients = 0.f;
};

NOTES(Meta::HlslFile{ "SceneData.hlsl"_sl })
enum struct SceneFeatureFlags : u32 {
	None   = 0,
	Clouds = 1u << 0,
	Fog    = 1u << 1,
};
ENUM_FLAGS_OPERATORS(SceneFeatureFlags);


NOTES(Meta::HlslFile{ "SceneData.hlsl"_sl })
struct SceneConstants {
	float2 render_target_size;
	float2 inv_render_target_size;
	
	float2 prev_render_target_size;
	float2 inv_prev_render_target_size;
	
	float4 view_to_clip_coef;
	float4 clip_to_view_coef;
	float3x4 view_to_world;
	float3x4 world_to_view;
	
	float4 prev_view_to_clip_coef;
	float4 prev_clip_to_view_coef;
	float3x4 prev_view_to_world;
	float3x4 prev_world_to_view;
	
	float2 culling_hzb_size;
	float2 inv_culling_hzb_size;
	
	// Separate from the regular camera transform because we might want to freeze these values for debugging.
	float3x4 culling_world_to_view;
	float4 culling_view_to_clip_coef;
	float3x4 culling_prev_world_to_view;
	float4 culling_prev_view_to_clip_coef;
	
	float2 jitter_offset_pixels;
	float2 jitter_offset_ndc;
	float2 prev_jitter_offset_pixels;
	float2 prev_jitter_offset_ndc;
	
	float3 world_space_camera_position;
	float meshlet_world_to_pixel_scale; // Used for meshlet LOD error computation.
	
	float3 prev_world_space_camera_position;
	SceneFeatureFlags feature_flags = SceneFeatureFlags::None;
	
	float texture_world_to_pixel_scale; // Used for texture streaming feedback.
	u32 frame_index = 0;
	float reference_path_tracer_percent;
	u32 path_tracer_accumulated_frame_count = 0;
	
	float exposure_estimate     = 0.f;
	float inv_exposure_estimate = 0.f;
	float exposure_history_ratio = 0.f;
	u32 global_light_entity_index = 0;
	
	uint2 visible_light_tile_list_size;
	float wrs_min_light_weight = 0.f;
	float indirect_lighting_min_roughness = 0.f;
	
	float radiance_hash_table_distance_to_cell_size_scale;
	float cdf_hash_table_distance_to_cell_size_scale;
	uint2 blue_noise_base_offset;
	
	s32x2 mouse_cursor_position;
	uint2 padding_3 = 0;
	
	compile_const u32 light_grid_cascade_count = 8;
	FixedCountArray<float4, light_grid_cascade_count> light_grid_cascade_descs;
	
	float2 radiance_cache_target_size;
	float2 inv_radiance_cache_target_size;
	
	AtmosphereConstants atmosphere;
	CloudConstants clouds;
	FogConstants fog;
};

using TextureAssetGUID = EntityGUID<TextureAssetType>;

NOTES()
struct CloudSettings {
	float3 world_space_position = float3(0.f, 0.f, 256.f);
	float  voxel_size_meters    = 4.f;
	
	float scattering_coefficients = 1.f;
	float absorption_coefficients = 0.f;
	float3 dual_hg_parameters     = float3(-0.2f, 0.8f, 0.4f);
	
	TextureAssetGUID density_noise;
	float density_noise_tiling = 16.f;
	float density_noise_scroll_speed   = 2.f; // m/s
	float density_noise_scroll_heading = 0.f;
	
	bool is_enabled = false;
};

NOTES()
struct FogSettings {
	float3 world_space_position = float3(0.f, 0.f, 128.f);
	float  voxel_size_meters    = 4.f;
	
	float scattering_coefficients = 0.0025f;
	float absorption_coefficients = 0.f;
	float scattering_anisotropy   = 0.4f;
	float half_density_height     = 20.f; // Height at which density is half of the maximum density.
	
	bool is_enabled = false;
};

NOTES(Meta::HlslFile{ "ToneMappingData.hlsl"_sl })
enum struct ExposureMethod : u32 {
	Manual    = 0,
	Automatic = 1,
	
	Count
};

NOTES()
struct ExposureSettings {
	compile_const u32 histogram_bucket_count = 256;
	compile_const u32 exposure_buffer_size   = 2;
	
	float manual_exposure_offset_ev    = 0.f;
	float automatic_exposure_offset_ev = 0.f;
	
	float histogram_min_ev = -10.f;
	float histogram_max_ev = +5.0f;
	
	float histogram_min_cutoff = 0.60f; // Ignore 50% of the dimmest pixels.
	float histogram_max_cutoff = 0.95f; // Ignore 10% of the brightest pixels.
	
	// Time it takes to change exposure half way, in seconds.
	float exposure_increase_half_time = 0.5f;
	float exposure_decrease_half_time = 1.0f;
	
	float exposure_min_ev = -2.5f;
	float exposure_max_ev = +6.0f;
	
	ExposureMethod method = ExposureMethod::Manual;
};

NOTES(Meta::HlslFile{ "ToneMappingData.hlsl"_sl })
enum struct ToneMappingMethod : u32 {
	None         = 0,
	GT7_HDR      = 1,
	GT7_SDR      = 2,
	Reinhard_SDR = 3,
	
	Count
};

NOTES()
struct ToneMappingSettings {
	float physical_target_luminance_hdr = 500.f; // cd/m^2
	float physical_target_luminance_sdr = 250.f; // cd/m^2, SDR Paper White
	
	float alpha          = 0.25f;
	float mid_point      = 0.538f;
	float linear_section = 0.444f;
	float toe_power      = 1.28f;
	
	float blend_ratio    = 0.6f;
	float fade_start     = 0.98f;
	float fade_end       = 1.16f;
	
	ToneMappingMethod method = ToneMappingMethod::GT7_HDR;
};

NOTES()
struct LightingSettings {
	float wrs_min_light_weight                        = 0.2f;
	float indirect_lighting_min_roughness             = 0.25f;
	float radiance_hash_table_target_cell_size_pixels = 32.f;
	float cdf_hash_table_target_cell_size_pixels      = 64.f;
};

NOTES()
enum struct AntiAliasingMethod : u32 {
	None = 0,
	DLSS = 1,
	XeSS = 2,
	
	Count
};

NOTES()
struct AntiAliasingSettings {
	AntiAliasingMethod method = AntiAliasingMethod::DLSS;
};


struct DebugFreezeCullingCamera {
	bool enabled = false;
	quat view_to_world_rotation;
};

NOTES(Meta::HlslFile{ "MeshData.hlsl"_sl })
struct MeshletCullingStatistics {
	u32 meshlet_count                   = 0;
	u32 meshlet_count_main_pass         = 0;
	u32 meshlet_count_disocclusion_pass = 0;
	u32 meshlet_count_raytracing_pass   = 0;
};

struct AutomaticExposureHistogram {
	compile_const u32 histogram_bucket_count = ExposureSettings::histogram_bucket_count;
	
	float histogram[histogram_bucket_count];
	float final_ev = 0.f;
	float final_exposure = 1.f;
};

NOTES(Meta::HlslFile{ "DebugVisualizationData.hlsl"_sl })
enum struct DebugVisualizationMode : u32 {
	None                   = 0,
	Albedo                 = 1,
	Normal                 = 2,
	Roughness              = 3,
	Metalness              = 4,
	Depth                  = 5,
	VertexNormal           = 6,
	VertexTangent          = 7,
	VertexTexcoord         = 8,
	TriangleID             = 9,
	MeshletID              = 10,
	MeshEntityID           = 11,
	GeometryID             = 12,
	MaterialID             = 13,
	LevelOfDetail          = 14,
	RadianceCache          = 15,
	RadianceCacheCellID    = 16,
	LightCullingGrid       = 17,
	LightCullingGridCellID = 18,
	VisibleLightTiles      = 19,
	DiffuseLighting        = 20,
	SpecularLighting       = 21,
	
	Count,
	
	HdrOutput =
		(1u << RadianceCache) |
		(1u << DiffuseLighting) |
		(1u << SpecularLighting) |
		None,
	
	HeatmapScale =
		(1u << LightCullingGrid) |
		(1u << VisibleLightTiles) |
		None,
};

NOTES(Meta::HlslFile{ "DebugVisualizationData.hlsl"_sl })
struct DebugCursorReadback {
	float3 world_space_position;
	float3 world_space_normal;
	u32 mesh_entity_index = u32_max;
	u32 mesh_entity_geometry_index = u32_max;
};

enum struct ScreenshotReadbackState : u32 {
	None           = 0,
	TakeScreenshot = 1,
	WaitForGpuCopy = 2,
};

struct SceneOutputScreenshotState {
	ScreenshotReadbackState readback_state = ScreenshotReadbackState::None;
	
	u32 readback_buffer_size = 0;
	NativeBufferResource readback_buffer;
	u8* readback_buffer_cpu_address = nullptr;
	u64 wait_index = 0;
	uint2 render_target_size;
	
	u64 file_guid = 0;
};

enum struct SceneOutputMode : u32 {
	InternalRenderTarget = 0,
	ExternalRenderTarget = 1,
};

struct SceneOutputSettings {
	SceneOutputMode mode = SceneOutputMode::InternalRenderTarget;
	u32 descriptor_index = u32_max;
	
	struct {
		
	} internal;
	
	struct {
		NativeTextureResource resource;
		TextureSize size;
		
		uint2 output_offset = 0;
	} external;
};

NOTES(Meta::SaveLoadOptions{ SaveLoadFlags::None })
struct RendererWorld {
	SceneConstants scene_constants;
	
	double time = 0.0;
	
	float2 window_size = float2(1.f, 1.f);
	float  delta_time  = 0.f;
	s32x2 mouse_cursor_position;
	
	float meshlet_target_error_pixels   = 1.f;
	float reference_path_tracer_percent = 0.f;
	bool  reset_reference_path_tracer   = false;
	bool  enable_async_compute          = true;
	bool  enable_debug_readback         = false;
	bool  enable_terrain_editor_preview = false;
	
	SceneOutputSettings output_settings;
	SceneOutputScreenshotState output_screenshot_state;
	
	DebugVisualizationMode debug_visualization_mode = DebugVisualizationMode::None;
	float debug_visualization_heatmap_scale = 1.f;
	DebugFreezeCullingCamera debug_freeze_culling_camera;
	MeshletCullingStatistics meshlet_culling_statistics;
	AutomaticExposureHistogram automatic_exposure_histogram;
	DebugCursorReadback debug_cursor_readback;
	
	GpuReadbackQueue meshlet_culling_statistics_readback_queue;
	GpuReadbackQueue automatic_exposure_readback_queue;
	GpuReadbackQueue debug_readback_queue;
	
	ArrayView<DebugMeshInstanceArray> debug_mesh_instance_arrays;
};

NOTES(Meta::HlslFile{ "MeshData.hlsl"_sl })
struct GpuTransform {
	float3 position;
	float scale;
	quat rotation;
};

NOTES(Meta::HlslFile{ "MeshData.hlsl"_sl })
struct GpuMeshEntityData {
	compile_const u32 max_materials = 8;
	
	u32 mesh_asset_index = 0;
	FixedCountArray<u32, max_materials> material_table;
};


NOTES()
enum struct CameraTransformType : u32 {
	Perspective  = 0,
	Orthographic = 1,
};

NOTES()
struct CameraComponent {
	float vertical_fov_degrees = 75.f;
	float near_depth           = 0.1f;
	CameraTransformType transform_type = CameraTransformType::Perspective;
};

using CameraEntityGUID = EntityGUID<struct CameraEntityType>;


NOTES(Meta::HlslFile{ "LightData.hlsl"_sl })
enum struct LightType : u32 {
	Spot   = 0,
	Point  = 1,
	Global = 2,
};

NOTES()
struct LightComponent {
	LightType type = LightType::Spot;
	float3   color = 1.f; // SRGB rec709.
	
	union {
		float radiance_or_irradiance = 1.f;
		
		float radiance;   // Used for Spot and Point lights, W
		float irradiance; // Used for Global lights, W/m^2
	};
	
	float radius = 0.03f; // Used for Spot and Point lights (Default is 60mm diameter E27 light bulb).
	
	float attenuation_radius         = 10.f;
	float attenuation_radius_falloff = 0.1f;
	
	float attenuation_angle         = 90.f * Math::degrees_to_radians;
	float attenuation_angle_falloff = 0.3f;
};

NOTES(Meta::HlslFile{ "LightData.hlsl"_sl })
struct GpuLightEntityData {
	float3 light_position        = 0.f;
	float3 light_direction       = 0.f;
	float3 color                 = 1.f; // Linear Rec709.
	float radiance_or_irradiance = 0.f;
	LightType type               = LightType::Spot;
	float  light_radius          = 0.f;
	float2 distance_attenuation  = 0.f;
	float2 angle_attenuation     = 0.f;
	float  attenuation_radius    = 0.f;
	float  tan_attenuation_angle = 0.f;
	float  cos_attenuation_angle = 0.f;
};

using LightEntityGUID = EntityGUID<struct LightEntityType>;

NOTES(Meta::HlslFile{ "CloudData.hlsl"_sl })
struct GpuCloudVolumeEntityData {
	quat   world_to_model_rotation;
	float3 world_space_position;
	float  model_to_world_scale;
	float3 world_space_size;
	u32 sdf_texture = u32_max;
};


NOTES(Meta::HlslFile{ "DebugGeometryData.hlsl"_sl })
enum struct DebugMeshInstanceType : u32 {
	Sphere   = 0,
	Cube     = 1,
	Cylinder = 2,
	Torus    = 3,
	
	Count
};

NOTES(Meta::HlslFile{ "DebugGeometryData.hlsl"_sl })
struct DebugMeshInstance {
	float3 position;
	u32   color = u32_max;
	s16x4 rotation;
	float16x4 packed_data;
};

struct DebugMeshInstanceArray {
	DebugMeshInstanceType instance_type = DebugMeshInstanceType::Sphere;
	ArrayView<DebugMeshInstance> debug_mesh_instances;
};


NOTES(Meta::ComponentQuery{})
struct WorldEntityQuery {
	ECS::Component<LightEntityGUID>      global_light_entity;
	ECS::Component<CameraEntityGUID>     camera_entity;
	ECS::Component<RendererWorld>        renderer_world;
	ECS::Component<CloudSettings>        cloud_settings;
	ECS::Component<FogSettings>          fog_settings;
	ECS::Component<LightingSettings>     lighting_settings;
	ECS::Component<ExposureSettings>     exposure_settings;
	ECS::Component<ToneMappingSettings>  tone_mapping_settings;
	ECS::Component<AntiAliasingSettings> anti_aliasing_settings;
	ECS::GpuComponent<SceneConstants>    gpu_scene_constants;
};

NOTES(Meta::ComponentQuery{})
struct GpuMeshEntityQuery {
	ECS::GpuComponent<GpuMeshEntityData> gpu_mesh_entity_data;
};

NOTES(Meta::ComponentQuery{})
struct CameraEntityQuery {
	ECS::Component<PositionComponent> position;
	ECS::Component<RotationComponent> rotation;
	ECS::Component<CameraComponent>   camera;
};

NOTES(Meta::ComponentQuery{})
struct LightEntityQuery {
	ECS::Component<PositionComponent> position;
	ECS::Component<RotationComponent> rotation;
	ECS::Component<LightComponent>    light;
};

NOTES(Meta::ComponentQuery{})
struct GpuLightEntityQuery {
	ECS::GpuComponent<GpuLightEntityData> gpu_light_entity_data;
};

NOTES(Meta::ComponentQuery{})
struct AliveEntityMaskQuery {
	ECS::GpuMaskComponent<AliveEntityMask> alive_mask;
};

void UpdateEntityAliveMasks(StackAllocator* alloc, RecordContext* record_context, EntitySystemBase& entity_system, Array<GpuComponentUploadBuffer>& gpu_uploads);
void UpdateRendererAssetGpuComponents(StackAllocator* alloc, RecordContext* record_context, AssetEntitySystem& asset_system, Array<GpuComponentUploadBuffer>& gpu_uploads);
void ReleaseTextureAssets(StackAllocator* alloc, GraphicsContext* graphics_context, AssetEntitySystem& asset_system);
