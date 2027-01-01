# 0.1.0 local validation
- Godot 4.8 asset export: 68 indexed original meshes generated successfully.
- Native Linux OpenGL C++17 build via GCC: PASS.
- Core workload test: PASS for both profiles; index ranges and finite vertex/camera data, fixed workload counts, FPS/percentile/1%-low calculations.
- Direct OpenGL core context (Mesa 25.0.7 llvmpipe): both profiles completed all 3 scenes, valid JSON and capture. No hardware GPU was available; these are software rendering diagnostics, not scores.
- Unsupported API rejection: `--api dx9` on local GL-only Linux executable returns nonzero and creates no output.
- Comparison utility: correctly groups non-scoring diagnostics by profile/resolution and suppresses scores.
- Screenshots in previews are read back from the actual OpenGL program (not concepts).
- Windows-native D3D9/D3D10/D3D11/D3D12 and native Vulkan are initial source implementations. NOT compiled or run in this environment. CI workflow unexecuted. No promise of feature parity or successful Windows/Vulkan build until tested.
