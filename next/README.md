# City Evolution Benchmark 0.3 Alpha — HARFANG and native DX9

This is a validation build, not a final Futuremark-class cinematic product. Modern rendering uses HARFANG 3.2.7/bgfx with independent native Direct3D 11, Direct3D 12, OpenGL and Vulkan backends. Direct3D 9 is restored using the existing native hardware HAL Shader Model 3 renderer and the original legacy city workload. No internal API translation, no automatic API fallback. DX10 remains omitted in this launcher.

## Run

Extract the entire package to a writable directory and run **CEBenchmark-Launcher.exe**. Select API, Low/Medium/High, resolution, CPU + GPU / GPU only / CPU only, and Windowed or Fullscreen. Fullscreen must match the selected drawable size; unsupported modes fail instead of silently changing resolution. ESC cancels. VSync is unchecked by default; forced driver/compositor VSync can still cap performance. VSync-enabled runs are diagnostic and unscored.

0.3 fixes the camera transform update ordering (the old world-matrix override reset at every scene update), explicitly sets every material's emission to prevent previous draw values bleeding into later draws, lowers excessive lighting and adds original mipmapped procedural surface textures and environment detail. The scenes remain procedural, not photorealistic. The camera regression checks both paths actually move after the scene update. Actual rendering, including Vulkan startup and color output, must still be tested on physical GPUs.

## Monitoring and results

Live overlay: actual API, test, progress, FPS, frame time, frame-pacing trace, system and benchmark CPU usage, GPU adapter load, RAM and VRAM usage. CPU-only tests run without starting a graphics device. Results include a separate synthetic single-thread and multithread CPU throughput test, per-scene average FPS, 1% lows, P50/P95/P99 host frame time, GPU timestamps where available, and separate CPU throughput and preliminary GPU score. Per-test and overall GPU-suite telemetry includes average, peak, and sample count. HTML, JSON, frame CSV and hardware telemetry CSV are saved in results/.

Windows telemetry uses GetSystemTimes, GetProcessTimes, GlobalMemoryStatusEx, GetProcessMemoryInfo, and WDDM PDH GPU Engine/Adapter Memory performance counters at approximately 500 ms intervals on a uniquely identified GPU (DXGI vendor/device -> adapter LUID). CPU load is system-wide and process load normalized across logical CPUs; RAM is system-used and process working set; GPU load is the busiest physical engine, aggregating process counters; VRAM is adapter-wide dedicated memory. When the counters are unavailable (e.g. some Wine configurations, or an ambiguous GPU identity), the affected values show N/A/null, never fake zeros. The time-based measurements are not independent display scanout. Use an external Linux monitor alongside Wine when Windows counters are unavailable.

Click **Open log** in the launcher after a failure: it records the requested API, backend initialization, selected display mode, actual API, and error. Hosted CI may lack a physical GPU; diagnostics in the bundle are not a claim that all renderers actually work on your card.

## API comparability

DX11, DX12, OpenGL, Vulkan use the same modern Pine Basin / Helios Array scenes with 5 seconds of warmup and 25 seconds measured per scene. DX9 uses three separate, native legacy city scenes, now with Low/Medium/High workload sizes and the same report/telemetry system. **Do not compare DX9's absolute score directly to the modern scenes**, since the renderer, scene content and workload are different. Compare DX9 Windows vs Wine using identical settings, and similarly each modern API. Use the same build, physical adapter, driver settings, resolution and preset, and record Wine/DXVK/VKD3D versions.

## Build

GitHub Actions pins the official HARFANG SDK and shader asset compiler 3.2.7, with compiled core resources from the pinned tutorial commit; first reuses the exact prior build's assets when available, otherwise recompiles. SDL2 provides legacy native windowing only. Attribution for original city source/model data and dependencies is included. Native Linux packaging remains a future stage.

Example:
```powershell
.\CEBenchmark.exe --api dx11 --preset medium --resolution 1920x1080 --fullscreen --test all --label Windows --output results/windows.json
```
```sh
wine CEBenchmark.exe --api dx11 --preset medium --resolution 1920x1080 --fullscreen --test all --label "Wine DXVK" --output results/wine.json
```

This version has not been independently validated with a physical GPU; do not distribute as a stable benchmark until rendering and counter parity have been confirmed.
