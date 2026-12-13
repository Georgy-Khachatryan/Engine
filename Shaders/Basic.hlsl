#ifndef BASIC_HLSL
#define BASIC_HLSL

#if defined(ROOT_SIGNATURE_FILEPATH)
SamplerState sampler_linear_clamp  : register(s0);
SamplerState sampler_nearest_clamp : register(s1);
SamplerState sampler_linear_wrap   : register(s2);
SamplerState sampler_nearest_wrap  : register(s3);
SamplerState sampler_aniso_wrap    : register(s4);
SamplerState sampler_min_clamp     : register(s5);
SamplerState sampler_max_clamp     : register(s6);
#endif // defined(ROOT_SIGNATURE_FILEPATH)


#define compile_const static const
#define ThreadGroupSize(x, y, z) numthreads(x, y, z)
#define RayGenShader() shader("raygeneration")

using u16 = uint16_t;
using s16 = int16_t;
using u32 = uint32_t;
using s32 = int32_t;
using u64 = uint64_t;
using s64 = int64_t;
using float16 = float16_t;
using float32 = float;
using float64 = double;
using float16x2 = float16_t2;
using float16x3 = float16_t3;
using float16x4 = float16_t4;
using u16x2 = uint16_t2;
using u16x3 = uint16_t3;
using u16x4 = uint16_t4;
using s32x2 = int2;
using s32x3 = int3;
using s32x4 = int4;
using s16x2 = int16_t2;
using s16x3 = int16_t3;
using s16x4 = int16_t4;
using quat = float4;

// Unsupported in general, but for the sake of enums it's fine to use u32.
using u8 = u32;

compile_const u16 u16_max = (u16)0xFFFF;
compile_const u16 u16_min = (u16)0x0000;
compile_const s16 s16_max = (s16)0x7FFF;
compile_const s16 s16_min = (s16)0x8000;
compile_const u32 u32_max = (u32)0xFFFFFFFF;
compile_const u32 u32_min = (u32)0x00000000;
compile_const s32 s32_max = (s32)0x7FFFFFFF;
compile_const s32 s32_min = (s32)0x80000000;
compile_const u64 u64_max = (u64)0xFFFFFFFFFFFFFFFF;
compile_const u64 u64_min = (u64)0x0000000000000000;
compile_const s64 s64_max = (s64)0x7FFFFFFFFFFFFFFF;
compile_const s64 s64_min = (s64)0x8000000000000000;
compile_const float float16_max = 65504.0;

template<typename T, u32 fixed_count>
struct FixedCountArray {
	T data[fixed_count];
	compile_const u32 count    = fixed_count;
	compile_const u32 capacity = fixed_count;
	
	T operator[] (u32 index) { return data[index]; }
};

#define BEGIN_ROOT_SIGNATURE_NAMESPACE(pass_name, scope_name) namespace pass_name { namespace scope_name {
#define END_ROOT_SIGNATURE_NAMESPACE(pass_name, scope_name) } }

#define NV_SHADER_EXTN_SLOT u0
#define NV_SHADER_EXTN_REGISTER_SPACE space1

#if defined(ROOT_SIGNATURE_FILEPATH)
#include ROOT_SIGNATURE_FILEPATH
#endif // defined(ROOT_SIGNATURE_FILEPATH)


compile_const float PI                  = 3.1415927;
compile_const float TAU                 = 6.2831854;
compile_const float SQRT_THREE_OVER_TWO = 0.8660254;
compile_const float ONE_OVER_FOUR_PI    = 0.07957747;

float  Pow1(float  value) { return value; }
float2 Pow1(float2 value) { return value; }
float3 Pow1(float3 value) { return value; }
float4 Pow1(float4 value) { return value; }

float  Pow2(float  value) { return value * value; }
float2 Pow2(float2 value) { return value * value; }
float3 Pow2(float3 value) { return value * value; }
float4 Pow2(float4 value) { return value * value; }

float  Pow5(float  value) { return Pow2(Pow2(value)) * value; }
float2 Pow5(float2 value) { return Pow2(Pow2(value)) * value; }
float3 Pow5(float3 value) { return Pow2(Pow2(value)) * value; }
float4 Pow5(float4 value) { return Pow2(Pow2(value)) * value; }

