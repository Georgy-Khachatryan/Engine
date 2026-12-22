#include "RenderPasses.h"
#include "GraphicsApi/GraphicsApi.h"
#include "GraphicsApi/RecordContext.h"


void DeferredLightingRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, DeferredLightingShaders::DeferredLighting);
}

void DeferredLightingRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	auto render_target_size = GetTextureSize(record_context, VirtualResourceID::SceneRadiance);
	CmdDispatch(record_context, DivideAndRoundUp(uint2(render_target_size), 16u));
}

void BuildVisibleLightTileListRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, DeferredLightingShaders::BuildVisibleLightTileList);
}

void BuildVisibleLightTileListRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	auto render_target_size = GetTextureSize(record_context, VirtualResourceID::SceneRadiance);
	CmdDispatch(record_context, DivideAndRoundUp(uint2(render_target_size), LightingConstants::visible_light_tile_size));
}


void RadianceCacheTraceRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, RadianceCacheShaders::RadianceCacheTrace);
}

void RadianceCacheTraceRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	auto render_target_size = GetTextureSize(record_context, VirtualResourceID::SceneRadiance);
	CmdDispatch(record_context, DivideAndRoundUp(DivideAndRoundUp(uint2(render_target_size), LightingConstants::radiance_cache_strata_size), 16u));
}

void RadianceCacheUpdateRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, RadianceCacheShaders::RadianceCacheUpdate);
}

void RadianceCacheUpdateRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	CmdDispatch(record_context, DivideAndRoundUp(LightingConstants::radiance_hash_table_size, 256u));
}


void IndirectDiffuseRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, IndirectLightingShaders::IndirectDiffuse);
}

void IndirectDiffuseRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	auto render_target_size = GetTextureSize(record_context, VirtualResourceID::SceneRadiance);
	CmdDispatch(record_context, DivideAndRoundUp(uint2(render_target_size), 16u));
}

void IndirectSpecularRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, IndirectLightingShaders::IndirectSpecular);
}

void IndirectSpecularRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	auto render_target_size = GetTextureSize(record_context, VirtualResourceID::SceneRadiance);
	CmdDispatch(record_context, DivideAndRoundUp(uint2(render_target_size), 16u));
}

void UpdateCdfHashTableRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, IndirectLightingShaders::UpdateCdfHashTable);
}

void UpdateCdfHashTableRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	CmdDispatch(record_context, DivideAndRoundUp(LightingConstants::cdf_hash_table_size, 256u));
}

void IndirectDiffuseTileCdfRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, IndirectLightingShaders::IndirectDiffuseTileCDF);
}

void IndirectDiffuseTileCdfRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	for (u32 i = 0; i < LightingConstants::cdf_mip_count; i += 1) {
		descriptor_table.indirect_diffuse_tile_cdf[i].Bind(VirtualResourceID::IndirectDiffuseTileCDF, i);
	}
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	auto render_target_size = GetTextureSize(record_context, VirtualResourceID::IndirectDiffuseTileCDF);
	CmdDispatch(record_context, DivideAndRoundUp(uint2(render_target_size), LightingConstants::cdf_tile_size));
}


void DenoiserDisocclusionMaskRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, LightingDenoiserShaders::DisocclusionMask);
}

void DenoiserDisocclusionMaskRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	auto render_target_size = GetTextureSize(record_context, VirtualResourceID::SceneRadiance);
	CmdDispatch(record_context, DivideAndRoundUp(uint2(render_target_size), 16u));
}

void LightingTemporalDenoiserRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, LightingDenoiserShaders::TemporalPass);
}

void LightingTemporalDenoiserRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	auto render_target_size = GetTextureSize(record_context, VirtualResourceID::SceneRadiance);
	CmdDispatch(record_context, DivideAndRoundUp(uint2(render_target_size), 16u));
}

void LightingSpatialDenoiserRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, LightingDenoiserShaders::SpatialPass);
}

void LightingSpatialDenoiserRenderPass::RecordPass(RecordContext* record_context) {
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	for (u32 pass_index = 0; pass_index < 2; pass_index += 1) {
		auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
		
		if (pass_index == 0) {
			descriptor_table.denoiser_radiance_history_s_1 = VirtualResourceID::DenoiserRadianceHistoryS1;
			descriptor_table.denoiser_radiance_history_d_1 = VirtualResourceID::DenoiserRadianceHistoryD1;
			descriptor_table.denoiser_radiance_history_s_0 = VirtualResourceID::DenoiserRadianceSourceS;
			descriptor_table.denoiser_radiance_history_d_0 = VirtualResourceID::DenoiserRadianceSourceD;
		} else {
			descriptor_table.denoiser_radiance_history_s_1 = VirtualResourceID::DenoiserRadianceSourceS;
			descriptor_table.denoiser_radiance_history_d_1 = VirtualResourceID::DenoiserRadianceSourceD;
			descriptor_table.denoiser_radiance_history_s_0 = VirtualResourceID::DenoiserRadianceHistoryS0;
			descriptor_table.denoiser_radiance_history_d_0 = VirtualResourceID::DenoiserRadianceHistoryD0;
		}
		
		CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
		CmdSetRootArgument(record_context, root_signature.constants, { pass_index });
		
		auto render_target_size = GetTextureSize(record_context, VirtualResourceID::SceneRadiance);
		CmdDispatch(record_context, DivideAndRoundUp(uint2(render_target_size), 16u));
	} 
}
