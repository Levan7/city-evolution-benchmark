# City Evolution Benchmark 0.2 Alpha — HARFANG edition

Experimental replacement of the v0.1 renderer. Uses the actual HARFANG 3D C++ scene, material, shadow and rendering pipeline (3.2.7 SDK / bgfx), not Direct3D/Vulkan command implementations from v0.1. New synthetic original scenes: Pine Basin and Helios Array. No 3DMark assets or copied interface. This is a validation alpha, not a finalized cinematic benchmark.

## Test

Extract into a writable directory, run **CEBenchmark-Launcher.exe**. Choose D3D11, D3D12, OpenGL or Vulkan, Low/Medium/High, resolution, CPU/GPU/full suite and environment label. VSync is off by request by default; compositor/driver overrides may still cap FPS. Enabling VSync disables GPU scoring. The renderer is checked against bgfx's active renderer; a fallback or window resize terminates the run instead of silently changing the workload. ESC cancels. The live text overlay reports FPS, frame milliseconds, API, progress and a recent frame-pacing trace. The HTML report includes the graph, actual renderer, PCI device/vendor IDs, average FPS, 1% lows, P50/P95/P99 host frame time, and bgfx GPU timestamp median where exposed. JSON and CSV retain raw samples. GPU scores are preliminary and not valid across versions or workloads.

CPU test is a deterministic native fixed-point particle integration workload measuring both single and multi-thread throughput. Checksums must agree. It does not require a graphics device. The full suite executes CPU tests before the GPU tests. GPU test runs two scenes, each 5 seconds warm-up + 25 seconds measured. GPU and CPU numbers are separately reported; CPU-only runs have no GPU score.

## API coverage

Modern edition: Direct3D 11, Direct3D 12, OpenGL and Vulkan, through Harfang's independent bgfx native backends. No DX10. DX9 is **not yet implemented in the new engine edition**: while some old bgfx releases support it, Harfang 3.2.7's asset compiler has no D3D9 shader target. The prior v0.1 build remains available as a separate experimental DX9 workload. Do not compare its scores with v0.2.

## Build

GitHub Actions uses upstream pinned Harfang C++ SDK and asset compiler 3.2.7 and the core shader resources from the matching tutorial repository. It compiles platform/API-specific assets separately. See the workflow for exact URLs and the pinned core resource commit. The only proprietary components are system graphics drivers/SDKs; no third-party game assets are used. New source is GPL-3.0-or-later; HARFANG is LGPL-3.0/GPL-3.0/commercial, and bgfx is BSD-2-Clause. Upstream licenses and reproducible SDK/source references are included. Do not distribute an alpha without first validating physical hardware and reviewing dependency licensing.

CLI example:
```powershell
.\CEBenchmark.exe --api dx11 --preset medium --resolution 1920x1080 --test all --label Windows --output results/windows.json
```
```sh
wine CEBenchmark.exe --api dx11 --preset medium --resolution 1920x1080 --test all --label "Wine DXVK" --output results/wine.json
```
Use the same physical adapter, executable, driver settings, resolution and preset. Verify actual runtime selection independently with driver overlays/logs.

## Current limitations

The scenes are original procedurally assembled geometry using Harfang PBR materials, fog and shadows, not photorealistic authored art. The alpha is intended to verify GPU output/parity and benchmark instrumentation before creating richer environments, texture sets, particle effects, screen-space reflections, and feature tests. The frame-time counter measures host submission/present loop, not independent display scanout, and GPU timing may be unavailable. Hosted CI compilation and CPU checks are not physical-GPU render validation. Native Linux packaging is a later stage.
