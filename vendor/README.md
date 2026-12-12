# Third-party libraries

This directory contains third-party libraries bundled directly with VGLX.
Each subdirectory holds one dependency at a pinned version. Entries below are
listed alphabetically and must match their respective folder names.


## glad

- Upstream: https://github.com/Dav1dde/glad
- Version: 0.1.36
- License: MIT

Files generated from upstream web instance:

- `glad/glad.h`
- `KHR/khrplatform.h`
- `glad.c`
- `LICENSE.txt`


## glfw

- Upstream: https://github.com/glfw/glfw
- Version: 3.5.0
- License: zlib/libpng


## glslang

- Upstream: https://github.com/KhronosGroup/glslang
- Revision: `5ed4003a18a10a9d1bd7e43aaf1664499abffa83`
- License: glslang (see `glslang/LICENSE.txt`)

Runtime GLSL-to-SPIR-V compiler, built only for the experimental Vulkan backend.
The compiler and default resource limits are linked statically. HLSL, SPIRV-Tools
optimizer support, standalone tools, tests, and upstream installation rules are
disabled. No installed shader compiler, Python, or additional compiler dependency
is required for this configuration.

Upstream sources and licenses are retained without code changes. CI infrastructure,
upstream ignore files, and the large test suites are omitted.


## imgui

- Upstream: https://github.com/ocornut/imgui
- Version: 1.92.1
- License: MIT


## misc

Collection of single-file libraries used in VGLX components.

- `cgltf.hpp`
  * Upstream: https://github.com/jkuhlmann/cgltf
  * Version: 1.15
  * License: MIT

- `stb_image.hpp`
  * Upstream: https://github.com/nothings/stb
  * Version: 2.30
  * License: Public Domain or MIT

- `tiny_obj_loader.hpp`
  * Upstream: https://github.com/tinyobjloader/tinyobjloader
  * Version: 2.0.0
  * License: MIT


## spirv-reflect

- Upstream: https://github.com/KhronosGroup/SPIRV-Reflect
- Version: `vulkan-sdk-1.4.357.0`
- License: Apache-2.0 (`LICENSE`), MIT for the bundled SPIR-V header (`include/LICENSE`)

The Vulkan backend links the `spirv-reflect` static library to read vertex inputs
from compiled SPIR-V. The two library source files and their required `spirv.h`
are vendored.


## vma

- Upstream: https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator
- Version: 3.4.0
- License: MIT

Single-header Vulkan memory allocator. Only `include/vk_mem_alloc.h` is
vendored. Used only by the experimental Vulkan backend.


## volk

- Upstream: https://github.com/zeux/volk
- Version: 1.4.350
- License: MIT

Meta-loader that loads the Vulkan loader at runtime. Used only by the
experimental Vulkan backend, where it replaces linking against the
Vulkan SDK.


## vulkan-headers

- Upstream: https://github.com/KhronosGroup/Vulkan-Headers
- Version: v1.4.350
- License: Apache-2.0 / MIT

Only the C headers under `include/` are vendored. The C++ bindings and the
registry are omitted. Used only by the experimental Vulkan backend.


## vulkan-utility-libraries

- Upstream: https://github.com/KhronosGroup/Vulkan-Utility-Libraries
- Version: v1.4.350
- License: Apache-2.0

Only `include/vulkan/vk_enum_string_helper.h` is vendored, along with the
upstream `LICENSE.md`. Converts Vulkan enum values to strings. Used only by
the experimental Vulkan backend and pinned to match the vendored Vulkan headers.