float Length2(float2 value) { return dot(value, value); }
float Length2(float3 value) { return dot(value, value); }
float Length2(float4 value) { return dot(value, value); }

uint DivideAndRoundUp(uint numerator, uint denominator) { return (numerator + (denominator - 1)) / denominator; }
uint AlignUp(uint size, uint alignment) { return (size + alignment - 1) & ~(alignment - 1); }

template<typename T>
T WaveShuffleXor(T value, uint mask) { return WaveReadLaneAt(value, WaveGetLaneIndex() ^ mask); }


// Based on wyhash32 by Wang Yi https://github.com/wangyi-fudan/wyhash/blob/master/wyhash32.h (public domain).
void WyMix32(inout u32 A, inout u32 B) {
	u64 c = (u64)(A ^ 0x53C5CA59u) * (u64)(B ^ 0x74743C1Bu);
	A = (u32)(c >>  0);
	B = (u32)(c >> 32);
}

u32 WyHash32(u32 a, u32 b) {
	WyMix32(a, b);
	WyMix32(a, b);
	return a ^ b;
}

// Result has exclusive upper bound, i.e. the range is [0, 1).
float2 ComputeRandomUnorm16x2(inout uint hash) {
	float2 result = float2(hash & 0xFFFF, hash >> 16) * rcp(0x10000);
	hash = WyHash32(hash, 0);
	return result;
}

// Result has exclusive upper bound, i.e. the range is [0, 1).
float3 ComputeRandomUnorm10x3(inout uint hash) {
	float3 result = float3(uint3(hash, hash >> 10, hash >> 20) & 0x3FF) * rcp(0x400);
	hash = WyHash32(hash, 0);
	return result;
}

// Result has exclusive upper bound, i.e. the range is [0, max_value).
uint ComputeRandomU32(inout uint hash, uint max_value) {
	uint result = hash % max_value;
	hash = WyHash32(hash, 0);
	return result;
}


uint CreateBitMaskSmall(uint bit_count) {
	return ((1u << bit_count) - 1);
}

uint CreateBitMask(uint bit_count) {
	return bit_count >= 32 ? u32_max : CreateBitMaskSmall(bit_count);
}

u32 RoundUpToPowerOf2(u32 v) {
	return 1u << (firstbithigh(v - 1u) + 1u);
}

s32 FloorLog2(float value) {
	return ((asint(value) >> 23) & 0xFF) - 127;
}


//
// Based on https://fgiesen.wordpress.com/2022/09/09/morton-codes-addendum/
// See EncodeMorton2_8b_better and DecodeMorton2_8b.
//
uint MortonEncode(uint2 coordinates) {
	uint t = (coordinates.x & 0xFF) | ((coordinates.y & 0xFF) << 16);
	
	t = (t ^ (t << 4)) & 0x0F0F0F0F;
	t = (t ^ (t << 2)) & 0x33333333;
	t = (t ^ (t << 1)) & 0x55555555;
	
	return (t >> 15) | (t & 0xFFFF);
}

uint2 MortonDecode(uint code) {
	uint t = (code & 0x5555) | ((code & 0xAAAA) << 15);
	
	t = (t ^ (t >> 1)) & 0x33333333;
	t = (t ^ (t >> 2)) & 0x0F0F0F0F;
	t ^= t >> 4;
	
	return uint2(t, t >> 16) & 0xFF;
}

uint2 MortonEncode2x2(uint2 coordinates) {
	return uint2(coordinates.x & 0x1, (coordinates.y & 0x1) << 1);
}

uint2 MortonDecode2x2(uint code) {
	return uint2(code, code >> 1) & 0x1;
}

uint RowMajorEncode3D(uint3 coordinates, uint bit_count) {
	coordinates &= CreateBitMaskSmall(bit_count);
	return coordinates.x | (coordinates.y << bit_count) | (coordinates.z << bit_count * 2);
}

