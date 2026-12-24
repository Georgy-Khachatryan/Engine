#pragma once
#include "Basic/Basic.h"
#include "Basic/BasicMath.h"
#include "Basic/BasicArray.h"
#include <SDK/imgui/imgui.h>


struct EntitySystemBase;
struct GraphicsContext;
struct HeapAllocator;
struct String;
struct SystemWindow;
struct EntityTypeID;
struct ImGuiContext3D;
struct ImGuiDrawList3D;
enum struct TextureSizeType : u8;

void ImGuiInitializeContext(HeapAllocator* heap);
void ImGuiInitializeWindow(SystemWindow* window);
void ImGuiReleaseContext(GraphicsContext* graphics_context);
void ImGuiBeginFrame(SystemWindow* window);


struct ImGuiMouseLock {
	ImVec2 inclusive_lock_rect_min;
	ImVec2 inclusive_lock_rect_max;
	bool should_lock_mouse = false;
	
	ImGuiMouseButton locked_mouse_button = ImGuiMouseButton_COUNT;
	ImVec2 locked_mouse_pos;
	
	void Update(ImGuiMouseButton button);
	ImVec2 GetMousePos();
};

struct ImGuiTextureID {
	ImGuiTextureID(u32 descriptor_index, TextureSizeType texture_type = (TextureSizeType)0)
		: descriptor_index(descriptor_index), texture_type(texture_type) {}
	
	u32 descriptor_index = 0;
	TextureSizeType texture_type = (TextureSizeType)0;
};

#define ImGuiScopeID(...) ImGui::PushID(__VA_ARGS__); defer{ ImGui::PopID(); }

namespace ImGui {
	bool InputText(const char* label, String& string, HeapAllocator* heap, ImGuiInputTextFlags flags = 0, ImGuiInputTextCallback callback = nullptr, void* user_data = nullptr);
	bool InputTextWithHint(const char* label, const char* hint, String& string, HeapAllocator* heap, ImGuiInputTextFlags flags = 0, ImGuiInputTextCallback callback = nullptr, void* user_data = nullptr);
	bool DragFloatWithReset(const char* label, float* data, u32 component_count, float v_speed = 1.f, float v_min = 0.f, float v_max = 0.f, const char* format = "%.3f", ImGuiSliderFlags flags = 0, const char* const* component_labels = nullptr, const float* default_values = nullptr);
	bool ColorEditN(const char* label, float* color, u32 component_count);
	bool EntityComboBox(StackAllocator* alloc, const char* label, EntitySystemBase* entity_system, u64* guid, EntityTypeID entity_type_id);
	bool EntityComboBoxWithColor(StackAllocator* alloc, const char* label, EntitySystemBase* entity_system, float* color, u32 channel_count, u64* guid, EntityTypeID entity_type_id);
	bool ComboBoxWithSearch(StackAllocator* alloc, const char* label, s32* current_item, const char* const items[], s32 items_count, s32 popup_max_height_in_items = -1);
	bool ImageButtonEx(const char* str_id, ImGuiTextureID texture_id, const ImVec2& image_size, ImGuiButtonFlags flags = 0, const ImVec2& uv_min = ImVec2(0.f, 0.f), const ImVec2& uv_max = ImVec2(1.f, 1.f));
	bool EntityDragDropSource(EntityTypeID entity_type_id, u64 guid);
	bool EntityDragDropTarget(EntityTypeID entity_type_id, u64* guid);
	
	bool BeginMainMenuBarEx(float frame_padding_y = -1.f); // The first call of the frame should provide padding that all subsequent calls would use.
	void EndMainMenuBarEx();
	
	// Widgets for 2 column (Name, Data) tables:
	bool BeginTableItem(const char* label);
	void EndTableItem();
	
