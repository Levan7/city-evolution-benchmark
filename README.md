# City Evolution Benchmark — Cinematic Hybrid 0.6.1 Alpha

Current development: Windows-first cinematic benchmark using native Direct3D 7–11
(experimental fixed-function DX7/8), and Godot for Direct3D 12, OpenGL and Vulkan.

**[Current build guide and renderer profiles](cinematic/README.md)** ·
**[Windows build and diagnostics](https://github.com/Levan7/city-evolution-benchmark/actions/workflows/cinematic-hybrid.yml)**

Four original cinematic scenes, a separate floating-cubes feature test, CPU
simulation, per-frame pacing, hardware telemetry and HTML/JSON/CSV reports.
Hardware verification on real GPUs remains necessary. Do not compare scores across
different API profiles or versions as equivalent rendering workloads.

## Current architecture

| Native application API | Engine | Status |
| --- | --- | --- |
| Direct3D 7 | CE 32-bit hardware fixed function / DirectDraw7 | Experimental |
| Direct3D 8 | CE 32-bit hardware fixed function | Experimental |
| Direct3D 9 | CE native Shader Model 3 | Hardware testing needed |
| Direct3D 10 | CE native Shader Model 4 / HDR | Hardware testing needed |
| Direct3D 11 | CE native Shader Model 5 | Hardware testing needed |
| Direct3D 12 | Godot Forward+ | Hardware testing needed |
| Vulkan | Godot Forward+ | Hardware testing needed |
| OpenGL | Godot OpenGL Compatibility | Real software GL CI, hardware testing needed |

No API translation runtime is bundled. Windows and the same Windows executable
under Wine provide the intended comparison.

### Use the current 0.6.1 build

Download the **CityEvolution-Benchmark-0.6.1-Cinematic-Windows-x64** artifact from
the current [Cinematic Hybrid workflow](https://github.com/Levan7/city-evolution-benchmark/actions/workflows/cinematic-hybrid.yml).
Extract the full ZIP (including the legacy/ directory) and open
CEBenchmark-Launcher.exe. The previous 0.5 and older native/HARFANG builds are
historical; see the [previous source README](https://github.com/Levan7/city-evolution-benchmark/blob/498de11e2590102b5080fbc5e340eaa0835062d1/README.md)
for their own commands and developer documentation.

Read [cinematic/README.md](cinematic/README.md) for build instructions,
scoring and renderer limitations.
