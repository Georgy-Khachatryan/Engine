#ifndef LIGHTSAMPLING_HLSL
#define LIGHTSAMPLING_HLSL

#if defined(GENERATED_LIGHTDATA_HLSL)
#include "AtmosphereSampling.hlsl"
#include "LightGridSampling.hlsl"
#include "TextureSampling.hlsl"

struct LightShadingInfo {
	float3 light_direction;
	float shadow_ray_length;
	float3 light_irradiance;
};

LightShadingInfo ComputeLightShadingInfo(float3 shading_position, u32 light_entity_index) {
	GpuLightEntityData light = light_entity_data[light_entity_index];
	
	LightShadingInfo shading_info;
	shading_info.light_irradiance = light.radiance_or_irradiance * light.color;
	
	if (light.type == LightType::Global) {
		shading_info.light_direction   = light.light_direction;
		shading_info.shadow_ray_length = 1024.0;
		shading_info.light_irradiance *= SampleTransmittanceLUT(scene.atmosphere, transmittance_lut, shading_position);
		
#if defined(SAMPLE_CLOUD_SHADOW_MAP)
		float3 shadow_view_space_position = mul(scene.clouds.world_to_view, float4(shading_position, 1.0));
		float4 shadow_clip_space_position = TransformViewToClipSpace(shadow_view_space_position, scene.clouds.view_to_clip_coef);
		float2 shadow_uv_position = NdcToScreenUv(shadow_clip_space_position.xy);
		
		if (all(shadow_uv_position >= 0) && all(shadow_uv_position <= 1.0)) {
			float3 shadow_map = SampleTextureCatmullRom(cloud_shadow_map, sampler_linear_clamp, shadow_uv_position, 0.0, CloudConstants::shadow_map_size, 1.0 / CloudConstants::shadow_map_size);
			
			// During filtering the ordering of min/max depth might get swapped.
			float min_cloud_depth = min(shadow_map.x, shadow_map.y);
			float max_cloud_depth = max(shadow_map.x, max(shadow_map.y, min_cloud_depth + (1.0 / 1024.0)));
			float optical_depth   = smoothstep(max_cloud_depth, min_cloud_depth, max(shadow_view_space_position.z, 0.0)) * shadow_map.z;
			
			shading_info.light_irradiance *= saturate(exp(-optical_depth));
		}
#endif // defined(SAMPLE_CLOUD_SHADOW_MAP)
	} else {
		float3 light_vector = light.light_position - shading_position;
		float distance_to_light_square = dot(light_vector, light_vector);
		float distance_to_light = sqrt(distance_to_light_square);
		
		shading_info.light_direction   = light_vector / distance_to_light;
		shading_info.shadow_ray_length = distance_to_light;
		
		// Converts Spot or Point light radiance to irradiance. Attenuation radius and light radius are not physically based.
		float attenuation = SmoothStep(light.distance_attenuation, distance_to_light) / (distance_to_light_square + Pow2(light.light_radius) * 0.5);
		
		if (light.type == LightType::Spot) {
			attenuation *= SmoothStep(light.angle_attenuation, dot(shading_info.light_direction, light.light_direction));
		}
		
		shading_info.light_irradiance *= attenuation;
	}
	
	return shading_info;
}


struct LightSample {
	u32 light_entity_index;
	float inv_pdf;
};

LightSample SampleLightUniform(float3 shading_position, inout uint hash) {
	u32 cell_offset = ComputeLightGridCellOffset(shading_position);
	u32 light_count = min(light_culling_grid[cell_offset], LightCullingConstants::max_lights_per_cell);
	
	LightSample sample;
	sample.light_entity_index = u32_max;
	sample.inv_pdf = (float)light_count;
	
	if (light_count != 0) {
		u32 light_index_in_cell = ComputeRandomU32(hash, light_count);
		sample.light_entity_index = light_culling_grid[cell_offset + light_index_in_cell + 1u];
	}
	
	return sample;
}

LightSample SampleLightWRS(float3 shading_position, float3 world_space_normal, float random, float minimum_light_weight = 0.0) {
	u32 cell_offset = ComputeLightGridCellOffset(shading_position);
	u32 light_count = min(light_culling_grid[cell_offset], LightCullingConstants::max_lights_per_cell);
	
	LightSample sample;
	sample.light_entity_index = u32_max;
	sample.inv_pdf            = 0.0;
	
	if (light_count != 0) {
		float weight_sum = 0.0;
		for (uint light_index_in_cell = 0; light_index_in_cell < light_count; light_index_in_cell += 1) {
			u32 light_entity_index = light_culling_grid[cell_offset + light_index_in_cell + 1u];
			
			// TODO: Account for BRDF during sampling.
			LightShadingInfo shading_info = ComputeLightShadingInfo(shading_position, light_entity_index);
			float weight = dot(shading_info.light_irradiance, rec709_luminance_coefficients) * saturate(dot(shading_info.light_direction, world_space_normal));
			
			weight = log2(weight + 1.0);
			
			if (weight > 0) {
				weight_sum += weight;
				
				float p = (weight / weight_sum);
				bool commit_sample = (random < p);
				
				if (commit_sample) {
					sample.light_entity_index = light_entity_index;
					sample.inv_pdf            = (1.0 / weight);
				}
				
				// Warp the random number instead of generating a new one.
				random = commit_sample ? (random / p) : ((random - p) / (1.0 - p));
			}
		}
		sample.inv_pdf *= weight_sum;
	}
	
	return sample;
}

