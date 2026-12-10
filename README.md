# Zest

## A Lightweight Single-Header Rendering Library

Zest is a minimal, zero-bloat rendering library written in c that tames modern GPU APIs. 

### Features

- **Minimal Setup**: drop `zest.h` and a platform layer (`zest_vulkan.h`, `zest_dx12.h` or `zest_metal.h`) into your project and go
- **Cross-platform**: Windows (Vulkan or D3D12), Linux (Vulkan) and macOS (Metal, or Vulkan through MoltenVK)
- **Frame graph compiler**: declare passes and resources; Zest handles barriers, semaphores, pass culling, async queue scheduling, and transient memory automatically
- **Immediate command buffers**: For easy one off tasks like uploading data to the gpu or running a compute shader.
- **Bindless descriptors**: one global descriptor layout, resources indexed by handle
- **Dynamic rendering**: Vulkan 1.3 dynamic render passes, no baked render pass objects (legacy renderpass fallback for older cards).
- **TLSF memory allocator**: Internal low-fragmentation allocator for both CPU and GPU memory to keep memory usage neat and tidy.
- **Multi-window support**: one device, multiple contexts (swapchains)
- **Headless contexts**: For just running compute shaders only.
- **Simple profiling**: Can output to a debug overlay or a ImGui implementation
- **Shader Hot Reloading**: Flag shaders so that modifications are monitored and hot reloaded automatically
- **Slang implementation**: Optionally compile slang shaders

### Who is this for?

I wrote this renderer because I wanted something simple and straightforward that I could use for all my current and future projects. 

Zest is for developers who understand rendering pipelines and shaders but don't want to wrangle thousands of lines of verbose modern Rendering API (like Vulkan) boilerplate. If you want a minimal-dependency layer that stays out of your way while handling the tedious parts of modern GPU programming, Zest is a good fit.

You should be comfortable with concepts like vertex buffers, pipelines and render passes. Zest doesn't abstract these away it makes them manageable. 

### Current Requirements

