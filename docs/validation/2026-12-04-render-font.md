# Standalone render/font validation — 2026-12-04

Base: d26c8bc (standalone TKGPU repository). No Kerbot Drone checkout or service
is needed to execute these tests.

| Check | Evidence |
|---|---|
| Windows x64 native configuration | Full CTest suite: 85/85 passed; subsequent focused text/host checks passed after final font metric refinements. Optional CPython accelerator excluded from this MinGW configuration. |
| Linux x86_64, `TKGPU_NATIVE_TEXT=OFF` | Full CTest suite: 87/87 passed, including GLES2 pixel comparison and outline/default text. `ldd` confirmed no Pango/Cairo dependency. |
| Wayland/EGL under private Weston GL | Direct scene rendering, glyph cache, resize/remap, complete CPU fallback/upload, recovery and multiple windows passed at scale 1 and scale 2. |
| Windows XP-targeted x86, MSVCRT compiler | Build succeeded; four raster/bitmap/vector/default checks passed on the modern Windows host. This is not a test run inside XP. |
| Minimal software profile | `TKGPU_VECTOR_TEXT=OFF`, `TKGPU_NATIVE_TEXT=OFF`, `TKGPU_GLES2_RENDERER=OFF`: raster and original fallback-text checks passed. |
| Redistribution | Native host inventory tests and pinned source hashes passed. Built Windows wheel contains stb and Noto full licenses, notices and source-hash inventory. |

Linux EGL ran with Mesa llvmpipe (LLVM 20.1.2), a software GLES implementation.
These results establish the direct API path and visual correctness, not physical
GPU speedups or performance parity with Qt. Real GPU/driver, Apple/mobile and
Vulkan/Metal qualifications are not claimed. Existing system shapers remain
necessary for complex-script shaping; the embedded fallback is a Regular LTR
outline face, not a replacement for every Unicode font or OpenType engine.
