# City Evolution Benchmark 0.6.1 — Cinematic Hybrid Alpha

Original benchmark built around City Evolution's own assets and environments. This
is a development preview, not a validated release or a recreation of any commercial benchmark.

## Windows
Extract the entire package and open CEBenchmark-Launcher.exe. Select the API,
Low/Medium/High, resolution and display mode, then CPU+GPU, GPU only, CPU only, Aurora Station or Floating Cubes.
The four full-suite GPU stages use the same deterministic geometry and camera paths:
- Winter Citadel — the original castle asset, snow-covered terrain and alpine approach.
- Sun through the Pines — a ground-level forest fly-through and low-angle sunlight.
- City at Dusk — dense streets and a changing sun angle, emissive house windows,
  and animated cars.
- Aurora Station — an original abandoned polar meteorological facility. Rusted
  structures, snow, sensor towers, quiet loading bays, emergency lamps and a
  continuous low camera path.
- Floating Cubes — separate optional feature test, 1,536 animated solid cubes;
  it never changes the full-suite score.

Experimental Direct3D 7 and 8 run in the separate 32-bit legacy executable,
selected automatically by the launcher (the x64 CLI also forwards to it).
The original Windows DX7/8 3D runtimes are 32-bit; no 64-bit replacement DLL is shipped.
CPU runs using these profiles are also 32-bit and reported as such. They call the native operating-system DirectDraw7 /
Direct3D7 T&L HAL and Direct3D8 HAL interfaces respectively. No bundled
compatibility wrapper, software rasterizer or API substitution. Their separate
fixed-function profile uses hardware transform and lighting, directional lighting,
vertex fog, native repeating material textures (stone, needles, bark, snow, ground and metal), snow-tinted geometry, animated falling-snow triangles, static GPU vertex buffers and 16-bit indexed
batches, with an in-scene HUD. DX8 requires exclusive fullscreen to request an
uncapped scored run; windowed DX8 is diagnostic. DX7 uses a clipped primary
surface blit. Modern Windows and Wine may internally implement these APIs with
other graphics drivers; the benchmark records the requested native application API.
Actual DX7/8 hardware rendering remains experimental pending physical testing.

Direct3D 9/10/11 use the native hardware Direct3D interfaces and the custom
SM3/SM4/SM5 shaders. DX10 uses an FP16 HDR render target and tone-mapped bloom;
the over-amplified grass geometry shader is not used in the scored scenes.
Godot 4.8 runs Direct3D 12 and Vulkan through Forward+, and OpenGL through
Compatibility. Godot checks the actual API to reject driver fallback. Godot
adds real directional shadows, local city lights, snow particles and preset-dependent
Forward+ ambient occlusion/glow. Volumetric fog is disabled because of
reported block artifacts; depth fog is retained. Snow now uses tiny solid
flakes rather than opaque quad billboards. A moving firefly adds local light in
the forest. Compatibility cannot run the same Forward+ effects. Native shadow mapping and volumetric scattering are not yet
implemented in the legacy branch. Direct3D 7–11 render animated snow triangles independently of the Godot particle system. The native SM3/4/5 material masks restrict masonry to stone and building surfaces, and preserve snow coverage before bump lighting. SM4/5 use the same complete vertex/pixel signature to prevent register-offset color corruption. Mandatory CI uses WARP to test both shader profiles and SM4 HDR postprocessing with read-back pixels; this is a software visual regression, not a GPU speed test. The launcher opens a dedicated native score window automatically, with a detailed report button and copyable measurements.

These are **different renderer profiles**, not identical rendering feature sets:
compare Windows vs Wine using the same API, exact build, preset, physical GPU,
driver and resolution. Do not compare legacy and modern scores as if they were
the same workload. Warm-up is 5 seconds per scene, followed by 25 seconds of
measurement. The fixed scene geometry and camera functions are shared, but draw
batching and lighting differ. Godot batches consecutive source ranges into
locally indexed chunks of at most 60,000 vertices. The score report uses the
geometric mean of the stage average FPS, percentiles, 1% low, raw frame intervals,
and available hardware telemetry. Diagnostic Godot runs capture middle and final images; GitHub CI checks real OpenGL frames under Mesa software rendering for color variation and camera movement. The CPU simulation tests single and multi-core
throughput independently of the renderer.

Telemetry on Windows uses WDDM/PDH or NVIDIA NVML where available; Godot child
process CPU/RAM are sampled by the coordinator. GPU telemetry with an unverified
unique adapter is labeled; unknown/ambiguous counters remain N/A. VSync-on and
smoke runs have no comparable score.

## Development and Linux scene validation
Build with CMake in next/ (SDL2 VC development package needed on Windows).
The 32-bit (CMake -A Win32) Windows build fetches SHA-256-pinned MinGW-w64 v12.0.0 legacy API header
declarations; their LGPL notices accompany the package. They are build-time
headers only, and do not introduce a Wine runtime dependency. Godot is
a separate official 4.8 export, not a D3D translation layer. Example standalone Linux test:
```sh
python tools/unpack-models.py
g++ -std=c++17 -O2 cinematic/export.cpp src/world.cpp -o ce-scene-export
./ce-scene-export assets/models.cebm 0 0 /tmp/winter.scene
godot --path cinematic/godot --rendering-method gl_compatibility --rendering-driver opengl3 --resolution 1280x720 -- --world=/tmp/winter.scene --out=/tmp/winter.frames --driver=opengl3 --stage=0 --quality=0
```
Use `--headless` and `--validate=1` to validate geometry only (not GPU performance).
A native Linux launcher and a common feature-equivalent comparison mode are future work. Scores from 0.5, 0.6 and 0.6.1 are not directly comparable because the scene/material workloads changed.
Hardware testing on Windows/GTX 1050 Ti and Wine is required before release.