uint3 RowMajorDecode3D(uint code, uint bit_count) {
	return uint3(code, code >> bit_count, code >> bit_count * 2) & CreateBitMaskSmall(bit_count);
}


float3 DecodeSRGB(float3 x) { return select(x < 0.04045, (x / 12.92), pow((x + 0.055) / 1.055, 2.4)); }
float3 EncodeSRGB(float3 x) { return select(x < 0.0031308, 12.92 * x, (1.055 * pow(x, 1.0 / 2.4) - 0.055)); }
float4 DecodeSRGB(float4 x) { return float4(DecodeSRGB(x.xyz), x.w); }
float4 EncodeSRGB(float4 x) { return float4(EncodeSRGB(x.xyz), x.w); }

float4 DecodeR8G8B8A8_UNORM(uint encoded) { return unpack_u8u32(encoded) * (1.0 / 255.0); }
float4 DecodeR8G8B8A8_UNORM_SRGB(uint encoded) { return DecodeSRGB(DecodeR8G8B8A8_UNORM(encoded)); }

uint EncodeR8G8B8A8_UNORM(float4 x) { return pack_clamp_u8(s32x4(x * 255.0 + 0.5)); }
uint EncodeR8G8B8A8_UNORM(float3 x, float a = 1.0) { return EncodeR8G8B8A8_UNORM(float4(x, a)); }
uint EncodeR8G8B8A8_UNORM_SRGB(float4 x) { return EncodeR8G8B8A8_UNORM(EncodeSRGB(x)); }
uint EncodeR8G8B8A8_UNORM_SRGB(float3 x, float a = 1.0) { return EncodeR8G8B8A8_UNORM_SRGB(float4(x, a)); }

float4 DecodeR16G16B16A16_SNORM(s16x4 encoded) { return float4(encoded) * (1.0 / s16_max); }
float2 DecodeR16G16_SNORM(s16x2 encoded) { return float2(encoded) * (1.0 / s16_max); }

s16x4 EncodeR16G16B16A16_SNORM(float4 x) { return (s16x4)(x * s16_max); }
s16x2 EncodeR16G16_SNORM(float2 x) { return (s16x2)(x * s16_max); }

template<typename T = float>
vector<T, 3> DecodeR10G10B10(uint encoded) { return vector<T, 3>(uint3(encoded >> 0, encoded >> 10, encoded >> 20) & 0x3FF) / (T)1023.0; }

//
// Based on DirectX-Graphics-Samples, see license in THIRD_PARTY_LICENSES.md
//
// RGBE, aka R9G9B9E5_SHAREDEXP, is an unsigned float HDR pixel format where red, green,
// and blue all share the same exponent. The color channels store a 9-bit value ranging
// from [0/512, 511/512] which multiplies by 2^Exp and Exp ranges from [-15, 16].
// Floating point specials are not encoded.
//
uint EncodeR9G9B9E5(float3 color) {
	// To determine the shared exponent, we must clamp the channels to an expressible range.
	compile_const float max_val = asfloat(0x477F8000); // 1.FF x 2^+15
	compile_const float min_val = asfloat(0x37800000); // 1.00 x 2^-16
	
	// Non-negative and <= max_val.
	color = clamp(color, 0.0, max_val);
	
	// From the maximum channel we will determine the exponent. We clamp to a min value
	// so that the exponent is within the valid 5-bit range.
	float max_channel = max(max(min_val, color.r), max(color.g, color.b));
	
	// 'bias' has to have the biggest exponent plus 15 (and nothing in the mantissa). When
	// added to the three channels, it shifts the explicit '1' and the 8 most significant
	// mantissa bits into the low 9 bits. IEEE rules of float addition will round rather
	// than truncate the discarded bits. Channels with smaller natural exponents will be
	// shifted further to the right (discarding more bits).
	float bias = asfloat((asuint(max_channel) + 0x07804000) & 0x7F800000);
	
	// Shift bits into the right places.
	uint3 rgb = asuint(color + bias);
	uint exponent = (asuint(bias) << 4) + 0x10000000;
	return exponent | (rgb.b << 18) | (rgb.g << 9) | (rgb.r & 0x1FF);
}

