#include "Basic/Basic.h"
#include "LevelEditor.h"
#include "EditorEntities.h"
#include "Engine/ImGuiCustomWidgets.h"
#include "Engine/UndoRedoSystem.h"
#include "Renderer/TerrainEditorEntities.h"

extern void TableTerrainEditorEqualizerWidget(const char* label, TerrainEditorEqualizer& equalizer);

static void SharedComponentEntityView(StackAllocator* alloc, EntitySystemBase& entity_system, SharedEntityEditorQuery entity) {
	if (entity.guid) {
		auto guid_string = StringFormat(alloc, "0x%"_sl, (void*)entity.guid->guid);
		ImGui::TableInputText("GUID", guid_string, nullptr);
	}
	
	if (entity.name) {
		ImGui::TableInputText("Name", entity.name->name, &entity_system.heap);
	}
}

static void WorldComponentEntityView(StackAllocator* alloc, WorldEntitySystem& world_system, AssetEntitySystem& asset_system, WorldEntityEditorQuery entity) {
	if (entity.position) {
		auto& position = entity.position->position;
		ImGui::TableDragFloatWithReset("Position", &position.x, 3, 0.1f);
	}
	
	if (entity.rotation) {
		auto& rotation = entity.rotation->rotation;
		
		auto euler_angles = Math::QuatToEulerXyzAngles(rotation) * Math::radians_to_degrees;
		if (ImGui::TableDragFloatWithReset("Rotation", &euler_angles.x, 3, 1.f)) {
			euler_angles.y = Math::Clamp(euler_angles.y, -90.f, 90.f);
			rotation = Math::EulerXyzAnglesToQuat(euler_angles * Math::degrees_to_radians);
		}
	}
	
	if (entity.scale) {
		const char* label = "S"; // Reset scale.
		const float default_values = 1.f;
		ImGui::TableDragFloatWithReset("Scale", &entity.scale->scale, 1, 0.01f, 0.f, 8.f, "%.3f", 0, &label, &default_values);
	}
	
	if (entity.mesh_asset) {
		ImGui::TableEntityComboBox(alloc, "Mesh Asset", &asset_system, &entity.mesh_asset->guid, ECS::GetEntityTypeID<MeshAssetType>::id);
	}
	
	if (entity.mesh_entity_material_table && entity.mesh_asset && entity.mesh_asset->guid != 0) {
		auto mesh_asset = QueryEntityByGUID<MeshAssetType>(asset_system, entity.mesh_asset->guid);
		auto& mesh_asset_material_table  = *mesh_asset.material_table;
		auto& mesh_entity_material_table = *entity.mesh_entity_material_table;
		
		u64 material_count = mesh_asset_material_table.materials.count;
		for (u64 i = 0; i < material_count; i += 1) {
			auto& material_asset_guid = mesh_entity_material_table.materials[i];
			
			auto label = StringFormat(alloc, "Material Asset %"_sl, i);
			ImGui::TableEntityComboBox(alloc, label.data, &asset_system, &material_asset_guid.guid, ECS::GetEntityTypeID<MaterialAssetType>::id);
		}
	}
	
	if (entity.camera) {
		ImGui::TableCombo("Camera Transform Type", (s32*)&entity.camera->transform_type, "Perspective\0Orthographic\0");
		ImGui::TableSliderFloat("Vertical Field Of View", &entity.camera->vertical_fov_degrees, 10.f, 135.f, "%.3f", ImGuiSliderFlags_AlwaysClamp);
		ImGui::TableSliderFloat("Camera Near Depth", &entity.camera->near_depth, 0.01f, 1.f, "%.3f", ImGuiSliderFlags_AlwaysClamp);
	}
	
	if (entity.light) {
		auto& light = *entity.light;
		
		ImGui::TableCombo("Light Type", (s32*)&light.type, "Spot\0Point\0Global\0");
		
		const char* label           = light.type == LightType::Global ? "Irradiance" : "Radiance";
		const char* component_label = "R"; // Reset.
		const float default_values  = 1.f;
		ImGui::TableDragFloatWithReset(label, &light.radiance_or_irradiance, 1, 0.1f, 0.f, 2000.f, "%.1f", 0, &component_label, &default_values);
		
		if (ImGui::BeginTableItem("Color")) {
			ImGui::ColorEdit3("", &light.color.x, ImGuiColorEditFlags_Float);
			ImGui::EndTableItem();
		}
		
		if (light.type == LightType::Spot || light.type == LightType::Point) {
			ImGui::TableSliderFloat("Light Radius", &light.radius, 0.01f, 1.f);
			
			ImGui::TableSliderFloat("Attenuation Radius", &light.attenuation_radius, 0.1f, 32.f);
			ImGui::TableSliderFloat("Attenuation Radius Falloff", &light.attenuation_radius_falloff, 0.f, 1.f, "%.3f", ImGuiSliderFlags_AlwaysClamp);
		}
		
		if (light.type == LightType::Spot) {
			float attenuation_angle = light.attenuation_angle * Math::radians_to_degrees;
			if (ImGui::TableSliderFloat("Attenuation Angle", &attenuation_angle, 0.f, 180.f)) {
				light.attenuation_angle = attenuation_angle * Math::degrees_to_radians;
			}
			ImGui::TableSliderFloat("Attenuation Angle Falloff", &light.attenuation_angle_falloff, 0.f, 1.f, "%.3f", ImGuiSliderFlags_AlwaysClamp);
		}
	}
	
	if (entity.light_entity) {
		ImGui::TableEntityComboBox(alloc, "Light Entity", &world_system, &entity.light_entity->guid, ECS::GetEntityTypeID<LightEntityType>::id);
	}
	
	if (entity.cloud_volume) {
		auto& cloud = *entity.cloud_volume;
		ImGui::TableEntityComboBox(alloc, "SDF Texture", &asset_system, &cloud.sdf_texture.guid, ECS::GetEntityTypeID<TextureAssetType>::id);
	}
	
	if (entity.renderer_world) {
		auto& renderer_world = *entity.renderer_world;
		
		if (ImGui::TableCollapsingHeader("Debug", ImGuiTreeNodeFlags_DefaultOpen)) {
			auto world_size_string = StringFormat(alloc, "%.x%"_sl, (u32)renderer_world.window_size.x, (u32)renderer_world.window_size.y);
			ImGui::TableInputText("Window Size", world_size_string, nullptr);
			
			ImGui::TableSliderFloat("Meshlet Target Error Pixels", &renderer_world.meshlet_target_error_pixels, 1.f, 128.f, "%.3f", ImGuiSliderFlags_AlwaysClamp);
			
			compile_const char* debug_visualization_mode_names[] = {
				"None",
				"Albedo",
				"Normal",
				"Roughness",
				"Metalness",
				"Depth",
				"VertexNormal",
				"VertexTangent",
				"VertexTexcoord",
				"TriangleID",
				"MeshletID",
				"MeshEntityID",
				"GeometryID",
				"MaterialID",
				"LevelOfDetail",
				"RadianceCache",
				"RadianceCacheCellID",
				"LightCullingGrid",
				"LightCullingGridCellID",
				"VisibleLightTiles",
				"DiffuseLighting",
				"SpecularLighting",
			};
			static_assert(ArraySize(debug_visualization_mode_names) == (u32)DebugVisualizationMode::Count);
			
			ImGui::TableComboBoxWithSearch(alloc, "Debug Visualization", (s32*)&renderer_world.debug_visualization_mode, debug_visualization_mode_names, (s32)DebugVisualizationMode::Count);
			
			if (((u32)DebugVisualizationMode::HeatmapScale & (1u << (u32)renderer_world.debug_visualization_mode)) != 0) {
				ImGui::TableDragFloat("Heat Map Scale", &renderer_world.debug_visualization_heatmap_scale, 0.1f, 0.f, 128.f);
			}
			
			ImGui::TableCheckbox("Freeze Culling State", &renderer_world.debug_freeze_culling_camera.enabled);
			ImGui::TableCheckbox("Enable Async Compute", &renderer_world.enable_async_compute);
			ImGui::TableCheckbox("Enable Terrain Editor Preview", &renderer_world.enable_terrain_editor_preview);
		}
		
		if (ImGui::TableCollapsingHeader("Reference Path Tracer", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGui::TableSliderFloat("Reference Path Tracer Percent", &renderer_world.reference_path_tracer_percent, 0.f, 1.f, "%.3f", ImGuiSliderFlags_AlwaysClamp);
			
			if (ImGui::BeginTableItem("Reset Reference Path Tracer")) {
				ImGui::SetNextItemShortcut(ImGuiKey_R, ImGuiInputFlags_RouteGlobal | ImGuiInputFlags_RouteOverFocused | ImGuiInputFlags_Repeat);
				renderer_world.reset_reference_path_tracer |= ImGui::Button("Reset", ImVec2(-1.f, 0.f));
				ImGui::EndTableItem();
			}
		}
		
		if (ImGui::TableCollapsingHeader("Meshlet Culling")) {
			auto& meshlet_culling_statistics = renderer_world.meshlet_culling_statistics;
			
			if (ImGui::BeginTableItem("Raster Passes Meshlet Count")) {
				ImGui::Text("%u", meshlet_culling_statistics.meshlet_count);
				ImGui::EndTableItem();
			}
			
			if (ImGui::BeginTableItem("Main Pass Meshlet Count")) {
				ImGui::Text("%u", meshlet_culling_statistics.meshlet_count_main_pass);
				ImGui::EndTableItem();
			}
			
			if (ImGui::BeginTableItem("Disocclusion Pass Meshlet Count")) {
				ImGui::Text("%u", meshlet_culling_statistics.meshlet_count_disocclusion_pass);
				ImGui::EndTableItem();
			}
			
			if (ImGui::BeginTableItem("Raytracing Pass Meshlet Count")) {
				ImGui::Text("%u", meshlet_culling_statistics.meshlet_count_raytracing_pass);
				ImGui::EndTableItem();
			}
		}
	}
	
	if (entity.cloud_settings && ImGui::TableCollapsingHeader("Cloud Settings")) {
		auto& settings = *entity.cloud_settings;
		
		ImGuiScopeID("Clouds");
		ImGui::TableCheckbox("Enabled", &settings.is_enabled);
		
		ImGui::TableDragFloatWithReset("Position", &settings.world_space_position.x, 3, 0.1f);
		ImGui::TableSliderFloat("Voxel Size Meters", &settings.voxel_size_meters, 0.f, 32.f);
		
		ImGui::TableSliderFloat("Scattering Coefficients", &settings.scattering_coefficients, 0.f, 4.f);
		ImGui::TableSliderFloat("Absorption Coefficients", &settings.absorption_coefficients, 0.f, 4.f);
		ImGui::TableSliderFloat("Backward Scattering Anisotropy", &settings.dual_hg_parameters.x, -0.9f, 0.f);
		ImGui::TableSliderFloat("Forward Scattering Anisotropy", &settings.dual_hg_parameters.y, 0.f, +0.9f);
		ImGui::TableSliderFloat("Scattering Anisotropy Blend", &settings.dual_hg_parameters.z, 0.f, 1.f);
		
		ImGui::TableEntityComboBox(alloc, "Density Noise", &asset_system, &settings.density_noise.guid, ECS::GetEntityTypeID<TextureAssetType>::id);
		ImGui::TableSliderFloat("Density Noise Tiling", &settings.density_noise_tiling, 1.f, 256.f, "%.2f", ImGuiSliderFlags_Logarithmic);
		ImGui::TableSliderFloat("Density Noise Scroll Speed", &settings.density_noise_scroll_speed, 0.f, 64.f);
		float scroll_heading_degrees = settings.density_noise_scroll_heading * Math::radians_to_degrees;
		if (ImGui::TableSliderFloat("Density Noise Scroll Heading", &scroll_heading_degrees, -180.f, 180.f)) {
			settings.density_noise_scroll_heading = scroll_heading_degrees * Math::degrees_to_radians;
		}
	}
	
	if (entity.fog_settings && ImGui::TableCollapsingHeader("Fog Settings")) {
		auto& settings = *entity.fog_settings;
		
		ImGuiScopeID("Fog");
		ImGui::TableCheckbox("Enabled", &settings.is_enabled);
		
		ImGui::TableDragFloatWithReset("Position", &settings.world_space_position.x, 3, 0.1f);
		ImGui::TableSliderFloat("Voxel Size Meters", &settings.voxel_size_meters, 0.f, 32.f);
		
		ImGui::TableSliderFloat("Scattering Coefficients", &settings.scattering_coefficients, 0.f, 0.1f);
		ImGui::TableSliderFloat("Absorption Coefficients", &settings.absorption_coefficients, 0.f, 0.1f);
		ImGui::TableSliderFloat("Half Density Height", &settings.half_density_height, 1.f, 256.f, "%.2f", ImGuiSliderFlags_Logarithmic);
	}
	
	if (entity.lighting_settings && ImGui::TableCollapsingHeader("Lighting Settings")) {
		auto& settings = *entity.lighting_settings;
		ImGui::TableSliderFloat("WRS Min Light Weight", &settings.wrs_min_light_weight, 0.f, 1.f);
		ImGui::TableSliderFloat("Indirect Lighting Min Roughness", &settings.indirect_lighting_min_roughness, 0.f, 1.f);
		ImGui::TableSliderFloat("Radiance Cache Target Cell Size Pixels", &settings.radiance_hash_table_target_cell_size_pixels, 1.f, 64.f);
		ImGui::TableSliderFloat("CDF Hash Table Cell Size Pixels", &settings.cdf_hash_table_target_cell_size_pixels, 16.f, 256.f);
	}
	
	if (entity.anti_aliasing_settings && ImGui::TableCollapsingHeader("Anti Aliasing Settings")) {
		auto& settings = *entity.anti_aliasing_settings;
		ImGui::TableCombo("Anti Aliasing Method", (s32*)&settings.method, "None\0DLSS\0XeSS\0", (s32)AntiAliasingMethod::Count);
	}
	
	if (entity.exposure_settings && ImGui::TableCollapsingHeader("Exposure Settings")) {
		auto& settings = *entity.exposure_settings;
		ImGui::TableCombo("Exposure Method", (s32*)&settings.method, "Manual\0Automatic\0", (s32)ExposureMethod::Count);
		
		if (settings.method == ExposureMethod::Manual) {
			ImGui::TableSliderFloat("Exposure Offset (EV)", &settings.manual_exposure_offset_ev, -8.f, 8.f);
		} else if (settings.method == ExposureMethod::Automatic) {
			ImGui::TableSliderFloat("Exposure Offset (EV)", &settings.automatic_exposure_offset_ev, -8.f, 8.f);
			
			ImGui::TableSliderFloat("Exposure Min (EV)", &settings.exposure_min_ev, -16.f, 16.f);
			ImGui::TableSliderFloat("Exposure Max (EV)", &settings.exposure_max_ev, -16.f, 16.f);
			ImGui::TableSliderFloat("Exposure Increase Half Time (s)", &settings.exposure_increase_half_time, 0.f, 8.f);
			ImGui::TableSliderFloat("Exposure Decrease Half Time (s)", &settings.exposure_decrease_half_time, 0.f, 8.f);
			
			ImGui::TableSliderFloat("Histogram Min Cutoff", &settings.histogram_min_cutoff, 0.f, 1.f);
			ImGui::TableSliderFloat("Histogram Max Cutoff", &settings.histogram_max_cutoff, 0.f, 1.f);
			ImGui::TableSliderFloat("Histogram Min (EV)", &settings.histogram_min_ev, -32.f, +32.f);
			ImGui::TableSliderFloat("Histogram Max (EV)", &settings.histogram_max_ev, -32.f, +32.f);
			
			if (entity.renderer_world && ImGui::BeginTableItem("Exposure Histogram")) {
				auto& histogram = entity.renderer_world->automatic_exposure_histogram;
				ImGui::PlotHistogram("##Histogram", histogram.histogram, histogram.histogram_bucket_count);
				
				AutomaticExposureHistogram histogram_with_cutoff;
				
				float prefix_sum = 0.f;
				for (u32 bucket_index = 0; bucket_index < histogram.histogram_bucket_count; bucket_index += 1) {
					float bucket_weight = histogram.histogram[bucket_index];
					float clamped_bucket_weight = Math::Min(prefix_sum + bucket_weight, settings.histogram_max_cutoff) - Math::Max(prefix_sum, settings.histogram_min_cutoff);
					histogram_with_cutoff.histogram[bucket_index] = Math::Max(clamped_bucket_weight, 0.f);
					prefix_sum += bucket_weight;
				}
				ImGui::PlotHistogram("##HistogramWithCutoff", histogram_with_cutoff.histogram, histogram_with_cutoff.histogram_bucket_count);
				
				ImGui::Text("EV: %.3f, Exposure: %.3f", histogram.final_ev, histogram.final_exposure);
				
				ImGui::EndTableItem();
			}
		}
	}
	
	if (entity.tone_mapping_settings && ImGui::TableCollapsingHeader("Tone Mapping Settings")) {
		auto& settings = *entity.tone_mapping_settings;
		
		ImGui::TableCombo("Tone Mapping Method", (s32*)&settings.method, "None\0GT7 HDR\0GT7 SDR\0Reinhard SDR\0", (s32)ToneMappingMethod::Count);
		
		if (settings.method == ToneMappingMethod::GT7_HDR) {
			ImGui::TableSliderFloat("Target Luminance (cd/m^2)", &settings.physical_target_luminance_hdr, 80.f, 4000.f);
		}
		
		if (settings.method == ToneMappingMethod::GT7_SDR) {
			ImGui::TableSliderFloat("Target Luminance (cd/m^2)", &settings.physical_target_luminance_sdr, 80.f, 500.f);
		}
		
		if (settings.method == ToneMappingMethod::GT7_HDR || settings.method == ToneMappingMethod::GT7_SDR) {
			ImGui::TableSliderFloat("Alpha", &settings.alpha, 0.f, 1.f);
			ImGui::TableSliderFloat("Mid Point", &settings.mid_point, 0.1f, 0.9f);
			ImGui::TableSliderFloat("Linear Section", &settings.linear_section, 0.25f, 0.75f);
			ImGui::TableSliderFloat("Toe Power", &settings.toe_power, 0.5f, 1.5f);
			
			ImGui::TableSliderFloat("Blend Ratio", &settings.blend_ratio, 0.f, 1.f);
			ImGui::TableSliderFloat("Fade Start", &settings.fade_start, 0.f, 2.f);
			ImGui::TableSliderFloat("Fade End", &settings.fade_end, 0.f, 2.f);
		}
	}
	
	
	compile_const char* terrain_editor_noise_type_names[(u32)TerrainEditorNoiseType::Count] = {
		"Gradient",
		"Gradient Billow",
		"Value",
		"Voronoi F1",
		"Voronoi F2",
		"Voronoi F2 Minus F1",
		"Voronoi ID",
	};
	
	compile_const char* terrain_mask_layer_blend_mode_names[(u32)TerrainMaskLayerBlendMode::Count] = {
		"Add",
		"Subtract",
		"Multiply",
		"Min",
		"Max",
		"Override",
	};
	
	if (entity.terrain_height_layer_noise_cpu_settings) {
		auto& settings = *entity.terrain_height_layer_noise_cpu_settings;
		
		TableTerrainEditorEqualizerWidget("Strength", settings.amount);
		
		if (ImGui::TableCollapsingHeader("Noise", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Noise");
			
			ImGui::TableCombo("Type", (s32*)&settings.type, terrain_editor_noise_type_names, (s32)TerrainEditorNoiseType::Count, (s32)TerrainEditorNoiseType::Count);
			if (ImGui::BeginTableItem("Seed")) {
				ImGui::InputInt("", (s32*)&settings.random_seed);
				ImGui::EndTableItem();
			}
			
			ImGui::TableDragFloat("Scale", &settings.scale);
			ImGui::TableSliderFloat("Anisotropy", &settings.anisotropy, -1.f, 1.f);
			ImGui::TableSliderFloat("Rotation", &settings.rotation, -180.f, 180.f);
			ImGui::TableDragFloat("Amplitude", &settings.amplitude, 0.1f);
		}
		
		if (ImGui::TableCollapsingHeader("Octaves", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Octaves");
			
			ImGui::TableSliderU32("Octave Count", &settings.octave_count, 1, 10, "%u", ImGuiSliderFlags_AlwaysClamp);
			ImGui::TableDragFloat("Lacunarity", &settings.lacunarity, 0.01f);
			ImGui::TableDragFloat("Gain", &settings.gain, 0.01f);
		}
		
		if (ImGui::TableCollapsingHeader("Distortion", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Distortion");
			
			ImGui::TableCombo("Type", (s32*)&settings.distortion_type, "None\0Gradient\0", (s32)TerrainEditorDistortionType::Count);
			
			ImGui::TableDragFloat("Scale", &settings.distortion_scale, 0.25f);
			ImGui::TableDragFloat("Amplitude", &settings.distortion_amplitude, 0.01f, 0.f, FLT_MAX);
			ImGui::TableSliderU32("Octave Count", &settings.distortion_octave_count, 1, 6, "%u", ImGuiSliderFlags_AlwaysClamp);
		}
	}
	
	if (entity.terrain_height_layer_distortion_cpu_settings) {
		auto& settings = *entity.terrain_height_layer_distortion_cpu_settings;
		
		TableTerrainEditorEqualizerWidget("Strength", settings.amount);
		
		if (ImGui::TableCollapsingHeader("Noise", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Noise");
			
			ImGui::TableCombo("Type", (s32*)&settings.type, terrain_editor_noise_type_names, (s32)TerrainEditorNoiseType::Count, (s32)TerrainEditorNoiseType::Count);
			if (ImGui::BeginTableItem("Seed")) {
				ImGui::InputInt("", (s32*)&settings.random_seed);
				ImGui::EndTableItem();
			}
			
			ImGui::TableDragFloat("Scale", &settings.scale);
			ImGui::TableSliderFloat("Anisotropy", &settings.anisotropy, -1.f, 1.f);
			ImGui::TableSliderFloat("Rotation", &settings.rotation, -180.f, 180.f);
			ImGui::TableDragFloat("Amplitude", &settings.amplitude, 0.01f, 0.f, FLT_MAX);
		}
		
		if (ImGui::TableCollapsingHeader("Octaves", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Octaves");
			
			ImGui::TableSliderU32("Octave Count", &settings.octave_count, 1, 10, "%u", ImGuiSliderFlags_AlwaysClamp);
			ImGui::TableDragFloat("Lacunarity", &settings.lacunarity, 0.01f);
			ImGui::TableDragFloat("Gain", &settings.gain, 0.01f);
		}
	}
	
	if (entity.terrain_height_layer_strata_cpu_settings) {
		auto& settings = *entity.terrain_height_layer_strata_cpu_settings;
		
		TableTerrainEditorEqualizerWidget("Strength", settings.amount);
		
		if (ImGui::TableCollapsingHeader("Strata", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Strata");
			
			if (ImGui::BeginTableItem("Seed")) {
				ImGui::InputInt("", (s32*)&settings.random_seed);
				ImGui::EndTableItem();
			}
			
			ImGui::TableDragFloat("Period", &settings.period, 1.f, 0.1f, FLT_MAX);
			ImGui::TableSliderFloat("Tilt", &settings.tilt, -90.f, 90.f);
			ImGui::TableSliderFloat("Rotation", &settings.rotation, -180.f, 180.f);
			ImGui::TableSliderFloat("Randomness", &settings.randomness, 0.f, 1.f);
		}
		
		if (ImGui::TableCollapsingHeader("Octaves", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Octaves");
			
			ImGui::TableSliderU32("Octave Count", &settings.octave_count, 1, 10, "%u", ImGuiSliderFlags_AlwaysClamp);
			ImGui::TableDragFloat("Lacunarity", &settings.lacunarity, 0.01f, 1.f, FLT_MAX);
			ImGui::TableDragFloat("Gain", &settings.gain, 0.01f, 0.f, 1.f);
		}
		
		if (ImGui::TableCollapsingHeader("Distortion", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Distortion");
			
			ImGui::TableDragFloat("Scale", &settings.distortion_scale, 0.25f, 1.f, FLT_MAX);
			ImGui::TableSliderFloat("Amount", &settings.distortion_amount, 0.f, 1.f);
		}
	}
	
	if (entity.terrain_height_layer_erosion_cpu_settings) {
		auto& settings = *entity.terrain_height_layer_erosion_cpu_settings;
		
		TableTerrainEditorEqualizerWidget("Strength", settings.amount);
		
		if (ImGui::TableCollapsingHeader("Erosion", ImGuiTreeNodeFlags_DefaultOpen)) {
			if (ImGui::BeginTableItem("Seed")) {
				ImGui::InputInt("", (s32*)&settings.random_seed);
				ImGui::EndTableItem();
			}
			
			ImGui::TableSliderU32("Iteration Count", &settings.fluvial_iteration_count, 0, 256);
		}
		
		if (ImGui::TableCollapsingHeader("Fluvial", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Fluvial");
			
			ImGui::TableSliderFloat("Droplet Inertia", &settings.fluvial_inertia, 0.f, 1.f);
			ImGui::TableSliderFloat("Fluid Viscosity", &settings.fluvial_viscosity, 0.f, 1.f);
			ImGui::TableSliderFloat("Erosion Rate", &settings.fluvial_erosion_rate, 0.f, 1.f);
			ImGui::TableSliderFloat("Deposition Rate", &settings.fluvial_deposition_rate, 0.f, 1.f);
			ImGui::TableSliderFloat("Evaporation Rate", &settings.fluvial_evaporation_rate, 0.f, 1.f);
			ImGui::TableSliderFloat("Initial Water", &settings.fluvial_initial_water, 0.f, 2.f);
		}
		
		if (ImGui::TableCollapsingHeader("Thermal", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Thermal");
			
			ImGui::TableSliderFloat("Debris Inertia", &settings.thermal_debris_inertia, 0.f, 1.f);
			ImGui::TableSliderFloat("Repose Angle", &settings.thermal_repose_angle, 0.f, 85.f, "%.3f", ImGuiSliderFlags_AlwaysClamp);
			ImGui::TableSliderFloat("Sediment Capacity", &settings.thermal_sediment_capacity, 0.f, 2.f);
			ImGui::TableSliderFloat("Erosion Rate", &settings.thermal_erosion_rate, 0.f, 1.f);
			ImGui::TableSliderFloat("Deposition Rate", &settings.thermal_deposition_rate, 0.f, 1.f);
		}
	}
	
	if (entity.terrain_mask_layer_noise_cpu_settings) {
		auto& settings = *entity.terrain_mask_layer_noise_cpu_settings;
		
		if (ImGui::TableCollapsingHeader("Mask", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Mask");
			
			ImGui::TableCombo("Blend Mode", (s32*)&settings.blend_mode, terrain_mask_layer_blend_mode_names, (s32)TerrainMaskLayerBlendMode::Count, (s32)TerrainMaskLayerBlendMode::Count);
		}
		
		if (ImGui::TableCollapsingHeader("Noise", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Noise");
			
			ImGui::TableCombo("Type", (s32*)&settings.type, terrain_editor_noise_type_names, (s32)TerrainEditorNoiseType::Count, (s32)TerrainEditorNoiseType::Count);
			if (ImGui::BeginTableItem("Seed")) {
				ImGui::InputInt("", (s32*)&settings.random_seed);
				ImGui::EndTableItem();
			}
			
			ImGui::TableDragFloat("Scale", &settings.scale);
			ImGui::TableSliderFloat("Anisotropy", &settings.anisotropy, -1.f, 1.f);
			ImGui::TableSliderFloat("Rotation", &settings.rotation, -180.f, 180.f);
			ImGui::TableDragFloat("Amplitude", &settings.amplitude, 0.01f);
		}
		
		if (ImGui::TableCollapsingHeader("Octaves", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Octaves");
			
			ImGui::TableSliderU32("Octave Count", &settings.octave_count, 1, 10, "%u", ImGuiSliderFlags_AlwaysClamp);
			ImGui::TableDragFloat("Lacunarity", &settings.lacunarity, 0.01f);
			ImGui::TableDragFloat("Gain", &settings.gain, 0.01f);
		}
		
		if (ImGui::TableCollapsingHeader("Distortion", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Distortion");
			
			ImGui::TableCombo("Type", (s32*)&settings.distortion_type, "None\0Gradient\0", (s32)TerrainEditorDistortionType::Count);
			
			ImGui::TableDragFloat("Scale", &settings.distortion_scale, 0.25f);
			ImGui::TableDragFloat("Amplitude", &settings.distortion_amplitude, 0.01f, 0.f, FLT_MAX);
			ImGui::TableSliderU32("Octave Count", &settings.distortion_octave_count, 1, 6, "%u", ImGuiSliderFlags_AlwaysClamp);
		}
	}
	
	if (entity.terrain_mask_layer_distortion_cpu_settings) {
		auto& settings = *entity.terrain_mask_layer_distortion_cpu_settings;
		
		if (ImGui::TableCollapsingHeader("Mask", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Mask");
			
			ImGui::TableCombo("Blend Mode", (s32*)&settings.blend_mode, terrain_mask_layer_blend_mode_names, (s32)TerrainMaskLayerBlendMode::Count, (s32)TerrainMaskLayerBlendMode::Count);
		}
		
		if (ImGui::TableCollapsingHeader("Noise", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Noise");
			
			ImGui::TableCombo("Type", (s32*)&settings.type, terrain_editor_noise_type_names, (s32)TerrainEditorNoiseType::Count, (s32)TerrainEditorNoiseType::Count);
			if (ImGui::BeginTableItem("Seed")) {
				ImGui::InputInt("", (s32*)&settings.random_seed);
				ImGui::EndTableItem();
			}
			
			ImGui::TableDragFloat("Scale", &settings.scale);
			ImGui::TableSliderFloat("Anisotropy", &settings.anisotropy, -1.f, 1.f);
			ImGui::TableSliderFloat("Rotation", &settings.rotation, -180.f, 180.f);
			ImGui::TableDragFloat("Amplitude", &settings.amplitude, 0.01f, 0.f, FLT_MAX);
		}
		
		if (ImGui::TableCollapsingHeader("Octaves", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Octaves");
			
			ImGui::TableSliderU32("Octave Count", &settings.octave_count, 1, 10, "%u", ImGuiSliderFlags_AlwaysClamp);
			ImGui::TableDragFloat("Lacunarity", &settings.lacunarity, 0.01f);
			ImGui::TableDragFloat("Gain", &settings.gain, 0.01f);
		}
	}
	
	if (entity.terrain_mask_layer_slope_range_cpu_settings) {
		auto& settings = *entity.terrain_mask_layer_slope_range_cpu_settings;
		
		if (ImGui::TableCollapsingHeader("Mask", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Mask");
			
			ImGui::TableCombo("Blend Mode", (s32*)&settings.blend_mode, terrain_mask_layer_blend_mode_names, (s32)TerrainMaskLayerBlendMode::Count, (s32)TerrainMaskLayerBlendMode::Count);
		}
		
		if (ImGui::TableCollapsingHeader("Slope Range", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Slope Range");
			
			ImGui::TableSliderFloat("Angle", &settings.angle, 0.f, 90.f);
			ImGui::TableSliderFloat("Falloff", &settings.falloff, 0.f, 90.f);
		}
	}
	
	if (entity.terrain_mask_layer_height_range_cpu_settings) {
		auto& settings = *entity.terrain_mask_layer_height_range_cpu_settings;
		
		if (ImGui::TableCollapsingHeader("Mask", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Mask");
			
			ImGui::TableCombo("Blend Mode", (s32*)&settings.blend_mode, terrain_mask_layer_blend_mode_names, (s32)TerrainMaskLayerBlendMode::Count, (s32)TerrainMaskLayerBlendMode::Count);
		}
		
		if (ImGui::TableCollapsingHeader("Height Range", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Height Range");
			
			ImGui::TableDragFloat("Height", &settings.height, 0.5f);
			ImGui::TableDragFloat("Range", &settings.range, 0.5f, 0.f, FLT_MAX);
			ImGui::TableDragFloat("Falloff", &settings.falloff, 0.5f, 0.f, FLT_MAX);
		}
	}
	
	if (entity.terrain_mask_layer_flow_lines_cpu_settings) {
		auto& settings = *entity.terrain_mask_layer_flow_lines_cpu_settings;
		
		if (ImGui::TableCollapsingHeader("Mask", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Mask");
			
			ImGui::TableCombo("Blend Mode", (s32*)&settings.blend_mode, terrain_mask_layer_blend_mode_names, (s32)TerrainMaskLayerBlendMode::Count, (s32)TerrainMaskLayerBlendMode::Count);
		}
		
		if (ImGui::TableCollapsingHeader("Flow Lines", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Flow Lines");
			
			ImGui::TableSliderFloat("Scale", &settings.scale, 0.f, 4.f);
			ImGui::TableSliderFloat("Droplet Inertia", &settings.fluvial_inertia, 0.f, 1.f);
			ImGui::TableDragFloat("Flow Length", &settings.fluvial_flow_length, 0.1f, 0.1f, 256.f);
			ImGui::TableCheckbox("Use Initial Water Mask", &settings.use_initial_water_mask);
		}
	}
	
	if (entity.terrain_mask_layer_flow_erosion_cpu_settings) {
		auto& settings = *entity.terrain_mask_layer_flow_erosion_cpu_settings;
		
		if (ImGui::TableCollapsingHeader("Mask", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Mask");
			
			ImGui::TableCombo("Blend Mode", (s32*)&settings.blend_mode, terrain_mask_layer_blend_mode_names, (s32)TerrainMaskLayerBlendMode::Count, (s32)TerrainMaskLayerBlendMode::Count);
		}
		
		if (ImGui::TableCollapsingHeader("Flow Erosion", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Flow Erosion");
			
			ImGui::TableSliderFloat("Scale", &settings.scale, 0.f, 4.f);
			ImGui::TableSliderFloat("Droplet Inertia", &settings.fluvial_inertia, 0.f, 1.f);
			ImGui::TableDragFloat("Flow Length", &settings.fluvial_flow_length, 0.1f, 0.1f, 256.f);
		}
	}
	
	if (entity.terrain_mask_layer_blur_cpu_settings) {
		auto& settings = *entity.terrain_mask_layer_blur_cpu_settings;
		
		if (ImGui::TableCollapsingHeader("Mask", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Mask");
			
			ImGui::TableCombo("Blend Mode", (s32*)&settings.blend_mode, terrain_mask_layer_blend_mode_names, (s32)TerrainMaskLayerBlendMode::Count, (s32)TerrainMaskLayerBlendMode::Count);
		}
		
		if (ImGui::TableCollapsingHeader("Blur", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiScopeID("Blur");
			
			ImGui::TableSliderFloat("Radius", &settings.radius, 0.f, 8.f);
		}
	}
}

static bool AssetComponentEntityView(StackAllocator* alloc, AssetEntitySystem& asset_system, AssetEntityEditorQuery entity) {
	bool should_recreate_asset = false;
	
	if (entity.mesh_source_data) {
		ImGui::TableInputText("Mesh Source Data", entity.mesh_source_data->filepath, &asset_system.heap);
	}
	
	if (entity.mesh_runtime_data_layout) {
		auto guid_string = StringFormat(alloc, "0x%"_sl, (void*)entity.mesh_runtime_data_layout->file_guid);
		ImGui::TableInputText("File GUID", guid_string, nullptr);
		
		if (ImGui::BeginTableItem("File Version")) {
			ImGui::Text("%llu", entity.mesh_runtime_data_layout->version);
			ImGui::EndTableItem();
		}
		
		if (ImGui::BeginTableItem("Page Count")) {
			ImGui::Text("%u", entity.mesh_runtime_data_layout->page_count);
			ImGui::EndTableItem();
		}
		
		if (ImGui::BeginTableItem("Meshlet Group Count")) {
			ImGui::Text("%u (%.1f KB)", entity.mesh_runtime_data_layout->meshlet_group_count, (float)(entity.mesh_runtime_data_layout->meshlet_group_count * sizeof(MeshletGroup)) / 1024.f);
			ImGui::EndTableItem();
		}
		
		if (ImGui::BeginTableItem("Meshlet Count")) {
			ImGui::Text("%u", entity.mesh_runtime_data_layout->meshlet_count);
			ImGui::EndTableItem();
		}
	}
	
	if (entity.mesh_runtime_data_layout) {
		if (ImGui::BeginTableItem("Reload From Source")) {
			if (ImGui::Button("Reload", ImVec2(-1.f, 0.f))) {
				should_recreate_asset = true;
				entity.mesh_runtime_data_layout->version = 0;
			}
			ImGui::EndTableItem();
		}
	}
	
	
	if (entity.texture_source_data) {
		ImGui::TableInputText("Texture Source Data", entity.texture_source_data->filepath, &asset_system.heap);
		
		compile_const char* texture_asset_target_encoding_names[(u32)TextureAssetTargetEncoding::Count] = {
			"BC1_UNORM_SRGB",
			"BC1_UNORM",
			"BC4_UNORM",
			"BC5_UNORM",
			"BC5_NORMAL_MAP",
		};
		
		if (ImGui::BeginTableItem("Encoding Format")) {
			ImGui::Combo("", (s32*)&entity.texture_source_data->target_encoding, texture_asset_target_encoding_names, (s32)TextureAssetTargetEncoding::Count);
			ImGui::EndTableItem();
		}
		
		if (entity.texture_source_data->target_encoding == TextureAssetTargetEncoding::BC5_NORMAL_MAP) {
			ImGui::TableCombo("Source Normal Convention", (s32*)&entity.texture_source_data->source_normal_convention, "DirectX\0OpenGL\0");
		}
	}
	
	if (entity.texture_runtime_data_layout) {
		auto guid_string = StringFormat(alloc, "0x%"_sl, (void*)entity.texture_runtime_data_layout->file_guid);
		ImGui::TableInputText("File GUID", guid_string, nullptr);
		
		if (ImGui::BeginTableItem("File Version")) {
			ImGui::Text("%llu", entity.texture_runtime_data_layout->version);
			ImGui::EndTableItem();
		}
		
		auto size = entity.texture_runtime_data_layout->size;
		if (ImGui::BeginTableItem("Texture Size")) {
			if (size.type == TextureSizeType::Texture3D) {
				ImGui::Text("%ux%ux%u, %u", size.x, size.y, size.DepthSliceCount(), size.mips);
			} else {
				ImGui::Text("%ux%u, %u, %u", size.x, size.y, size.ArraySliceCount(), size.mips);
			}
			ImGui::EndTableItem();
		}
		
		if (ImGui::BeginTableItem("Texture Array Size")) {
			ImGui::Text("%u", size.ArraySliceCount());
			ImGui::EndTableItem();
		}
		
		if (ImGui::BeginTableItem("Texture Mip Count")) {
			ImGui::Text("%u", size.mips);
			ImGui::EndTableItem();
		}
	}
	
	if (entity.texture_descriptor_allocation) {
		auto descriptor_index_string = StringFormat(alloc, "%"_sl, entity.texture_descriptor_allocation->index);
		ImGui::TableInputText("Descriptor Index", descriptor_index_string, nullptr);
		
		if (entity.texture_runtime_data_layout && entity.texture_cpu_streaming_requests && ImGui::BeginTableItem("Preview")) {
			entity.texture_cpu_streaming_requests->RequestMinimumResidency(128);
			auto texture_size = entity.texture_runtime_data_layout->size;
			
			float2 preview_size = 128.f;
			if (texture_size.x > texture_size.y) {
				preview_size.y *= (float)texture_size.y / (float)texture_size.x;
			} else {
				preview_size.x *= (float)texture_size.x / (float)texture_size.y;
			}
			
			auto texture_id = ImGuiTextureID(entity.texture_descriptor_allocation->index, texture_size.type);
			ImGui::ImageButtonEx("Texture", texture_id, preview_size);
			ImGui::EndTableItem();
		}
	}
	
	if (entity.texture_runtime_data_layout) {
		if (ImGui::BeginTableItem("Reload From Source")) {
			if (ImGui::Button("Reload", ImVec2(-1.f, 0.f))) {
				should_recreate_asset = true;
				entity.texture_runtime_data_layout->version = 0;
			}
			ImGui::EndTableItem();
		}
	}
	
	if (entity.material_texture_data) {
		auto* texture_data = entity.material_texture_data;
		
		float3 albedo = Math::EncodeSRGB(Math::DecodeR10G10B10_UNORM(texture_data->default_albedo)); // Edit in SRGB, store in linear.
		if (ImGui::TableEntityComboBoxWithColor(alloc, "Albedo", &asset_system, &albedo.x, 3, &texture_data->albedo.guid, ECS::GetEntityTypeID<TextureAssetType>::id)) {
			texture_data->default_albedo = Math::EncodeR10G10B10_UNORM(Math::DecodeSRGB(albedo));
		}
		
		ImGui::TableEntityComboBox(alloc, "Normal", &asset_system, &texture_data->normal.guid, ECS::GetEntityTypeID<TextureAssetType>::id);
		
		float roughness = Math::DecodeR16_FLOAT(texture_data->default_roughness);
		if (ImGui::TableEntityComboBoxWithColor(alloc, "Roughness", &asset_system, &roughness, 1, &texture_data->roughness.guid, ECS::GetEntityTypeID<TextureAssetType>::id)) {
			texture_data->default_roughness = Math::EncodeR16_FLOAT(roughness);
		}
		
		float metalness = Math::DecodeR16_FLOAT(texture_data->default_metalness);
		if (ImGui::TableEntityComboBoxWithColor(alloc, "Metalness", &asset_system, &metalness, 1, &texture_data->metalness.guid, ECS::GetEntityTypeID<TextureAssetType>::id)) {
			texture_data->default_metalness = Math::EncodeR16_FLOAT(metalness);
		}
	}
	
	if (entity.mesh_asset_material_table) {
		auto& mesh_asset_material_table = *entity.mesh_asset_material_table;
		
		u64 material_count = mesh_asset_material_table.materials.count;
		for (u64 i = 0; i < material_count; i += 1) {
			auto& material_asset_guid = mesh_asset_material_table.materials[i];
			
			auto label = StringFormat(alloc, "Material Asset %"_sl, i);
			ImGui::TableEntityComboBox(alloc, label.data, &asset_system, &material_asset_guid.guid, ECS::GetEntityTypeID<MaterialAssetType>::id);
		}
	}
	
	
	if (entity.world_source_data) {
		auto source_data_filename = StringFormat(alloc, "./Assets/%x..csb"_sl, entity.world_source_data->world_entity.guid);
		ImGui::TableInputText("World Source Data", source_data_filename, nullptr);
	}
	
	if (entity.editor_icon_cache_settings) {
		ImGui::TableEntityComboBox(alloc, "Material Icon Mesh", &asset_system, &entity.editor_icon_cache_settings->material_icon_mesh.guid, ECS::GetEntityTypeID<MeshAssetType>::id);
	}
	
	return should_recreate_asset;
}


static bool ComponentEntityView(StackAllocator* alloc, String undo_label, WorldEntitySystem* world_system, AssetEntitySystem& asset_system, UndoRedoSystem& undo_redo_system, u64 entity_guid) {
	auto& entity_system = world_system != nullptr ? (EntitySystemBase&)*world_system : (EntitySystemBase&)asset_system;
	
	auto typed_entity_id = FindEntityByGUID(entity_system, entity_guid);
	auto* array = QueryEntityTypeArray(entity_system, typed_entity_id.entity_type_id);
	
	BeginUndoRedoCommand(undo_label, undo_redo_system, entity_system, entity_guid);
	
	auto shared_entity_components = ExtractComponentStreams<SharedEntityEditorQuery>(array, typed_entity_id.entity_id);
	SharedComponentEntityView(alloc, entity_system, shared_entity_components);
	
	bool should_recreate_asset = false;
	if (world_system != nullptr) {
		auto world_entity_components = ExtractComponentStreams<WorldEntityEditorQuery>(array, typed_entity_id.entity_id);
		WorldComponentEntityView(alloc, *world_system, asset_system, world_entity_components);
	} else {
		auto asset_entity_components = ExtractComponentStreams<AssetEntityEditorQuery>(array, typed_entity_id.entity_id);
		should_recreate_asset = AssetComponentEntityView(alloc, asset_system, asset_entity_components);
	}
	
	bool is_dragging = ImGui::IsAnyItemActive() && ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);
	bool is_dirty = EndUndoRedoCommand(undo_redo_system, is_dragging);
	
	if (is_dirty) {
		BitArraySetBit(array->dirty_mask, typed_entity_id.entity_id.index);
	}
	
	if (should_recreate_asset) {
		BitArraySetBit(array->created_mask, typed_entity_id.entity_id.index);
	}
	
	return is_dirty;
}

static bool SingleEntityView(String label, StackAllocator* alloc, WorldEntitySystem* world_system, AssetEntitySystem& asset_system, UndoRedoSystem& undo_redo_system, u64 entity_guid, bool is_disabled = false) {
	ImGui::Begin(label.data, nullptr, ImGuiWindowFlags_NoFocusOnAppearing);
	defer{ ImGui::End(); };
	
	auto table_flags = ImGuiTableFlags_NoSavedSettings | ImGuiTableFlags_PadOuterX | ImGuiTableFlags_ScrollY;
	
	if (ImGui::BeginTable("Components", 2, table_flags) == false) return false;
	defer{ ImGui::EndTable(); };
	
	ImGui::TableSetupScrollFreeze(0, 1); // Freeze header row.
	ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 1.f);
	ImGui::TableSetupColumn("Data", ImGuiTableColumnFlags_WidthStretch, 3.f);
	ImGui::TableHeadersRow();
	
	if (entity_guid == 0) return false;
	
	// Items should span full width of the column.
	ImGui::PushItemWidth(-FLT_MIN);
	defer{ ImGui::PopItemWidth(); };
	
	ImGuiScopeID((void*)entity_guid);
	
	ImGui::BeginDisabled(is_disabled);
	defer{ ImGui::EndDisabled(); };
	
	return ComponentEntityView(alloc, label, world_system, asset_system, undo_redo_system, entity_guid);
}

static bool MultiEntityView(String label, StackAllocator* alloc, WorldEntitySystem* world_system, AssetEntitySystem& asset_system, UndoRedoSystem& undo_redo_system, EditorSelectionStateEntity selection_state_entity) {
	auto& selected_entities_hash_table = selection_state_entity.selection_state->selected_entities_hash_table;
	
	u64  entity_guid = selected_entities_hash_table.count != 0 ? (*selected_entities_hash_table.begin()).key : 0;
	bool is_disabled = selected_entities_hash_table.count >= 2;
	
	return SingleEntityView(label, alloc, world_system, asset_system, undo_redo_system, entity_guid, is_disabled);
}

bool EditorPropertiesWindow(StackAllocator* alloc, UndoRedoSystem& undo_redo_system, WorldEntitySystem& world_system, AssetEntitySystem& asset_system, EditorSelectionStateEntity world_selection_state_entity, EditorSelectionStateEntity asset_selection_state_entity, u64 world_entity_guid) {
	auto editor_settings_entity = QueryFirstEntityByType<EditorSettingsEntityType>(asset_system);
	u64 editor_settings_entity_guid = editor_settings_entity.guid->guid;
	
	bool result = false;
	result |= MultiEntityView("Asset Editor"_sl, alloc, nullptr, asset_system, undo_redo_system, asset_selection_state_entity);
	result |= MultiEntityView("Entity Editor"_sl, alloc, &world_system, asset_system, undo_redo_system, world_selection_state_entity);
	result |= SingleEntityView("World System"_sl, alloc, &world_system, asset_system, undo_redo_system, world_entity_guid);
	result |= SingleEntityView("Asset System"_sl, alloc, nullptr, asset_system, undo_redo_system, editor_settings_entity_guid);
	return result;
}