| Requirement | Vulkan | D3D12 | Metal |
|-------------|--------|-------|-------|
| Platforms | Windows, Linux, macOS (MoltenVK) | Windows | macOS, tested on Apple silicon only |
| API / OS | Vulkan 1.2 | Feature level 12_0 | macOS 15 |
| GPU Features | Bindless descriptors, timeline semaphores, synchronization 2, dynamic rendering (falls back to legacy render passes if the GPU doesn't support it) | Resource Binding Tier 3, Enhanced Barriers, `InvertedViewportHeightFlipsYSupported` | Metal 3 GPU family, argument buffers tier 2 |
| Shaders | GLSL, SPIR-V or Slang | HLSL or DXIL (shader model 6.0+), or Slang | GLSL, SPIR-V or Slang (converted to MSL by SPIRV-Cross), or MSL |
| SDKs | Vulkan SDK, or your distribution's Vulkan packages on Linux | Agility SDK and DXC, downloaded on the first configure | SPIRV-Cross and shaderc, from the Vulkan SDK or Homebrew |

All backends:

| Requirement | Minimum |
|-------------|---------|
| C Standard | C11 (also compiles as C++). On Metal the implementation file compiles as Objective-C or Objective-C++ without ARC |
| CMake | 3.24+ with Vulkan (FindVulkan's shaderc component). 3.14+ for D3D12 only, Metal only, or Vulkan with `ZEST_ENABLE_SHADERC=OFF`, raised to 3.19.2 on Apple silicon (the first CMake that runs natively there) and to your Visual Studio generator's minimum (3.21 for VS 2022, 4.2 for VS 2026) |

Supported windowing libraries in the API (But it's easy to add anything else you want): **GLFW** and **SDL2**

### Screenshots

| | |
|:---:|:---:|
| ![PBR Forward](docs/screenshots/pbr-forward.png) | ![Shadow Mapping](docs/screenshots/shadow-mapping.png) |
| PBR Forward Rendering | Shadow Mapping |
| ![Particle Effects](docs/screenshots/render-targets.png) | ![Deferred Rendering](docs/screenshots/dear-imgui.png) |
| Down/Upsample Bloom | Dear Imgui Implementation |

## Getting Started

### Integration

Start a new project quickly with the [zest-template](https://github.com/peterigz/zest-template) starter repository (SDL2 + Dear ImGui, with CMake, `.bat`, and `.sh` builds), or add `Zest` as a submodule / drop `zest.h` and your chosen backend (`zest_vulkan.h`, `zest_dx12.h`, or `zest_metal.h`) directly into your project.

In **exactly one** source file, define the implementation macros before including:

```cpp
#define ZEST_IMPLEMENTATION
#define ZEST_VULKAN_IMPLEMENTATION
#include <zest.h>
```

### Companion Repositories

- **[zest-template](https://github.com/peterigz/zest-template)** — Ready-to-start blank project template (Zest + Dear ImGui + SDL2, with CMake, `build.bat`, and `build.sh`)
- **[zest-examples](https://github.com/peterigz/zest-examples)** — Full example projects (PBR, shadow maps, compute, particles, ImGui, fonts), assets, and optional utilities (`zest_utilities.h`, `impl_timelinefx`)

### Building the Library and Tests

```bash
# Configure
cmake -B build

# Build (tests require Debug on Windows)
cmake --build build --config Debug

# Run tests from the repository root
./build/tests/Debug/zest-tests --platform all   # Windows
./build/tests/zest-tests --platform all         # Linux / macOS
```

Optional CMake flags:

| Flag | Description |
|------|-------------|
| `-DZEST_ENABLE_SLANG=ON` | Enable the Slang shader compiler (requires `VULKAN_SDK` env var) |
| `-DZEST_ENABLE_D3D12=OFF` | Build without the D3D12 backend. It's on by default on Windows, and the first configure downloads the Agility SDK and DXC packages |
| `-DZEST_ENABLE_VULKAN=OFF` | Build without the Vulkan backend. By default (`AUTO`) it's built whenever CMake finds the Vulkan SDK, or on Linux your distribution's Vulkan packages, and `ON` makes a missing SDK an error. Without it Windows builds D3D12 only and macOS Metal only |
| `-DZEST_ENABLE_METAL=OFF` | Build without the Metal backend. It's on by default on Apple, and needs shaderc and SPIRV-Cross from the Vulkan SDK or Homebrew (`brew install shaderc spirv-cross`) |
| `-DZEST_ENABLE_SHADERC=OFF` | Build without shaderc. The Vulkan and Metal backends then compile no GLSL at runtime, and load precompiled SPIR-V or Slang instead. Zest's own shaders are embedded, so they never need shaderc, and Metal needs only SPIRV-Cross |

### Frame Graph Example

The frame graph is the core of Zest. You declare what you want to happen, and the compiler figures out how to execute it efficiently:

```c
zest_BeginFrameGraph(context, "Simple example", 0);

    // Import the swapchain as a resource the graph can write to
    zest_ImportSwapchainResource();

    // Declare a render pass
    zest_BeginRenderPass("main");
        zest_ConnectSwapChainOutput();
        zest_SetPassTask(my_render_callback, user_data);
    zest_EndPass();

zest_EndFrameGraph();
```

The compiler automatically inserts barriers, manages image layout transitions, handles semaphore signaling between passes, and culls unused passes. Frame graphs can be cached with `zest_InitialiseCacheKey()` to avoid recompilation when the graph structure doesn't change.

### Multi-Pass Example

```c
if (zest_BeginFrameGraph(app->context, "PBR Forward Renderer", &cache_key)) {
	zest_resource_node mesh_layer_resource = zest_AddTransientLayerResource("Mesh Layer", mesh_layer, false);
	zest_resource_node skybox_layer_resource = zest_AddTransientLayerResource("Sky Box Layer", skybox_layer, false);
	zest_resource_node depth_buffer = zest_AddTransientImageResource("Depth Buffer", &depth_info);
	zest_ImportSwapchainResource();
	zest_resource_group group = zest_CreateResourceGroup();
	zest_AddSwapchainToGroup(group);
	zest_AddResourceToGroup(group, depth_buffer);

	//-------------------------Transfer Pass------------------------------------------------
	//Upload instanced mesh data (mesh geometry already uploaded outside the frame graph)
	zest_BeginTransferPass("Upload Mesh Data"); {
		zest_ConnectOutput(mesh_layer_resource);
		zest_ConnectOutput(skybox_layer_resource);
		zest_SetPassTask(UploadMeshData, app);
		zest_EndPass();
	}

	//-------------------------Skybox Pass--------------------------------------------------
	//Render skybox first 
	zest_BeginRenderPass("Skybox Pass"); {
		zest_ConnectInput(skybox_layer_resource);
		zest_ConnectOutputGroup(group);
		zest_SetPassTask(zest_DrawInstanceMeshLayer, skybox_layer);
		zest_EndPass();
	}

	//-------------------------PBR Mesh Pass------------------------------------------------
	//Render PBR objects over skybox
	zest_BeginRenderPass("Instance Mesh Pass"); {
		zest_ConnectInput(mesh_layer_resource);
		zest_ConnectOutputGroup(group);
		zest_SetPassTask(zest_DrawInstanceMeshLayer, mesh_layer);
		zest_EndPass();
	}

	//-------------------------ImGui Pass---------------------------------------------------
	zest_pass_node imgui_pass = zest_imgui_BeginPass(&app->imgui, app->imgui.main_viewport); {
		if (imgui_pass) {
			zest_ConnectOutputGroup(group);
		} else {
			zest_BeginRenderPass("Draw Nothing");
			zest_ConnectOutputGroup(group);
			zest_SetPassTask(zest_EmptyRenderPass, 0);
		}
		zest_EndPass();
	}

	frame_graph = zest_EndFrameGraph();
}
```

Transient resources are automatically allocated, aliased where possible, and freed at the end of the frame.

In your pass task callback you might have something like:

```c
void RecordComputeSprites(zest_command_list command_list, void *user_data) {
	//Grab the app object from the user_data that we set in the frame graph when adding this function callback 
	ComputeExample *app = (ComputeExample*)user_data;
	//Get the pipeline from the template that we created. This will compile and cache the pipeline if it hasn't
	//been already. Otherwise it will just fetch the cached pipeline.
	zest_pipeline pipeline = zest_GetPipeline(app->particle_pipeline, command_list);
	//Bind the pipeline 
	zest_cmd_BindPipeline(command_list, pipeline);
	//The shader needs to know the indexes into the descriptor array for the textures so we use push constants to
	//do so. You could also use a uniform buffer if you wanted.
	ParticlePushConsts push;
	push.particle_index = app->particle_image_index;
	push.gradient_index = app->gradient_image_index;
	push.sampler_index = app->sampler_index;
	//Send the push constant
	zest_cmd_SendPushConstants(command_list, &push, sizeof(ParticlePushConsts));
	//Set the viewport with this helper function. Pipelines are created with dynamic viewports by default so you
	//must always set the view port for each draw call.
	zest_cmd_SetScreenSizedViewport(command_list, 0.f, 1.f);
	//Bind the vertex buffer with the particle buffer containing the location of all the point sprite particles
	zest_cmd_BindVertexBuffer(command_list, 0, 1, app->particle_buffer);
	//Draw the point sprites
	zest_cmd_Draw(command_list, PARTICLE_COUNT, 1, 0, 0);
}
```

## Current to do

- There's a few more examples/tests I'd like to write to test more functionality.
- Multithreaded command buffer recording.
- General bug fixes as I go.

## Project Structure

```
zest.h                  Main API
zest_vulkan.h           Vulkan backend
zest_dx12.h             DirectX 12 backend (Windows)
zest_metal.h            Metal backend (macOS)
zest.cpp                Static library wrapper
builtin_shaders/        Sources for Zest's embedded built-in shaders
cmake/                  Reusable CMake modules (Vulkan, D3D12, Metal, Slang, SDL2)
implementations/
  impl_imgui.cpp/h      Dear ImGui integration (bring your own Dear ImGui docking 1.92+)
  impl_slang.hpp        Slang shader compiler integration (bring your own Slang SDK)
tests/                  Self-contained test suite and C11 / Objective-C compile checks
docs/                   Documentation site sources
```

### Optional Implementations

Files under `implementations/` are optional and require you to provide their third-party libraries:

- **`implementations/impl_imgui.{h,cpp}`** — Requires [Dear ImGui](https://github.com/ocornut/imgui) (`docking` branch, v1.92+) on your include path and `#define ImDrawIdx unsigned int` in your `imconfig.h` (Zest binds 32-bit index buffers). See [zest-template](https://github.com/peterigz/zest-template) for a minimal working setup.
- **`implementations/impl_slang.hpp`** — Requires the [Slang](https://shader-slang.com/) headers and runtime libraries (included in the Vulkan SDK or via Homebrew). Enable with `-DZEST_ENABLE_SLANG=ON`.

### Examples

All full examples (PBR forward/deferred, cascaded shadows, GPU instancing, indirect draw, compute, MSDF fonts, bloom, TimelineFX particles, Space Invaders demo) live in **[zest-examples](https://github.com/peterigz/zest-examples)** so that adding `Zest` as a submodule pulls no example assets or third-party dependencies.

Credit to Sascha Willems for several of the rendering examples re-implemented in Zest.

## Architecture Overview

```
Application
    │
    ▼
┌───────────┐      ┌────────────┐     ┌────────────┐
│  Device   │ ---> │ Context A  │     │ Context B  │
│           │      │ (Window 1) │     │ (Window 2) │
│ Shaders   │      │            │     │            │
│ Pipelines │      │ FrameGraph │     │ FrameGraph │
│ Bindless  │      │ Swapchain  │     │ Swapshain  │
│ Resources │      └────────────┘     └────────────┘
└───────────┘
```

**Device** -- One per application. Owns the Vulkan instance, GPU resources, shader library, pipeline templates, and the global bindless descriptor set.

**Context** -- One per window/swapchain. Manages frame resources, compiles and executes the frame graph.

## Links

There's an initial first draft of documentation here but it still needs a lot of work: **[peterigz.github.io/zest](https://peterigz.github.io/zest/)**

## License

MIT License. See [LICENSE](LICENSE) for details.