float3 DecodeR9G9B9E5(uint p) {
	float3 rgb = uint3(p, p >> 9, p >> 18) & 0x1FF;
	return ldexp(rgb, (s32)(p >> 27) - 24);
}

//
// For reference see "Dithering for Floating-Point Number Representation" by Rezso Dunay, Istvan Kollar, and Bernard Widrow
//
// This implementation doesn't handle corner points, since it's rare to have changes in the exponent.
// Dither is applied in [0, q) range instead of (-q/2, +q/2) because UAV/RTV writes always round to zero.
//
template<s32 component_count>
vector<float, component_count> DitherFloat16(vector<float, component_count> value, vector<float, component_count> q) {
	compile_const float epsilon = 0.0009765625; // (float)asfloat16(asuint16((float16)1.0) + (u16)1) - (float)1.0
	
	// Subtract the exponent (scale by epsilon) before extracting the exponent to flush denorms to zero.
	vector<float, component_count> magnitude = asfloat(asint(value * epsilon) & (0xFF << 23));
	
	return value + magnitude * q;
}


//
// Scale bias with distance to prevent self shadowing artifacts when computing position from depth buffer.
// At 64m it's 1/1024, at 128 it's 2/1024, etc.
//
float3 ComputeNormalBiasFromDepth(float3 normal, float view_space_depth) {
	return normal * max(asfloat(asint(view_space_depth * (1.0 / 65536.0)) & (0xFF << 23)), 1.0 / 1024.0);
}

float3 ComputeNormalBias(float3 normal) {
	return normal * (1.0 / 1024.0);
}


bool WaveIsHighestMatchingLane(uint4 match_mask) {
	s32x4 lane_indices = (s32x4)(firstbithigh(match_mask) | uint4(0, 0x20, 0x40, 0x60));
	u32 highest_lane_index = (u32)max(max(lane_indices.x, lane_indices.y), max(lane_indices.z, lane_indices.w));
	return highest_lane_index == WaveGetLaneIndex();
}

float2 NdcToScreenUv(float2 ndc) { return float2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5); }
float2 ScreenUvToNdc(float2 uv)  { return float2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0); }

float2 NdcToScreenUvDirection(float2 ndc) { return float2(ndc.x * 0.5, ndc.y * -0.5); }
float2 ScreenUvToNdcDirection(float2 uv)  { return float2(uv.x * 2.0, uv.y * -2.0); }

float2 LutParametersToUv(float2 parameters, uint2 lut_size) { return (parameters * (lut_size - 1) + 0.5) * (1.0 / lut_size); }

// Based on https://knarkowicz.wordpress.com/2014/04/16/octahedron-normal-vector-encoding/
float2 EncodeOctahedralMap(float3 value) {
	float2 result = value.xy * (1.0 / (abs(value.x) + abs(value.y) + abs(value.z)));
	return select(value.z >= 0.0, result, (1.0 - abs(result.yx)) * select(result.xy >= 0.0, 1.0, -1.0));
}

float2 EncodeOctahedralMap01(float3 value) {
	return EncodeOctahedralMap(value) * 0.5 + 0.5;
}
 
// Optimized octahedron decoding by Rune Stubbe.
template<typename T>
vector<T, 3> DecodeOctahedralMap(vector<T, 2> value) {
	vector<T, 3> result = vector<T, 3>(value.x, value.y, (T)1.0 - abs(value.x) - abs(value.y));
	T t = saturate(-result.z);
	return normalize(vector<T, 3>(result.xy + select(result.xy >= (T)0.0, -t, t), result.z));
}

template<typename T>
vector<T, 3> DecodeOctahedralMap01(vector<T, 2> value) {
	return DecodeOctahedralMap<T>(value * (T)2.0 - (T)1.0);
}

// Based on https://x.com/rygorous/status/1292942936817115136
float2 EncodeHemiOctahedralMap(float3 value) {
	float2 t = value.xy * (1.0 / (abs(value.x) + abs(value.y) + abs(value.z)));
	return float2(t.x + t.y, t.x - t.y);
}

float2 EncodeHemiOctahedralMap01(float3 value) {
	return EncodeHemiOctahedralMap(value) * 0.5 + 0.5;
}