	bool TableCollapsingHeader(const char* label, ImGuiTreeNodeFlags flags = 0);
	void TableLabelText(const char* label, float max_width = -1.f); // Right justified, clips with ellipsis on the right side.
	bool TableInputText(const char* label, String& string, HeapAllocator* heap, ImGuiInputTextFlags flags = 0, ImGuiInputTextCallback callback = nullptr, void* user_data = nullptr);
	bool TableDragFloatWithReset(const char* label, float* data, u32 component_count, float v_speed = 1.f, float v_min = 0.f, float v_max = 0.f, const char* format = "%.3f", ImGuiSliderFlags flags = 0, const char* const* component_labels = nullptr, const float* default_values = nullptr);
	bool TableDragFloat(const char* label, float* data, float v_speed = 1.f, float v_min = 0.f, float v_max = 0.f, const char* format = "%.3f", ImGuiSliderFlags flags = 0);
	bool TableSliderFloat(const char* label, float* v, float v_min, float v_max, const char* format = "%.3f", ImGuiSliderFlags flags = 0);
	bool TableSliderU32(const char* label, u32* v, u32 v_min, u32 v_max, const char* format = "%u", ImGuiSliderFlags flags = 0);
	bool TableCheckbox(const char* label, bool* value);
	bool TableCombo(const char* label, s32* current_item, const char* items_separated_by_zeros, s32 popup_max_height_in_items = -1);
	bool TableCombo(const char* label, s32* current_item, const char* const items[], s32 items_count, s32 popup_max_height_in_items = -1);
	bool TableEntityComboBox(StackAllocator* alloc, const char* label, EntitySystemBase* entity_system, u64* guid, EntityTypeID entity_type_id);
	bool TableEntityComboBoxWithColor(StackAllocator* alloc, const char* label, EntitySystemBase* entity_system, float* color, u32 channel_count, u64* guid, EntityTypeID entity_type_id);
	bool TableComboBoxWithSearch(StackAllocator* alloc, const char* label, s32* current_item, const char* const items[], s32 items_count, s32 popup_max_height_in_items = -1);
	
	ImGuiMouseLock BeginMouseLock(bool should_lock_mouse, ImVec2 inclusive_lock_rect_min, ImVec2 inclusive_lock_rect_max);
	ImGuiMouseButton EndMouseLock(ImGuiMouseLock& lock);
	
	void CreateContext3D();
	void DestroyContext3D();
	ImGuiContext3D* GetCurrentContext3D();
	
	void SetWindowDrawList3D(ImGuiDrawList3D* draw_list_3d);
	ImGuiDrawList3D* GetWindowDrawList3D();
	
	void PushScalingOrigin3D(const float3& scaling_origin, const float3& camera_position, const float4& view_to_clip_coef, float render_target_size_x, float widget_to_pixel_scale);
	void PopScalingOrigin3D();
	
	bool DragVector3D(const char* label, float3& position, const float3& offset, float3 direction, float length, float radius, u32 color);
	bool DragPlane3D(const char* label, float3& position, const float3& offset, const float3& direction, const quat& rotation, const float3& half_extent, u32 color);
	bool DragKnob3D(const char* label, quat& rotation, const float3& position, const float3& direction, float major_radius, float minor_radius, u32 color);
}


struct DebugMeshInstance;
struct DebugMeshInstanceArray;
enum struct DebugMeshInstanceType : u32;

struct ImGuiDrawList3D {
	StackAllocator* alloc = nullptr;
	
	FixedCountArray<Array<DebugMeshInstance>, 4> debug_mesh_instances_by_type;
	Array<DebugMeshInstanceArray> debug_mesh_instance_arrays;
	
	Math::RayInfo mouse_ray;
	float min_hit_distance = FLT_MAX;
	
	float scale = 1.f;
	FixedCapacityArray<float, 4> scale_stack;
	
	void AddSphere(const float3& position, float radius, u32 color);
	void AddSphere(const float3& position, const quat& rotation, const float3& radius, u32 color);
	void AddCube(const float3& position, const quat& rotation, const float3& half_extent, u32 color);
	void AddCylinder(const float3& position, const quat& rotation, float height, float radius_0, float radius_1, u32 color);
	void AddTorus(const float3& position, const quat& rotation, float major_radius, float minor_radius, u32 color);
	void AddArrow(const float3& position, const float3& direction, float length, float radius, u32 color);
	void AddArrow(const float3& from, const float3& to, float radius, u32 color);
	
	void AddInstanceOfType(DebugMeshInstanceType instance_type, const float3& position, u32 color, const quat& rotation, const float4& packed_data);
	
	ArrayView<DebugMeshInstanceArray> Flush();
};

struct ImGuiContext3D {
	// DragVector3D:
	float3 initial_position;
	float3 initial_time;
	quat   initial_rotation;
	float3 initial_direction;
	float3 initial_offset;
	
	bool hide_inactive_widgets = false;
};
