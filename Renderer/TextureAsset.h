#pragma once
#include "Basic/Basic.h"
#include "Basic/BasicFiles.h"
#include "Basic/BasicString.h"
#include "EntitySystem/EntitySystem.h"
#include "EntitySystem/Components.h"
#include "GraphicsApi/GraphicsApiTypes.h"


NOTES()
enum struct TextureAssetTargetEncoding : u32 {
	BC1_UNORM_SRGB = 0,
	BC1_UNORM      = 1,
	BC4_UNORM      = 2,
	BC5_UNORM      = 3,
	BC5_NORMAL_MAP = 4,
	// TODO: BC6H, BC7
	Count
};

NOTES()
enum struct TextureAssetSourceNormalConvention : u32 {
	DirectX = 0, // Default, our native convention. Texcoord V axis is down.
	OpenGL  = 1, // Texcoord V axis is up.
	
	Count
};

NOTES()
struct TextureSourceData {
	String filepath;
	
	TextureAssetTargetEncoding target_encoding = TextureAssetTargetEncoding::BC1_UNORM_SRGB;
	TextureAssetSourceNormalConvention source_normal_convention = TextureAssetSourceNormalConvention::DirectX;
};

// No SaveLoad for tooling, TextureRuntimeDataLayout is part of the texture file and should be kept in sync with it (and not go through Undo/Redo).
NOTES(Meta::SaveLoadOptions{ SaveLoadFlags::SaveLoadToDisk })
struct TextureRuntimeDataLayout {
	compile_const u64 current_version = 1;
	
	u64 file_guid = 0;
	u64 version   = 0;
	
	TextureSize size;
};

struct TextureImportResult {
	TextureRuntimeDataLayout layout;
	bool success = false;
};

NOTES(Meta::SaveLoadOptions{ SaveLoadFlags::None })
struct TextureRuntimeFile {
	FileHandle file;
};

NOTES(Meta::SaveLoadOptions{ SaveLoadFlags::None })
struct TextureDescriptorAllocation {
	u32 index = u32_max;
};

NOTES(Meta::SaveLoadOptions{ SaveLoadFlags::None })
struct TextureRuntimeAllocation {
	NativeTextureResource resource;
	SparseTextureLayout sparse_layout;
};

NOTES(Meta::SaveLoadOptions{ SaveLoadFlags::None })
struct TextureRuntimeCpuStreamingRequest {
	u16 mip_level_mask    = 0;
	u16 target_resolution = 0;
	
	bool RequestMinimumResidency(u32 requested_resolution = 128u) {
		target_resolution = Math::Max(target_resolution, (u16)requested_resolution);
		return mip_level_mask != 0u;
	}
};

using TextureAssetGUID = EntityGUID<struct TextureAssetType>;


NOTES(Meta::EntityType{}, Meta::ComponentQuery{})
struct TextureAssetType {
	ECS::Component<GuidComponent> guid;
	ECS::Component<NameComponent> name;
	
	ECS::Component<TextureSourceData>                 source_data;
	ECS::Component<TextureRuntimeDataLayout>          runtime_data_layout;
	ECS::Component<TextureRuntimeFile>                runtime_file;
	ECS::Component<TextureDescriptorAllocation>       descriptor_allocation;
	ECS::Component<TextureRuntimeAllocation>          resource_allocation;
	ECS::Component<TextureRuntimeCpuStreamingRequest> cpu_streaming_requests;
};