template<typename T>
vector<T, 3> DecodeHemiOctahedralMap(vector<T, 2> value) {
	vector<T, 2> t = vector<T, 2>(value.x + value.y, value.x - value.y);
	return normalize(vector<T, 3>(t, (T)2.0 - abs(t.x) - abs(t.y)));
}

template<typename T>
vector<T, 3> DecodeHemiOctahedralMap01(vector<T, 2> value) { // Same as DecodeHemiOctahedralMap, but input is in [0, 1] range instead of [-1, 1]
	vector<T, 2> t = vector<T, 2>(value.x + value.y - (T)1.0, value.x - value.y);
	return normalize(vector<T, 3>(t, (T)1.0 - abs(t.x) - abs(t.y)));
}


float BarycentricWireframe(float3 lambda, float3 lambda_ddx, float3 lambda_ddy, float thickness = 1.0) {
	float3 wireframe = smoothstep(0.0, (abs(lambda_ddx) + abs(lambda_ddy)) * thickness, lambda);
	return min(min(wireframe.x, wireframe.y), wireframe.z);
}

// Based on matplotlib colormaps by mattz https://www.shadertoy.com/view/WlfXRN (public domain).
float3 ViridisHeatMapSRGB(float t) {
	float3 c0 = float3(0.2777273272234177, 0.005407344544966578, 0.3340998053353061);
	float3 c1 = float3(0.1050930431085774, 1.404613529898575, 1.384590162594685);
	float3 c2 = float3(-0.3308618287255563, 0.214847559468213, 0.09509516302823659);
	float3 c3 = float3(-4.634230498983486, -5.799100973351585, -19.33244095627987);
	float3 c4 = float3(6.228269936347081, 14.17993336680509, 56.69055260068105);
	float3 c5 = float3(4.776384997670288, -13.74514537774601, -65.35303263337234);
	float3 c6 = float3(-5.435455855934631, 4.645852612178535, 26.3124352495832);
	t = saturate(t);
	return c0 + t * (c1 + t * (c2 + t * (c3 + t * (c4 + t * (c5 + t * c6)))));
}

float3 PlasmaHeatMapSRGB(float t) {
	float3 c0 = float3(0.05873234392399702, 0.02333670892565664, 0.5433401826748754);
	float3 c1 = float3(2.176514634195958, 0.2383834171260182, 0.7539604599784036);
	float3 c2 = float3(-2.689460476458034, -7.455851135738909, 3.110799939717086);
	float3 c3 = float3(6.130348345893603, 42.3461881477227, -28.51885465332158);
	float3 c4 = float3(-11.10743619062271, -82.66631109428045, 60.13984767418263);
	float3 c5 = float3(10.02306557647065, 71.41361770095349, -54.07218655560067);
	float3 c6 = float3(-3.658713842777788, -22.93153465461149, 18.19190778539828);
	t = saturate(t);
	return c0 + t * (c1 + t * (c2 + t * (c3 + t * (c4 + t * (c5 + t * c6)))));
}

float3 ViridisHeatMap(float t) {
	return DecodeSRGB(ViridisHeatMapSRGB(t));
}

float3 PlasmaHeatMap(float t) {
	return DecodeSRGB(PlasmaHeatMapSRGB(t));
}

