# City Evolution Benchmark — Cinematic Hybrid 0.6 Alpha

Current development: Windows-first cinematic benchmark using native Direct3D 7–11
(experimental fixed-function DX7/8), and Godot for Direct3D 12, OpenGL and Vulkan.

**[Current build guide and renderer profiles](cinematic/README.md)** ·
**[Windows build and diagnostics](https://github.com/Levan7/city-evolution-benchmark/actions/workflows/cinematic-hybrid.yml)**

Four original cinematic scenes, a separate floating-cubes feature test, CPU
simulation, per-frame pacing, hardware telemetry and HTML/JSON/CSV reports.
Hardware verification on real GPUs remains necessary. Do not compare scores across
different API profiles or versions as equivalent rendering workloads.

---

# City Evolution Benchmark — 0.5 Cinematic Hybrid Alpha

Development branch: [cinematic suite documentation](cinematic/README.md) · [Windows CI builds](https://github.com/Levan7/city-evolution-benchmark/actions/workflows/cinematic-hybrid.yml)

Godot 4.8 provides native Direct3D 12, Vulkan and OpenGL; the native custom engine
provides Direct3D 9, 10 and 11. All use shared original City Evolution scene geometry
and camera paths across three cinematic environments and three presets. The renderer
profiles remain different; compare identical API/profile/build settings across Windows
and Wine. This is not a verified hardware release. Main retains the previous build.

---

# City Evolution Benchmark — 0.1.0 Alpha

A separate, deterministic graphics benchmark derived from **City Evolution 3D Preview 41 / Alpha 11.1** (source commit b7f9808214317e43a28c8f7a3ad229b4f36ee595). It does not replace or modify the game or its saves.

## Native rendering design

The application submits a shared mesh, camera, draw list and shader workload to six separately implemented graphics APIs. SDL2 only creates the window and receives input; it is not a graphics abstraction or renderer. Godot is used offline to export the original City Evolution models, not at benchmark runtime.

| API | Native calls in this source | Windows | Linux | Local verification |
| --- | --- | --- | --- | --- |
| Direct3D 9 | Direct3DCreate9, IDirect3DDevice9, shader model 3.0 | Yes | Via Wine runtime only | Source only, uncompiled |
| Direct3D 10 | D3D10CreateDeviceAndSwapChain, ID3D10Device, SM 4.0 | Yes | Via Wine runtime only | Source only, uncompiled |
| Direct3D 11 | D3D11CreateDeviceAndSwapChain, ID3D11DeviceContext, FL 11_0 | Yes | Via Wine runtime only | Source only, uncompiled |
| Direct3D 12 | D3D12CreateDevice, command list, PSO, fences | Yes | Via Wine runtime only | Source only, uncompiled |
| OpenGL 3.3+ | GL context and direct glDrawElements | Yes | Yes | Linux software context and all scenes checked |
| Vulkan 1.0+ | vkCreateInstance, vkCreateDevice, vkCmdDrawIndexed | Yes | Yes | Source only, uncompiled |

The program does not bundle DXVK, WineD3D, VKD3D, ANGLE, Zink or any API translation implementation. Running the native Windows D3D executable **under Wine** necessarily exercises the chosen Wine implementation (for example DXVK or VKD3D). This is precisely the comparison the benchmark is designed to enable. Linux has native OpenGL/Vulkan executables, not Microsoft native Direct3D drivers. Driver internals, wrappers injected by the user and compositing remain external to this program.

Only OpenGL was compiled and rendered in the development environment (Mesa llvmpipe, not a physical GPU). The Direct3D and Vulkan source backends are initial implementations, not verified working executables. Windows SDK, Vulkan headers/shader compiler and physical GPU access were not available here. The provided CI workflow is intended to build both platforms and exercise GL/Vulkan under software rendering; CI has **not** run. Do not publish or label the five unverified paths as production-ready.

## Workload

* Riverfront: daylight camera flight over the original City Evolution buildings, bridges and water.
* Alpine Crossing: smooth terrain, conifers, ski lodges, castles and snow.
* City Lights: dusk flight with illuminated windows, moving road traffic and animated water.
* The same 68 City Evolution mesh exports, deterministic parcel layout, normals, RGB pigments and animation equations on each API. All world geometry is submitted each frame in a fixed list, including geometry outside the camera view. This intentionally measures draw submission and geometry processing rather than the full simulation's culling behavior.
* Standard: 1,935,560 vertices; 832,227 triangles; 1,030 indexed draws per frame.
* Low: 759,828 vertices; 333,886 triangles; 437 indexed draws per frame.
* 24-bit depth where available, one sample/pixel, no MSAA, no resolution scaling, no software/WARP fallback or alternate graphics API. Explicit fixed resolution. The shaders use common baseline lighting/fog, snow and wave/vehicle animation, **not** the full Godot game shader, shadows, simulation, particles, texture system, or advanced modern API-specific effects. Original geometry is retained, terrain and benchmark district layout are newly authored.

Each scene consists of 5 seconds warm-up and 20 seconds measurement (75 seconds total, excluding initial loading and final queue drains). Camera and animation follow elapsed scene time. Frame times include application submission, presentation and outstanding queue drain. This is not isolated GPU execution time. Draw calls/triangles may be clipped by the GPU; counts mean submitted workload.

The score is 100 times the geometric mean of the three scene FPS values. Example: 60 FPS in all three equals 6,000 points. Frame-time JSON includes every sample, average FPS, median, 95th/99th percentile, and 1% low defined as the reciprocal of the mean of the slowest 1% of frame times. A point score is only available for default timing, detected non-software renderer, and unsynchronized presentation mode. Driver/compositor/refresh-rate overrides can still cap presentation, so verify actual behavior and monitor the active GPU. The alpha score is preliminary; don't compare different versions, profiles, resolutions or timing settings. Compare identical physical adapter, driver/OS and power settings; custom timings and software smoke tests produce no score.

## Launch

The supplied Linux **GL-only** package is immediately runnable on Linux x86_64 with a graphical environment and system SDL2 runtime:

```bash
./Run-Benchmark.sh
./cebenchmark --api gl --profile low --resolution 1280x720 --label "Native Linux" --output gl-linux.json
./cebenchmark --help
```

Fedora: install the SDL2 compatibility/runtime package if the loader reports SDL2 is missing (on modern Fedora this may be called sdl2-compat). Debian/Ubuntu: install the SDL2 runtime if absent (e.g. libsdl2-2.0-0 or its current distro equivalent). A modern glibc/libstdc++ is required by the packaged executable. Build from the source on older distributions. No Linux AppImage is promised for this initial alpha.

### Full Linux OpenGL + Vulkan build

Install a C++17 compiler, CMake, SDL2 development headers, Vulkan development headers/loader, glslang (glslangValidator) and your GPU's graphics driver. Example Debian/Ubuntu:

```bash
sudo apt install build-essential cmake libsdl2-dev libvulkan-dev glslang-tools
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/cebenchmark --api vulkan --assets build/assets --profile low --resolution 1280x720 --label "Native Linux Vulkan" --output vk-linux.json
```

The CMake build compiles Vulkan GLSL to SPIR-V. A repository checkout reconstructs the exact original model from lossless compressed chunks and verifies SHA-256 before building. Running with Vulkan requires its own shader assets; pass the built assets directory as shown. For GL-only on a system lacking Vulkan development files, configure with `-DCE_ENABLE_VULKAN=OFF`, or run `tools/build-linux-gl.sh`.

### Windows (all six source backends)

Use Visual Studio 2022 (or newer) with C++ desktop development workload and Windows SDK, CMake, SDL2 and Vulkan SDK or vcpkg packages for SDL2, Vulkan and glslang. From a VS x64 developer command prompt, assuming vcpkg is available:

```powershell
vcpkg install sdl2:x64-windows vulkan:x64-windows "glslang[core,tools]:x64-windows"
cmake -S . -B build -A x64 "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
cd build/Release
./cebenchmark.exe --api dx9 --profile low --resolution 1280x720 --label "Native Windows D3D9" --output dx9-win.json
```

Use `dx10`, `dx11`, `dx12`, `gl` and `vulkan` to select other APIs. The launcher `Run-Benchmark.cmd` prompts for a selection. Your hardware and OS need to support that API; D3D9 requires hardware SM3 and 32-bit index buffers, D3D11 FL11_0, D3D12 a hardware D3D12 driver, GL core 3.3, Vulkan compatible graphics/present queue + D24S8 and UNORM swapchain format. Vulkan may produce a non-scoring run if IMMEDIATE present mode is unavailable. The backend fails rather than pretending to run a different API. Run the first DX smoke tests on a physical Windows system; hosted Windows CI generally has no hardware GPU.

### Wine comparison

Copy the *full Windows build* and DLL/assets next to the EXE into a Wine-accessible folder, enter that directory, and choose your own Wine prefix / DXVK / WineD3D / VKD3D setup.

```bash
wine cebenchmark.exe --api dx9 --profile low --resolution 1280x720 --label "Wine DXVK D3D9" --output dx9-wine.json
wine cebenchmark.exe --api dx10 --profile low --resolution 1280x720 --label "Wine DXVK D3D10" --output dx10-wine.json
wine cebenchmark.exe --api dx11 --profile low --resolution 1280x720 --label "Wine DXVK D3D11" --output dx11-wine.json
wine cebenchmark.exe --api dx12 --profile low --resolution 1280x720 --label "Wine VKD3D D3D12" --output dx12-wine.json
python3 tools/compare.py *-wine.json gl-linux.json vk-linux.json
```

Set labels to the runtime you actually configured; the label is user-supplied and not proof of which Wine implementation was loaded. Verify the GPU and API in the driver overlay/logs. The comparison tool groups files by version/profile/resolution/workload/timing and excludes non-scoring runs by default. Use `--include-non-scoring` to inspect diagnostics.

## Test and verify

```bash
./cebenchmark --list-apis
./cebenchmark --inspect --profile standard
./cebenchmark --api gl --smoke --profile low --resolution 640x360 --output smoke.json
./cebenchmark --api gl --smoke --capture-dir captures --resolution 960x540 --output smoke.json
```

Capture mode is diagnostic and intentionally non-scoring; it creates three real PPM screenshots in addition to the report. Never use smoke FPS as a hardware result. The benchmark is windowed, ESC stops it, and an aborted run produces no new score file. Existing files at the selected output path are left unchanged until a complete run writes the report; use fresh output names.

To regenerate the original geometry file with Godot 4.8:

```bash
godot --headless --editor --path model-source --import --quit
godot --headless --path model-source -s export_models.gd -- "$PWD/assets/models.cebm"
python3 tools/generate-vulkan-shaders.py
```

Review the source and license notices. Original CE model definitions, materials and credit notices are preserved from the supplied project. New benchmark code is GPL-2.0-or-later, consistent with the source; data licensing follows the original COPYING-data.txt and licenses. Audio isn't included. No 3DMark assets, scores, logos, music, or scene reproductions are used.

## Next milestones

1. Compile/run Vulkan and every native Direct3D path; capture frame parity on identical hardware and compare results on GTX 1050 Ti and UHD 620.
2. Verify timestamps/present mode, adapter selection, memory use and shader output with GPU tools and test Wine implementations against Windows baseline. Add robust validation for device removal, minimization and window/compositor behavior.
3. Add per-API GPU timestamps, a fixed-work replay mode, a graphical launcher, fullscreen, reference perceptual comparisons, more advanced scene-specific tests, physically comparable shadow mapping and richer motion/atmospheric effects. Keep the legacy path and modern heavy tests separately scored.
