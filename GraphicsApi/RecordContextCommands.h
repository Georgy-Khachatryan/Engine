#pragma once
#include "Basic/Basic.h"
#include "RecordContext.h"

enum struct CommandType : u16 {
	None                  = 0,
	Jump                  = 1,
	Dispatch              = 2,
	DispatchMesh          = 3,
	DispatchRays          = 4,
	DrawInstanced         = 5,
	DrawIndexedInstanced  = 6,
	ExecuteIndirect       = 7,
	BuildMeshletRTAS      = 8,
	MoveMeshletRTAS       = 9,
	BuildMeshletBLAS      = 10,
	BuildTLAS             = 11,
	CopyBufferToTexture   = 12,
	CopyBufferToBuffer    = 13,
	ClearRenderTarget     = 14,
	ClearDepthStencil     = 15,
	SetRenderTargets      = 16,
	SetViewport           = 17,
	SetScissor            = 18,
	SetIndexBufferView    = 19,
	SetRootSignature      = 20,
	SetPipelineState      = 21,
	SetDescriptorTable    = 22,
	SetPushConstants      = 23,
	SetConstantBuffer     = 24,
	BeginProfilerScope    = 25,
	EndProfilerScope      = 26,
	DispatchXeSS          = 27,
	DispatchDLSS          = 28,
	
	Count
};

struct RecordContextCommandPacket {
	CommandType packet_type = CommandType::None;
	u16 packet_size = 0;
};

struct CmdJumpPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::Jump;
	
	u8* command_memory = nullptr;
};

struct CmdDispatchPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::Dispatch;
	
	uint3 group_count;
};

struct CmdDispatchMeshPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::DispatchMesh;
	
	uint3 group_count;
};

struct CmdDispatchRaysPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::DispatchRays;
	
	uint3 group_count;
	u32 pipeline_index = 0;
};

struct CmdDrawInstancedPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::DrawInstanced;
	
	u32 vertex_count_per_instance = 0;
	u32 instance_count            = 0;
	u32 start_vertex_location     = 0;
	u32 start_instance_location   = 0;
};

struct CmdDrawIndexedInstancedPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::DrawIndexedInstanced;
	
	u32 index_count_per_instance = 0;
	u32 instance_count           = 0;
	u32 start_index_location     = 0;
	u32 base_vertex_location     = 0;
	u32 start_instance_location  = 0;
};

struct CmdExecuteIndirectPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::ExecuteIndirect;
	
	CommandType indirect_command_type = CommandType::None;
	GpuAddress indirect_arguments;
};

struct CmdBuildMeshletRtasPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::BuildMeshletRTAS;
	
	ArrayView<BuildInputsMeshletRTAS> inputs;
};

struct CmdMoveMeshletRtasPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::MoveMeshletRTAS;
	
	ArrayView<MoveInputsMeshletRTAS> inputs;
};

struct CmdBuildMeshletBlasPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::BuildMeshletBLAS;
	
	BuildInputsMeshletBLAS inputs;
};

struct CmdBuildTlasPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::BuildTLAS;
	
	BuildInputsTLAS inputs;
};

struct CmdCopyBufferToTexturePacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::CopyBufferToTexture;
	
	GpuAddress        src_buffer_gpu_address  = {};
	VirtualResourceID dst_texture_resource_id = {};
	
	u32 src_row_pitch = 0;
	uint3 src_size = 0;
	
	u32 dst_subresource_index = 0;
	uint3 dst_offset = 0;
};

struct CmdCopyBufferToBufferPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::CopyBufferToBuffer;
	
	VirtualResourceID src_resource_id = {};
	VirtualResourceID dst_resource_id = {};
	ArrayView<CopyBufferToBufferCommand> commands;
};

struct CmdClearRenderTargetPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::ClearRenderTarget;
	
	VirtualResourceID resource_id = {};
};

struct CmdClearDepthStencilPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::ClearDepthStencil;
	
	VirtualResourceID resource_id = {};
};

struct CmdSetRenderTargetsPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::SetRenderTargets;
	
	ArrayView<VirtualResourceID> resource_ids;
	VirtualResourceID depth_stencil_resource_id;
};

struct CmdSetViewportAndScissorPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::None;
	
	uint2 min = 0;
	uint2 max = 0;
};

struct CmdSetIndexBufferViewPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::SetIndexBufferView;
	
	GpuAddress gpu_address = {};
	u32 size = 0;
	TextureFormat format {};
};

struct CmdSetRootSignaturePacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::SetRootSignature;
	
	RootSignatureID root_signature_id = { 0 };
	CommandQueueType pass_type = CommandQueueType::Graphics;
};

struct CmdSetPipelineStatePacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::SetPipelineState;
	
	PipelineID pipeline_id;
};

struct CmdSetDescriptorTablePacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::SetDescriptorTable;
	
	u32 offset = 0;
	CommandQueueType pass_type = CommandQueueType::Graphics;
	u32 descriptor_heap_offset = 0;
};

struct CmdSetPushConstantsPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::SetPushConstants;
	
	u32 offset = 0;
	CommandQueueType pass_type = CommandQueueType::Graphics;
	ArrayView<u32> push_constants;
};

struct CmdSetConstantBufferPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::SetConstantBuffer;
	
	u32 offset = 0;
	CommandQueueType pass_type = CommandQueueType::Graphics;
	GpuAddress gpu_address = {};
};

struct CmdBeginProfilerScopePacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::BeginProfilerScope;
	
	String label;
};

struct CmdEndProfilerScopePacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::EndProfilerScope;
};

struct CmdDispatchXessPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::DispatchXeSS;
	
	XessDispatchContext context;
};

struct CmdDispatchDlssPacket : RecordContextCommandPacket {
	compile_const CommandType my_type = CommandType::DispatchDLSS;
	
	DlssDispatchContext context;
};
