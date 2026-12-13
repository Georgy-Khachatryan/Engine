#include "RenderPasses.h"
#include "GraphicsApi/GraphicsApi.h"
#include "GraphicsApi/RecordContext.h"


void CloudEntityCullingRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, CloudVolumeShadersID, CloudVolumeShaders::CloudEntityCulling);
}

void CloudEntityCullingRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	auto* cloud_entities = QueryEntityTypeArray<CloudVolumeEntityType>(*world_system);
	if (cloud_entities->capacity != 0) { // TODO: Minimize the dispatch size.
		CmdDispatch(record_context, DivideAndRoundUp(cloud_entities->capacity, CloudCullingConstants::thread_group_size));
	}
}

void CloudCullingRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, CloudVolumeShadersID, CloudVolumeShaders::CloudCulling);
}

void CloudCullingRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	for (u32 i = 0; i < CloudCullingConstants::culling_command_bin_count; i += 1) {
		CmdSetRootArgument(record_context, root_signature.constants, { i });
		CmdDispatchIndirect(record_context, GpuAddress(VirtualResourceID::CloudCullingIndirectArguments, i * sizeof(uint4)));
	}
}

void BuildCloudUpdateListRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, CloudVolumeShadersID, CloudVolumeShaders::BuildCloudUpdateList);
}

void BuildCloudUpdateListRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	CmdDispatch(record_context, DivideAndRoundUp(CloudConstants::culling_volume_size, 4u));
}

void CompositeCloudVolumeRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, CloudVolumeShadersID, CloudVolumeShaders::CompositeCloudVolume);
}

void CompositeCloudVolumeRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	u32 indirect_arguments_offset = (u32)CloudCullingIndirectArgumentsLayout::CoarseCloudUpdateList;
	CmdDispatchIndirect(record_context, GpuAddress(VirtualResourceID::CloudCullingIndirectArguments, indirect_arguments_offset * sizeof(uint4)));
}

void BuildCloudVolumeMaskRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, CloudVolumeShadersID, CloudVolumeShaders::BuildCloudVolumeMask);
}

void BuildCloudVolumeMaskRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	CmdDispatch(record_context, DivideAndRoundUp(CloudConstants::mask_volume_size_bits, 4u));
}


void VolumeRaymarchRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, VolumeRaymarchShadersID, VolumeRaymarchShaders::VolumeRaymarch);
}

void VolumeRaymarchRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	auto render_target_size = GetTextureSize(record_context, VirtualResourceID::SceneRadiance);
	CmdDispatch(record_context, DivideAndRoundUp(uint2(render_target_size), 16u));
}

void CloudOpticalDepthVolumeRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id_optical_depth_volume = CreateComputePipeline(lib, VolumeRaymarchShadersID, VolumeRaymarchShaders::CloudOpticalDepthVolume);
	pipeline_id_shadow_map           = CreateComputePipeline(lib, VolumeRaymarchShadersID, VolumeRaymarchShaders::CloudShadowMap);
}

void CloudOpticalDepthVolumeRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	u32 indirect_arguments_offset = (u32)CloudCullingIndirectArgumentsLayout::FineCloudUpdateList;
	CmdSetPipelineState(record_context, pipeline_id_optical_depth_volume);
	CmdDispatchIndirect(record_context, GpuAddress(VirtualResourceID::CloudCullingIndirectArguments, indirect_arguments_offset * sizeof(uint4)));
	
	CmdSetPipelineState(record_context, pipeline_id_shadow_map);
	CmdDispatch(record_context, DivideAndRoundUp(uint2(CloudConstants::shadow_map_size, CloudConstants::shadow_map_size), 16u));
}

void CloudShadowMapFilterRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, VolumeRaymarchShadersID, VolumeRaymarchShaders::CloudShadowMapFilter);
}

void CloudShadowMapFilterRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	CmdDispatch(record_context, DivideAndRoundUp(uint2(CloudConstants::shadow_map_size, CloudConstants::shadow_map_size), 16u));
}

void RadianceTransferVolumeRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id_cloud_radiance_transfer_volume = CreateComputePipeline(lib, VolumeRaymarchShadersID, VolumeRaymarchShaders::CloudRadianceTransferVolume);
	pipeline_id_fog_radiance_transfer_volume   = CreateComputePipeline(lib, VolumeRaymarchShadersID, VolumeRaymarchShaders::FogRadianceTransferVolume);
}

void RadianceTransferVolumeRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	CmdSetPipelineState(record_context, pipeline_id_fog_radiance_transfer_volume);
	CmdDispatch(record_context, DivideAndRoundUp(FogConstants::lighting_volume_size, 4u));
	
	u32 indirect_arguments_offset = (u32)CloudCullingIndirectArgumentsLayout::FineCloudUpdateList;
	CmdSetPipelineState(record_context, pipeline_id_cloud_radiance_transfer_volume);
	CmdDispatchIndirect(record_context, GpuAddress(VirtualResourceID::CloudCullingIndirectArguments, indirect_arguments_offset * sizeof(uint4)));
}

void FogEpipolarShadowMapRenderPass::CreatePipelines(PipelineLibrary* lib) {
	pipeline_id = CreateComputePipeline(lib, VolumeRaymarchShadersID, VolumeRaymarchShaders::FogEpipolarShadowMap);
}

void FogEpipolarShadowMapRenderPass::RecordPass(RecordContext* record_context) {
	auto& descriptor_table = AllocateDescriptorTable(record_context, root_signature.descriptor_table);
	CmdSetRootSignature(record_context, root_signature);
	CmdSetPipelineState(record_context, pipeline_id);
	
	CmdSetRootArgument(record_context, root_signature.descriptor_table, descriptor_table);
	CmdSetRootArgument(record_context, root_signature.scene, VirtualResourceID::SceneConstants);
	
	CmdDispatch(record_context, DivideAndRoundUp(uint2(FogConstants::shadow_map_size, FogConstants::shadow_map_size), 16u));
}
