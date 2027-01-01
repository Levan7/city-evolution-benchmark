# City Evolution Benchmark 0.4 Alpha — Windows

A native Windows graphics and CPU benchmark designed to compare the same API on Windows
and Wine/Proton. This is a validation alpha, not yet a production-quality cinematic benchmark.

## Run

Extract the entire Windows archive to a writable directory and open **CEBenchmark-Launcher.exe**.
Choose graphics API, Low/Medium/High, resolution, Windowed/Fullscreen and CPU + GPU, GPU only or CPU only. VSync is off by default; VSync runs are diagnostic. Esc cancels; Cancel run in the launcher stops its own benchmark child process. A fullscreen mode must have the selected drawable size.

| API | Native renderer | Workload |
|---|---|---|
| D3D9 | D3D9 HAL / SM3 | Legacy city, per-pixel derivative bump normals, specular, Fresnel water, night emissions, forward tonemapping |
| D3D10 | D3D10 hardware / SM4 | Legacy city plus a native geometry shader for additional meadow detail, FP16 HDR render target and bloom/tonemapping |
| D3D11 | HARFANG / bgfx D3D11 | Pine Basin / Helios Array |
| D3D12 | HARFANG / bgfx D3D12 | Pine Basin / Helios Array |
| OpenGL | HARFANG / bgfx OpenGL | Pine Basin / Helios Array |
| Vulkan | HARFANG / bgfx Vulkan | Pine Basin / Helios Array |

No translation layer inside the Windows benchmark, no automatic backend fallback. Drivers must support the selected API. Wine can of course use its own implementation.

## 0.4 fixes

- Modern scene uses the engine's standard textured forward lighting rather than the PBR shader whose direct ambient term washed out unprobed scenes. Packed normalized normals match the engine's vertex shader; textured materials use explicit diffuse/specular/emission values.
- Removes explicit flip/flush synchronization flags after engine initialization on all modern backends, runs a clear/present preflight and logs the first scene submission and frame return separately. This targets the reported NVIDIA Pascal Vulkan stall, but actual GTX 1050 Ti testing is needed.
- Six native APIs in the configuration dropdown. The restored D3D10 path uses its own native renderer, not bgfx.
- CPU/RAM telemetry remains system/process-wide. For one uniquely matched NVIDIA GPU, dynamically loads the driver-provided NVML library to record actual utilization and dedicated VRAM, with WDDM PDH fallback. Multiple ambiguous GPUs do not get guessed readings. OpenGL without PCI identity can use the sole detected adapter, explicitly labeled unverified; such a run remains diagnostic.
- Current and running average CPU/GPU load in overlay. Detailed reports show average and peak CPU/GPU/RAM/VRAM and sample counts; N/A is unavailable, not zero.
- Native result popup after all tests or a failure. Reports are checkpointed after completed tests. The launcher uses a 90-second progress watchdog and supports cancellation even when the renderer stops responding.
- Smoke-mode modern renderer screenshot readback (when implemented by the driver), plus color-distribution inspection in CI. Real hardware is still necessary to validate color, motion and API performance.
- Shader Model 3 and Shader Model 4 compilation test on the Windows runner.

## Scores

CPU score = 10 × geometric mean of single-thread and multi-thread million particle updates/second.
GPU score = 100 × geometric mean of measured scene-average FPS.
Overall score = geometric mean of CPU and GPU scores for a complete, valid full run.
CPU-only and GPU-only show the applicable component score, not an invented overall score.
Incomplete GPU runs, software/ambiguous adapter, VSync and smoke runs have no GPU or overall score.
CPU-only score is valid only after both deterministic checksum-matching CPU tests complete and never for smoke runs.
The reports include frame time distributions and CSV graphs, not independent display scanout.
Do not compare scores with 0.3, or compare DX9/DX10/modern absolute scores because these workloads differ.

## Hardware validation

Use the identical 0.4 executable and settings for Windows vs Wine. Start with Vulkan, Low,
1280×720, Windowed, GPU only; then Fullscreen/High. If a run fails, attach the latest
`results/*.log`, `*.progress`, `*.json` and `*.html`. Compare each API independently.
Driver and Wine version should be recorded in the environment label. Raw telemetry/frames are
saved as CSV. Linux-native packaging is a future milestone.

Example:
```powershell
.\CEBenchmark.exe --api vulkan --preset low --resolution 1280x720 --test gpu --output results/vulkan.json
.\CEBenchmark.exe --api vulkan --preset low --resolution 640x360 --test gpu --smoke --output results/diagnostic.json
```

## Build

GitHub Actions pins HARFANG C++ SDK and asset compiler 3.2.7, official core resources at a pinned
commit, and SDL2 for the native legacy windowing. The diagnostic archive contains the runner logs.
GitHub-hosted Windows runners may have only software adapters, and are not verification on GTX 1050 Ti.
Attribution and license/source references are included with the archive.