// http://lolengine.net/blog/2013/07/27/rgb-to-hsv-in-glsl
float3 ConvertHSVtoRGB(float3 hsv) {
	float3 hue = abs(frac(hsv.x + float3(1.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0) - 1.0;
	return lerp(1.0, saturate(hue), hsv.y) * hsv.z;
}

float3 RandomColor(uint seed_a, uint seed_b = 0x869DBC70) {
	u32 hash = WyHash32(seed_a, seed_b);
	return ConvertHSVtoRGB(float3((hash & 0xFF) * rcp(0xFF), 0.8, 0.7));
}

compile_const float3 rec709_luminance_coefficients = float3(0.2126, 0.7152, 0.0722);

float SmoothStep(float2 coefficients, float x) {
	float t = saturate(x * coefficients.x + coefficients.y);
	return Pow2(t) * (3.0 - 2.0 * t);
}


float2 ConcentricMapping(float2 uv) {
	float2 ndc = uv * 2.0 - 1.0;
	if (all(ndc == 0.0)) return 0.0;
	
	float theta  = 0.0;
	float radius = 1.0;
	
	if (abs(ndc.x) > abs(ndc.y)) { 
		radius = ndc.x;
		theta  = (PI * 0.25) * (ndc.y / ndc.x);
	} else {
		radius = ndc.y;
		theta  = (PI * 0.5) - ((PI * 0.25) * (ndc.x / ndc.y)); 
	}
	
	return float2(cos(theta), sin(theta)) * radius;
}

float3 CosineWeightedHemisphereMapping(float2 uv) {
	float2 disk_sample = ConcentricMapping(uv);
	return float3(disk_sample, sqrt(max(1.0 - Pow2(disk_sample.x) - Pow2(disk_sample.y), 0.0)));
}

float3 SphereMapping(float2 u) {
	float cos_theta = u.x * 2.0 - 1.0;
	float sin_theta = sqrt(max(1.0 - Pow2(cos_theta), 0.0));
	float phi = u.y * TAU;
	
	return float3(sin_theta * cos(phi), sin_theta * sin(phi), cos_theta);
}

float TriangleSolidAngle(float3 p0, float3 p1, float3 p2) {
	return atan2(dot(p0, cross(p1, p2)), dot(p0, p1) + dot(p1, p2) + dot(p2, p0) + 1.0) * 2.0;
}

template<typename T>
T LoadBlueNoise(Texture2DArray<T> blue_noise, uint2 thread_id, uint frame_index) {
	return blue_noise[uint3(thread_id & 0x7Fu, frame_index & 0x1Fu)];
}


struct BoxIntersection {
	float t_min;
	float t_max;
	bool is_hit;
};

// Box is assumed to be in [0, extent] range. Intersection ray time is limited between [0, ray_t_max=inf].
BoxIntersection RayBoxIntersection(float3 ray_origin, float3 ray_direction, float3 extent, float ray_t_max = asfloat(0x7F800000)) {
	float3 inv_direction = select(ray_direction == 0.0, /*nan*/asfloat(0x7FC00000), 1.0 / ray_direction); // See @inv_direction for reference.
	
	float3 t_min = -ray_origin * inv_direction;
	float3 t_max = extent * inv_direction + t_min;
	
	float3 t0 = min(t_min, t_max);
	float3 t1 = max(t_min, t_max);
	
	BoxIntersection intersection;
	intersection.t_min = max(max(t0.x, t0.y), max(t0.z, 0.0));
	intersection.t_max = min(min(t1.x, t1.y), min(t1.z, ray_t_max));
	intersection.is_hit = (intersection.t_min < intersection.t_max);
	
	return intersection;
}


bool IsPerspectiveMatrix(float4 coefficients)  { return coefficients.w == 0.0; }
bool IsOrthographicMatrix(float4 coefficients) { return coefficients.w != 0.0; }

struct RayInfo {
	float3 origin;
	float3 direction;
};

RayInfo RayInfoFromNdc(float2 ndc, float4 clip_to_view_coef) {
	RayInfo result;
	
	if (IsPerspectiveMatrix(clip_to_view_coef)) {
		result.origin    = float3(0.0, 0.0, 0.0);
		result.direction = normalize(float3(ndc * clip_to_view_coef.xy, 1.0));
	} else {
		result.origin    = float3(ndc * clip_to_view_coef.xy, 0.0);
		result.direction = float3(0.0, 0.0, 1.0);
	}
	
	return result;
}

RayInfo RayInfoFromScreenUv(float2 uv, float4 clip_to_view_coef) {
	return RayInfoFromNdc(ScreenUvToNdc(uv), clip_to_view_coef);
}

// See BasicMath.cpp for reference on view_to_clip coefficients.
float4 TransformViewToClipSpace(float3 view_space_position, float4 view_to_clip_coef) {
	float4 result;
	result.xy = view_space_position.xy * view_to_clip_coef.xy;
	
	if (IsPerspectiveMatrix(view_to_clip_coef)) {
		result.z = view_to_clip_coef.z;
		result.w = view_space_position.z;
	} else {
		result.z = view_space_position.z * view_to_clip_coef.z + 1.0;
		result.w = 1.0;
	}
	
	return result;
}

float4 TransformViewToClipSpaceDirection(float3 view_space_direction, float4 view_to_clip_coef) {
	float4 result;
	result.xy = view_space_direction.xy * view_to_clip_coef.xy;
	
	if (IsPerspectiveMatrix(view_to_clip_coef)) {
		result.z = 0.0;
		result.w = view_space_direction.z;
	} else {
		result.z = view_space_direction.z * view_to_clip_coef.z;
		result.w = 0.0;
	}
	
	return result;
}

float3 TransformNdcToViewSpace(float2 ndc, float clip_space_depth, float4 clip_to_view_coef) {
	float3 result;
	
	if (IsPerspectiveMatrix(clip_to_view_coef)) {
		float view_space_depth = rcp(clip_space_depth * clip_to_view_coef.z);
		result = float3(ndc * clip_to_view_coef.xy * view_space_depth, view_space_depth);
	} else {
		result.xy = ndc * clip_to_view_coef.xy;
		result.z  = clip_space_depth * clip_to_view_coef.z - clip_to_view_coef.z;
	}
	
	return result;
}

float3 TransformScreenUvToViewSpace(float2 uv, float clip_space_depth, float4 clip_to_view_coef, float2 jitter_offset_ndc = 0.0) {
	return TransformNdcToViewSpace(ScreenUvToNdc(uv) - jitter_offset_ndc, clip_space_depth, clip_to_view_coef);
}


// Tom Duff, James Burgess, Per Christensen, Christophe Hery, Andrew Kensler, Max Liani, and Ryusuke Villemin.
// 2017. Building an Orthonormal Basis, Revisited. https://jcgt.org/published/0006/01/01/
float3x3 BuildOrthonormalBasis(float3 normal) {
	float sign = normal.z < 0.0 ? -1.0 : +1.0;
	
	float a = -1.0 / (sign + normal.z);
	float b = normal.x * normal.y * a;
	
	float3x3 result;
	result[0] = float3(1.0 + sign * normal.x * normal.x * a, sign * b, -sign * normal.x);
	result[1] = float3(b, sign + normal.y * normal.y * a, -normal.y);
	result[2] = normal;
	
	return result;
}

float3 QuatMul(quat q, float3 v) {
	// Rotate a vector with a quaternion. Equivalent to QuatToRotationMatrix(q) * v
	// https://fgiesen.wordpress.com/2019/02/09/rotating-a-single-vector-using-a-quaternion/
	float3 t = cross(q.xyz, v) * 2.0;
	return v + t * q.w + cross(q.xyz, t);
}

float3x3 QuatToRotationMatrix(quat q) {
	float3x3 result;
	result[0] = float3(1.0 - 2.0 * (q.y * q.y + q.z * q.z),       2.0 * (q.x * q.y - q.z * q.w),       2.0 * (q.x * q.z + q.y * q.w));
	result[1] = float3(      2.0 * (q.x * q.y + q.z * q.w), 1.0 - 2.0 * (q.x * q.x + q.z * q.z),       2.0 * (q.y * q.z - q.x * q.w));
	result[2] = float3(      2.0 * (q.x * q.z - q.y * q.w),       2.0 * (q.y * q.z + q.x * q.w), 1.0 - 2.0 * (q.x * q.x + q.y * q.y));
	return result;
}

quat AxisAxisZToQuat(float3 normal) {
	quat result;
	
	// Similar idea to "Building an Orthonormal Basis, Revisited". Instead of checking
	// if the normal is close to -Z axis, use a different transform for each hemisphere.
	if (normal.z >= 0.0) {
		// Rotate the normal in the upper hemisphere directly using half way quaternion:
		// quat(cross(normal, z), dot(normal, z)) + quat(0.0, 0.0, 0.0, 1.0)
		result = quat(normal.y, -normal.x, 0.0, 1.0 + normal.z); // 1.0 + normal.z >= 1.0
	} else {
		// In the negative hemisphere first rotate the normal to -Z axis using half way quaternion,
		// and then rotate it around X axis by 180dg:
		// quat(1.0, 0.0, 0.0, 0.0) * (quat(cross(normal, -z), dot(normal, -z)) + quat(0.0, 0.0, 0.0, 1.0))
		result = quat(1.0 - normal.z, 0.0, normal.x, normal.y); // 1.0 - normal.z > 1.0
	}
	
	// Normalization is needed because we're using half way quaternions,
	// i.e. the average between 2x rotation and the identity rotation.
	return normalize(result);
}

quat Conjugate(quat v) { return quat(-v.x, -v.y, -v.z, v.w); }

float Cross2D(float2 lh, float2 rh) { return lh.x * rh.y - lh.y * rh.x; }


#if defined(GENERATED_MESHDATA_HLSL)
float3 TransformModelToWorldSpace(float3 model_space_position, GpuTransform model_to_world) {
	return QuatMul(model_to_world.rotation, model_space_position * model_to_world.scale) + model_to_world.position;
}

float3 TransformModelToWorldSpaceDirection(float3 model_space_direction, GpuTransform model_to_world) {
	return QuatMul(model_to_world.rotation, model_space_direction * model_to_world.scale);
}

float4 TransformModelToClipSpace(float3 model_space_position, GpuTransform model_to_world, float3x4 world_to_view, float4 view_to_clip_coef) {
	float3 world_space_position = TransformModelToWorldSpace(model_space_position, model_to_world);
	float3 view_space_position  = mul(world_to_view, float4(world_space_position, 1.0));
	float4 clip_space_position  = TransformViewToClipSpace(view_space_position, view_to_clip_coef);
	
	return clip_space_position;
}

float4 TransformModelToClipSpaceDirection(float3 model_space_direction, GpuTransform model_to_world, float3x4 world_to_view, float4 view_to_clip_coef) {
	float3 world_space_direction = TransformModelToWorldSpaceDirection(model_space_direction, model_to_world);
	float3 view_space_direction  = mul((float3x3)world_to_view, world_space_direction);
	float4 clip_space_direction  = TransformViewToClipSpaceDirection(view_space_direction, view_to_clip_coef);
	
	return clip_space_direction;
}

float3 TransformWorldToModelSpace(float3 world_space_position, GpuTransform model_to_world) {
	return QuatMul(Conjugate(model_to_world.rotation), (world_space_position - model_to_world.position)) / model_to_world.scale;
}

float3 TransformWorldToModelSpaceDirection(float3 world_space_direction, GpuTransform model_to_world) {
	return QuatMul(Conjugate(model_to_world.rotation), world_space_direction) / model_to_world.scale;
}
#endif // defined(GENERATED_MESHDATA_HLSL)


bool BitArrayTestBit(StructuredBuffer<uint> mask, u32 index, u32 offset = 0) { return (mask[offset + index / 32u] & (1u << (index % 32u))) != 0; }
void BitArraySetBit(RWStructuredBuffer<uint> mask, u32 index, u32 offset = 0) { InterlockedOr(mask[offset + index / 32u], 1u << (index % 32u)); }
void BitArrayResetBit(RWStructuredBuffer<uint> mask, u32 index, u32 offset = 0) { InterlockedAnd(mask[offset + index / 32u], ~(1u << (index % 32u))); }

template<s32 component_count>
bool BitArrayTestBit(vector<uint, component_count> mask, u32 index, u32 offset = 0) { return (mask[offset + index / 32u] & (1u << (index % 32u))) != 0; }

#define GsBitArrayTestBit(gs_mask, index) ((gs_mask[index / 32u] & (1u << (index % 32u))) != 0)
#define GsBitArraySetBit(gs_mask, index) InterlockedOr(gs_mask[index / 32u], 1u << (index % 32u))
#define GsBitArrayResetBit(gs_mask, index) InterlockedAnd(gs_mask[index / 32u], ~(1u << (index % 32u)))

#endif // BASIC_HLSL
