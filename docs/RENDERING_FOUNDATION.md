# Text and rendering foundation

TKGPU remains a general-purpose library; these tests require no Kerbot Drone
installation, account, network service or application data.

## Text contracts

`TKGPU_VECTOR_TEXT=ON` (default) compiles the pinned Noto Sans Regular face into
C99 core code. stb_truetype provides outline parsing and antialiased glyph masks;
TKGPU owns bounded caching, UTF-8 validation, measurement, clipping, DPI and caret
integration. This is not a new GUI dependency and is not an original OpenType
shaper. Only trusted embedded font bytes enter stb_truetype; there is deliberately
no API for parsing arbitrary downloaded fonts with it.

The fallback covers supported simple LTR Latin/Greek/Cyrillic scalars, preserving
case and proportional advance/kerning. It rejects joining, bidi, combining and
missing-glyph cases rather than pretending to shape them. Existing platform
shaping (Uniscribe, Pango/Cairo, CoreText) and optional legacy Unicode packs remain.
An embedded Regular face does not replace arbitrary font families, bold/italic
faces, all Unicode coverage or complex-script shaping.

Quality text is enabled by default when the outline fallback is built.
`TKGPU_TEXT_BACKEND=vector` prefers it, allowing platform shaping on declined runs.
`TKGPU_NATIVE_TEXT=0` explicitly requests the original emergency 5x7 behavior.
`TKGPU_NATIVE_TEXT=OFF` at CMake time removes optional platform text libraries;
it does not remove the independent outline fallback. `TKGPU_VECTOR_TEXT=OFF`
removes that fallback as well. Glyph cache: 256 entries / 8 MiB; text: <4096 UTF-8
bytes / <=2048 scalars; physical font size: 1..512 pixels. Cache exhaustion returns
a normal unsupported/error result, never unbounded memory growth.

Licenses and exact source hashes are in THIRD_PARTY_NOTICES.md and
third_party/font-sources.json. Native host bundles and binary wheels carry them.

## Direct GLES2 on native Wayland

The existing ordered scene recorder feeds a context-affine GLES2 renderer, just
as it feeds D3D11. The path does not paint/upload a full CPU framebuffer. CPU
layout, glyph mask generation and primitive coverage expansion still exist;
this is not a claim that every calculation happens on a GPU.

RGBA images and anonymous colored glyphs use a bounded texture cache, keyed by
identity/revision/region and verified exact bytes. Cache entries referenced by the
current command stream are pinned. Opacity groups use bounded intermediate GPU
textures. Limits: 256 retained textures / 64 MiB texture data, 8 nested opacity
layers / 64 MiB intermediates, <=262144 quads per frame. Retained anonymous pixel
copies are separately bounded by the same texture-data budget.

Over-budget or unsupported recording is declined before clear/draw. The native
host then paints the entire CPU scene, preventing stale GPU-only pixels in the
fallback framebuffer. A later supported frame can use GLES2 again. Driver/context
errors can still occur during execution; in that case the host repaints the full
CPU scene before presenting. Contexts/caches are recreated across remapping and
resize. Counters remain monotonic across context recreation.

`TKGPU_GPU_RASTER=1` explicitly enables this path. `TKGPU_GPU_PRESENT=1` without
it is framebuffer upload/presentation only. GPU API selection does not prove a
physical hardware device: llvmpipe uses software GLES2. X11 MIT-SHM stays available;
this change does not implement a GLX/X11 scene backend, Vulkan, Metal, or a new
Android GPU renderer.

## Verification

- Vector tests cover UTF-8 boundaries, lowercase, fractional coverage, proportional
  metrics, DPI, clipping, caret/hit testing, size limits and eviction.
- GLES2 pbuffer tests compare GPU API pixels with the CPU reference, including
  nested opacity, differently sized scratch targets, gradients/shadows, resize,
  image revisions, warm glyph cache and atomic recording decline.
- `tests/host/TKGPUWaylandGpuTests.py` runs under a private headless Weston GL
  compositor and checks real presentation, resize/remap, cache reuse, fallback
  and recovery, and multiple windows.
- Existing pixel/geometry goldens explicitly retain the original bitmap profile;
  separate vector/default/international tests check quality text.

Local Linux tests use Mesa llvmpipe in a VM: correctness evidence, not hardware
performance measurements. Windows native suites and the XP-targeted x86 build
are separate checks. Executing the latter on a modern host is not XP runtime
certification. Apple/mobile backend changes are not claimed as tested here.
