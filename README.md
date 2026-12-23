
# Rendering Engine
Code base for rendering research and development.

![Full Scene](https://github.com/user-attachments/assets/b73ccf3b-e200-4667-980a-decf32eb6211)
> Interior scene by Evermotion.


## Geometry Rendering

### Continuous Level of Detail Generation
Continuous level of detail is represented by a hierarchy of meshlets and meshlet groups. The hierarchy is built offline using a custom pipeline ([also available as a standalone library](https://github.com/Georgy-Khachatryan/MeshDecimationTools/)) by first generating meshlets from the source geometry, then combining meshlets into meshlet groups, and finally decimating the meshlet groups. This process is repeated until a single meshlet is left or the maximum number of LODs is generated. The resulting hierarchy is transformed into a streamable representation for use at runtime.

![Meshlets, LODs, Wireframe](https://github.com/user-attachments/assets/c63e62f5-37e3-491b-abd1-f7505c47c751)

### Geometry Streaming
Continuous level of detail hierarchy is split into three chunks: persistently loaded CPU data used to locate the streamable data, variable size meshlet group metadata used to decide which meshlet pages should be streamed in, and the meshlet data pages themselves.

The set of meshlet pages necessary for rendering a view is built from the feedback written during meshlet culling. Page requests are sorted by priority and any newly requested pages are streamed in. If the fixed size page pool overflows, pages which are no longer used are streamed out in the reverse priority order.

### Meshlet Culling
Meshlet culling is done in three passes. First mesh entities are culled and expanded into meshlet groups. Meshlet groups are then culled and expanded into meshlets. Finally meshlets are culled and the result is written to memory, to be consumed either by mesh shader draws or acceleration structure builds.

Intermediate results of parallel expansions are queued into power of two bins (for example if we need to generate 12 work items, we write two commands: one with 4 items and one with 8 items). This approach improves both performance and memory usage relative to a naive implementation, and is much simpler and more robust than persistent threads culling.

### Primary View
Rasterized primary view uses two pass occlusion culling. The first pass performs LOD culling, frustum culling, and occlusion culling against the previous frame HZB while writing occluded items to memory to be retested in the subsequent pass. Visible meshlets are then rasterized and the HZB is rebuilt. The second meshlet culling pass retests occluded items against the new HZB, and any newly passing meshelts are rasterized.

Visible meshlets are drawn using mesh shaders to a visibility buffer, which is then resolved into a compact GBuffer, ready for lighting passes.

|Primary View|Debug Camera|
|--|--|
|![MeshletCullingFirstPerson](https://github.com/user-attachments/assets/0a4d1045-ba9c-410d-a51a-0080a1320245)|![MeshletCullingThirdPerson](https://github.com/user-attachments/assets/36735760-b557-488a-97be-4a3ecc9ba5ba)|
|![MeshletCullingFirstPerson](https://github.com/user-attachments/assets/a1ecd2fb-9192-41da-b060-07379286993b)|![MeshletCullingThirdPerson](https://github.com/user-attachments/assets/16fd6770-726c-481b-bf66-bc399cee4f9f)|


### Raytracing Acceleration Structures
Raytracing acceleration structures are using NvAPI clustered acceleration structures extension.

CLASes are built from meshlets as pages of meshlet data are streamed in. Since the size of acceleration structures per page is variable, the buffer used for suballocations is defragmented when meshlet pages are resized or evicted.

BLASes are built for each mesh entity every frame from prebuilt CLASes using results of a dedicated raytracing meshlet culling pass.


## Lighting

### Light Culling
Lights are culled into a set of world aligned, camera centered grids. The use of a world space data structure permits light lookups for both primary view samples and secondary RT hits.

Light culling is performed in three passes. First an AABB is computed for each light entity and culling commands are generated for each potentially overlapped cell in each cascade. Similar to the meshlet culling, these culling commands are split into power of two bins for performance. The second pass dispatches a single thread per potentially overlapped cell for each light and performs fine culling. It outputs a bitmask, which is later prefix scanned into a sorted index list, ready to be used by the lighting passes.

|Lighting Result|Culling Cell IDs|
|:--:|:--:|
|![LightCullingSetup](https://github.com/user-attachments/assets/169a5f57-21a9-4250-9fc7-10ebd51a1e06)|![LightCullingCellIDs](https://github.com/user-attachments/assets/2d061329-af4c-4923-bacc-b494651167f1)|
|Culling Cell Heatmap|Reference Tile Culling Heatmap|
|![LightCullingCellHeatmap](https://github.com/user-attachments/assets/12d715d6-a400-4e50-ba85-ffad877baea0)|![ReferenceLightCulling](https://github.com/user-attachments/assets/f03b8f66-4bf0-4423-a101-7054203d8b05)|

### Direct Lighting
Direct diffuse and specular lighting components are rendered using stochastic lighting. The screen is divided into 8x8 pixel tiles, each storing up to 64 potentially visible light indices in sorted order. During shading each pixel selects 1 light using weighted reservoir sampling, where the light weight is artificially scaled up if the light is potentially visible. Shadow trace results are used to build visible light tiles for the next frame.

|Real Time Stochastic Lighting|Reference Path Tracer|Visible Light Count Heatmap|
|--|--|--|
|![Real Time Stochastic Lighting](https://github.com/user-attachments/assets/fadd6277-317f-4367-b6f0-5575ac865a12)|![Reference Path Tracer](https://github.com/user-attachments/assets/b1f7b779-8cd2-4557-b850-b4e0d497f2f0)|![Tile Visible Light Count](https://github.com/user-attachments/assets/8db3901a-23e8-4f11-9d2c-f3c9e8e46907)|
|![Real Time Stochastic Lighting](https://github.com/user-attachments/assets/599bdb70-ad11-4f75-9cbc-2c3228697421)|![Reference Path Tracer](https://github.com/user-attachments/assets/798bcf0e-0ab2-420e-a3ee-cb89fde3bdf9)|![Tile Visible Light Count](https://github.com/user-attachments/assets/de040a2e-07f3-4b2b-a4b9-f291cb0245a7)|

### Radiance Cache for Indirect Hit Lighting
Hits from the indirect diffuse and specular lighting passes are not coherent enough to use a screen space tiled data structure for importance sampling lights. Instead, indirect lighting passes use a shared hashed radiance cache which is filled from a separate low resolution path tracing pass. Hash cells are temporally accumulated and reused across frames.

|Radiance Cache|Radiance Cache Cell IDs|
|--|--|
|![RadianceCache](https://github.com/user-attachments/assets/19f32c96-c7a1-4507-9220-9061fa9ace1b)|![RadianceCacheCellIDs](https://github.com/user-attachments/assets/ccc00d3c-04cc-4f27-b914-7d924b989d6c)|

### Indirect Diffuse Lighting
Indirect diffuse lighting is rendered by importance sampling the incoming radiance with a fallback to cosine lobe sampling for disocclusions.

An estimate of the incoming radiance is stored in a spatial hash table, similar to the radiance cache. Each hash cell stores a small octahedral unwrap of the radiance, temporally accumulated over multiple frames. During sampling this unwrap is used as a probability quad tree to send rays towards directions with higher relative radiance. Since octahedral mapping is non uniform, an additional precomputed term is applied to the PDF to compensate for the distortion.

![RayGuidingAtlas](https://github.com/user-attachments/assets/5af252a3-ed5d-4248-8669-04fb15a214a3)

This ray guiding scheme allows for high quality indirect diffuse sampling even in complex cases where lighting is coming from a small number of directions.

|Ray Guiding|Cosine Lobe Sampling|Reference Path Tracer|
|--|--|--|
|![RayGuiding0](https://github.com/user-attachments/assets/a7cbd797-b44c-4505-8b5c-39240f301c7c)|![CosineLobeSampling0](https://github.com/user-attachments/assets/8ff5c9cc-652f-4ccd-aadb-bec487a98e54)|![RefRayGuiding0](https://github.com/user-attachments/assets/e38d10dc-0017-479e-9ec4-24c2b7159ffc)|
|![RayGuiding1](https://github.com/user-attachments/assets/9ac97dd9-5521-43ea-a63d-2cfcca752592)|![CosineLobeSampling1](https://github.com/user-attachments/assets/31e88efa-79f5-47bb-9e56-c8134e638a9d)|![RefRayGuiding1](https://github.com/user-attachments/assets/c4343b34-594e-4e89-8f14-41284a449601)|
|![RayGuiding2](https://github.com/user-attachments/assets/c678056b-d353-498e-b4a4-8462c994d12e)|![CosineLobeSampling2](https://github.com/user-attachments/assets/1e038ff7-eb9d-44d3-807e-1f2b6af914c9)|![RefRayGuiding2](https://github.com/user-attachments/assets/e727e775-aac8-4e30-8554-025c756cef34)|
> In the examples radiance cache and reference path tracer are limited to 1 bounce to highlight the difference in sampling quality.

### Indirect Specular Lighting
Indirect specular lighting is rendered by importance sampling Trowbridge Reitz VNDF. Indirect specular hits are lit using hashed radiance cache. To suppress caustic paths, hit roughness is clamped to a fixed minimum roughness when updating the cache.

|Real Time Indirect Specular|Reference Path Tracer|
|--|--|
|![RealTimeIndirectSpecular](https://github.com/user-attachments/assets/e33015ec-f464-4f5d-a69b-aade16b497ee)|![ReferencePathTracer](https://github.com/user-attachments/assets/732d7660-c8e4-42ba-91b6-87ccb16c9100)|

### BRDF
Both conductor and dielectric BRDFs are using Trowbridge Reitz NDF (GGX), Schlick Fresnel term, and height correlated Smith visibility. Dielectric BRDF also has a Lambert diffuse term. Both BRDFs are using Turquin energy compensation LUTs to prevent energy loss at high roughness.

|Real Time With Energy Compensation|Reference Path Tracer With Energy Compensation|
|:--:|:--:|
|![RealTimeEnergyPreserving](https://github.com/user-attachments/assets/35c54c90-7c26-47f9-a909-fce8c94afc91)|![ReferencePathTracerEnergyPreserving](https://github.com/user-attachments/assets/093de652-703c-404f-bc35-b8328e13b756)|
|Real Time Without Energy Compensation|Reference Path Tracer Without Energy Compensation|
|![RealTimeDefault](https://github.com/user-attachments/assets/99a00749-b794-4cc3-bfbb-e250f7563c53)|![ReferencePathTrTimeDefault](https://github.com/user-attachments/assets/8add9304-2e47-4169-a28d-ab5f6fb5120e)|

### Lighting Denoiser
Direct and indirect lighting components are denoised together using a simple spatio-temporal variance guided denoiser. 

Temporal pass accumulates radiance over 32 frames (the length of the blue noise sequence used during sampling). Radiance history is reprojected using Catmull-Rom filter to improve sharpness where possible, rejected on disocclusions, and clamped to the current frame neighborhood.

Spatial pass runs a separable bilateral filter with a variable radius based on the number of accumulated frames. Luminance variance is used as one of the guide buffers, which allows the filter to denoise both undersampled regions (for example wide penumbras) and preserve sharp details (for example contact shadows).


## Volumetrics

### Volumetric Scene Representation
Volumetric clouds are represented by a 3D density volume texture, which is sparsely composited at runtime from individual cloud volumes. This is done using a technique similar to the light culling.

Composited cloud volume is too low resolution (512x512x64) to represent high frequency details, so during density sampling it is eroded with a 3D detail noise texture.

Volumetric fog uses a simple exponential falloff to define density as a function of height.

|Clouds|Cloud Entities|
|--|--|
|![Clouds](https://github.com/user-attachments/assets/f089382d-4df4-466e-8550-e2891a8894e4)|![CloudEntities](https://github.com/user-attachments/assets/c04fd4d3-024d-4486-96df-579486e14412)|
> Cloud detail noise is based on "Nubis Cubed: Methods (and madness) to model and render immersive real-time voxel-based clouds."

### Volumetric Clouds Acceleration Structure
Cloud density volume is often sparse, so its traversal can be accelerated by skipping empty space. This is done using a bitmask with 32x32x4 bricks, each 4x4x4 bits. This data structure can be efficiently traversed using a hierarchical DDA like algorithm, by skipping either full bricks, octants, or single voxels.

|Cloud Bitmask|Cloud Raymarch Heat Map|
|--|--|
|![CloudBitmask](https://github.com/user-attachments/assets/a1509ea0-ca02-44d6-8363-6b236af896b2)|![CloudRaymarchHeatMap](https://github.com/user-attachments/assets/99b441af-8111-4faa-951d-db6fd91034a4)|

### Real Time Pathtraced Multiple Scattering
While per pixel path traced multiple scattering is too expensive and noisy for real time use, the same path tracing algorithm can be evaluated sparsely in a low resolution 3D volume in real time.

Volumetric multiple scattering and indirect lighting is sparsely path traced in a radiance transfer volume. It is assumed that the first scattering event is isotropic to make the volume view independent. Subsequent scattering events use the correct phase function to minimize bias. The maximum path length is limited to 4, with the last scattering event terminating into the previous frame volume, which allows accumulating an infinite number of scattering orders. Intersections with opaque geometry are not accounted for, which results in missing energy from the ground lighting.

|Cloud Radiance Transfer Volume|Fog Radiance Transfer Volume|
|:--:|:--:|
|![CloudRadianceTransferVolume](https://github.com/user-attachments/assets/9411c5ac-9296-4995-a2cc-8429248ad0a8)|![FogRadianceTransferVolume](https://github.com/user-attachments/assets/4bc8d788-6be4-437f-9ea2-84de6a9f61f5)|
|Real Time Clouds|Reference Path Tracer|
|![RealTimeClouds](https://github.com/user-attachments/assets/ecfda5d5-8734-4be6-a138-ac4022669f87)|![ReferencePathTracerClouds](https://github.com/user-attachments/assets/ed27502c-a237-46a0-8c22-6eb84a9ef79d)|
|![RealTimeCloudLightingComponents](https://github.com/user-attachments/assets/134d8bd2-2d51-4de2-a0f3-b67bebf40f74)|![ReferencePathTracerCloudLightingComponents](https://github.com/user-attachments/assets/e8d24e00-053f-4d6c-a24a-d8bca834194a)|

### Cloud Shadows
Cloud shadows in the volumetric raymarch are handled by a short trace through the density volume followed with a lookup into a precomputed optical depth volume. This approach preserves contact shadow details while limiting the worst case number of steps necessary to resolve long range shadows.

Other passes use a prefiltered low resolution cloud shadow map storing min/max cloud depth and an estimate of the optical depth. This bypasses expensive 3D texture lookups completely, while retaining most of the visual detail.

|Real Time Cloud Shadows|Reference Path Tracer|
|--|--|
|![RealTimeCloudShadows](https://github.com/user-attachments/assets/6b5e48ec-fbb6-4ea3-b9ee-f5d5ace2e98b)|![ReferencePathTracerCloudShadows](https://github.com/user-attachments/assets/b583753f-bc3e-4704-9917-4bec2ce06e5d)|


## Post Processing

### Automatic Exposure
Automatic exposure is computed using a standard histogram method. Each thread group builds a luminance histogram in group shared memory, then writes it to memory. The last finishing thread group is responsible for computing the final exposure from the histogram.

### Tone Mapping
Tone mapping is done using GT7 tone mapper for both SDR and HDR outputs. SDR is presented using Rec709 primaries and SRGB encoding, while HDR uses Rec709 primaries and linear encoding (scRGB). In both cases the working color space is Rec709, but Rec2020 can be implemented in the future.


## Reference Path Tracer
Reference path tracer is used to validate newly implemented features and make sure all sources of bias in the real time lighting are well understood and accounted for. The path tracer itself is verified against Cycles.

|Reference Path Tracer|Cycles|
|--|--|
|![CornellBoxPT](https://github.com/user-attachments/assets/eae7dff9-6488-4b31-b289-7b4c9d42a8e1)|![CornellBoxCycles](https://github.com/user-attachments/assets/b3b33988-b789-4479-8460-999094104164)|

Reference path tracer is implemented as a megakernel with shader execution reordering between bounces. This architecture makes it trivial to experiment with the code and add features while maintaining interactive performance.


## Textures and Materials

### Texture Importing
Textures can be imported either from DDS files or regular image files. In the latter case MIP levels are generated, and the result is BC compressed with the chosen settings. The result is written to disk with a layout used for texture streaming.

### Texture Streaming
Similar to mesh assets, texture assets are split into multiple parts: persistently loaded CPU data containing texture layout and a reference to the streaming file, and the GPU runtime data that can be sparsely loaded by the texture streaming system.

All texture assets are allocated as tiled resources and are streamed at a MIP level granularity. Texture streaming system maintains a fixed pool of pages shared across all potentially visible textures.

The required set of MIP levels is built from the feedback written during meshlet culling (meshlets have enough information to accurately estimate texel to pixel ratio). Every frame all requested subresources are sorted by priority, any newly requested MIP levels are mapped and read from disk. If the fixed texture streaming budget is exceeded, some unused or lower priority subresources are evicted to make space for the new data.

### Materials
Material assets are very simplistic, featuring the minimum set of PBR parameters needed to evaluate and sample BRDFs (albedo, normal, roughness, metalness).

In the visibility buffer resolve pass materials use analytical texture coordinate derivatives together with `SampleGrad` to sample correct MIP levels. In raytracing passes textures are sampled using a fixed MIP level, but other techniques could be used to reduce texture bandwidth, under the assumption that only coherent hits require high resolution textures.


## Misc

### Single Pass HZB
Occlusion culling HZB is built using a single pass parallel reduction:
- Depth buffer is upsampled in registers to the next power of two.
- The first two MIP levels are dropped, since occlusion culling doesn't require high resolution MIPs.
- The next 6 levels are computed inside the thread group (using 2 wave downsamples generating 3 levels each, with an intermediate group shared write).
- The last finishing thread group is responsible for generating the final 6 MIP levels using the same approach.

### Debug Geometry
The CPU and GPU debug geometry system provides a way to render parametric primitive (spheres, boxes, cylinders, and tori) and composite shapes using an immediate mode interface. It can be used to implement viewport 3D UI like transform gizmos, visualize spatial data, and debug geometric algorithms.

### Blue Noise
All lighting passes require a source of noise for Monte Carlo integration. To reduce the variance after temporal and spatial filtering, we use a 128x128x32 precomputed blue noise ([FastNoise](https://github.com/electronicarts/fastnoise)).

![WhiteNoiseVsBlueNoise](https://github.com/user-attachments/assets/a2205990-442d-4a3d-9ab2-b15db3000e29)


## Building
Run `DownloadSDKs.bat` to download D3D12 SDK, DXC, WinPixRuntime, XeSS, and DLSS. Open `Engine.sln`, set the `Engine` project as the startup project, compile and run.


## Licenses
See `LICENSE.md`, `THIRD_PARTY_LICENSES.md`, and the licenses downloaded by `DownloadSDKs.bat` in their respective directories under `SDK/`.