LightSample SampleLightWRS(
	float3 shading_position,
	float3 world_space_normal,
	float random,
	float minimum_light_weight,
	bool src_tile_valid,
	u32 src_tile_index,
	RWStructuredBuffer<u32> visible_light_tile_list
) {
	u32 cell_offset = ComputeLightGridCellOffset(shading_position);
	u32 light_count = min(light_culling_grid[cell_offset], LightCullingConstants::max_lights_per_cell);
	
	LightSample sample;
	sample.light_entity_index = u32_max;
	sample.inv_pdf            = 0.0;
	
	if (light_count != 0) {
		u32 src_light_index_in_tile = 0;
		uint visible_light_entity_index = src_tile_valid ? visible_light_tile_list[src_tile_index * LightingConstants::visible_light_tile_area + src_light_index_in_tile] : u32_max;
		src_light_index_in_tile += 1;
		
		float weight_sum = 0.0;
		for (uint light_index_in_cell = 0; light_index_in_cell < light_count; light_index_in_cell += 1) {
			u32 light_entity_index = light_culling_grid[cell_offset + light_index_in_cell + 1u];
			
			// TODO: Account for BRDF during sampling.
			LightShadingInfo shading_info = ComputeLightShadingInfo(shading_position, light_entity_index);
			float weight = dot(shading_info.light_irradiance, rec709_luminance_coefficients) * saturate(dot(shading_info.light_direction, world_space_normal));
			
			weight = log2(weight + 1.0);
			
			while (src_tile_valid && (visible_light_entity_index < light_entity_index) && (src_light_index_in_tile < LightingConstants::visible_light_tile_area)) {
				visible_light_entity_index = visible_light_tile_list[src_tile_index * LightingConstants::visible_light_tile_area + src_light_index_in_tile];
				src_light_index_in_tile += 1;
			}
			
			bool light_is_maybe_visible = (visible_light_entity_index == light_entity_index);
			weight *= light_is_maybe_visible ? 32.0 : 1.0;
			
			if (weight > minimum_light_weight) {
				weight_sum += weight;
				
				float p = (weight / weight_sum);
				bool commit_sample = (random < p);
				
				if (commit_sample) {
					sample.light_entity_index = light_entity_index;
					sample.inv_pdf            = (1.0 / weight);
				}
				
				// Warp the random number instead of generating a new one.
				random = commit_sample ? (random / p) : ((random - p) / (1.0 - p));
			}
		}
		sample.inv_pdf *= weight_sum;
	}
	
	return sample;
}
#endif // defined(GENERATED_LIGHTDATA_HLSL)


compile_const float light_penumbra_size = 0.00459903;
// compile_const float light_penumbra_size = 0.01;
// compile_const float light_penumbra_size = 0.1;

struct ShadowSampler {
	float2 penumbra_noise;
	
	static RayDesc CreateShadowRay(float3 ray_origin, float3 ray_direction, float ray_length, float2 penumbra_noise) {
		float3x3 world_to_light = BuildOrthonormalBasis(ray_direction);
		float3x3 light_to_world = transpose(world_to_light);
		
		RayDesc ray_desc;
		ray_desc.Origin    = ray_origin;
		ray_desc.Direction = normalize(ray_direction + mul(light_to_world, float3(penumbra_noise * light_penumbra_size, 0.0)));
		ray_desc.TMin      = 0.0;
		ray_desc.TMax      = ray_length;
		
		return ray_desc;
	}
	
	float EvaluateVisibility(float3 ray_origin, float3 ray_direction, float ray_length) {
		RayQuery<
			RAY_FLAG_CULL_NON_OPAQUE |
			RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES |
			RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH |
			RAY_FLAG_NONE
		> ray_query;
		
		RayDesc ray_desc = ShadowSampler::CreateShadowRay(ray_origin, ray_direction, ray_length, penumbra_noise);
		
		ray_query.TraceRayInline(scene_tlas, 0, 0xFF, ray_desc);
		
		while (ray_query.Proceed()) {
			
		}
		
		return ray_query.CommittedStatus() == COMMITTED_NOTHING ? 1.0 : 0.0;
	}
};

#endif // LIGHTSAMPLING_HLSL
