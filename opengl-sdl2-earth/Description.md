# OpenGL Earth

## Showcase in action: science and architecture

### Why this example matters

Observe the same geometric world under changing viewpoint and illumination: a rotating textured globe, day/night lighting, animated stars and a separate 3D logo. Actual OpenGL textures and transforms provide the effects, not prerendered screenshots.

### The demonstration

Choose Earth Day, Earth Night and Logo. Orbit the camera, change the spotlight and zoom. Watch why a normal-facing surface is bright while the night-facing side becomes dark.

### Mathematical and technical foundations

$$I_{\rm diffuse}=k_d I_L\max(0,\widehat{\mathbf n}\cdot\widehat{\mathbf l}).$$

The equation provides context for the implemented numerical or rendering path. It is not evidence of runtime success or a claim that a simplified model represents every possible physical case.

### Native data flow and dependencies

```mermaid
flowchart LR
   S0["Scene / camera input"] --> S1["SDL2 OpenGL context"]
   S1["SDL2 OpenGL context"] --> S2["GLEW OpenGL functions"]
   S2["GLEW OpenGL functions"] --> S3["SOIL2 texture inputs"]
   S3["SOIL2 texture inputs"] --> S4["Lit globe and 3D logo"]
```

All package/library identities remain those declared in the existing showcase manifest. Existing build and verification instructions below are retained.

---


**Test purpose:** A textured rotating globe, star field and 3D logo demonstrate managed SDL2/OpenGL rendering.

This independent BuildEngine-Tests project exercises **SDL2, GLEW, SOIL2, OpenGL** with native BCC64X/C++23 consumer code. Its source and its runtime dependency closure are defined by this directory's CMake/IDE configuration and the BuildEngine package catalog.

**Programs:** OpenGLSDL2EarthDemo.

See [build.md](build.md), [LICENSE.md](LICENSE.md), [SBOM.md](SBOM.md) and the generated machine-readable CycloneDX declaration for each program. This page is test documentation, not a statement of verified production suitability.

## Applications and interactive operation

**`OpenGLSDL2EarthDemo.exe`** — Native interactive SDL2/OpenGL 3D logo and day/night Earth.

Use on-screen scene buttons for Logo, Earth Day, Earth Night. Logo mode: Left/Right and Up/Down orbit the camera, Home/End adjust spotlight azimuth, PageUp/PageDown change spotlight elevation, +/- or wheel changes camera distance. Earth mode: arrows move the light, Home/End pan the camera, +/- or wheel adjusts distance. Esc exits.

## Managed GPU backend controls (28 November 2026)

The OpenGL application now includes native Windows combobox controls over its SDL2 window and a nonblocking GPU timer around Earth/logo scene drawing. The selectable managed Gallium paths are **Softpipe (CPU reference)** and **D3D12** with automatic, Intel or NVIDIA device preference. The active renderer must still be confirmed using the actual GL renderer string; a requested GPU name by itself is not evidence. Changing a backend starts a new process because existing SDL/WGL contexts cannot safely change Gallium drivers in place. The native window caption displays the most recently *completed GPU draw-pass duration* in milliseconds, or an explicit pending indication before the first sample. This is neither CPU simulation time nor full frame presentation time.

The updated Mesa 26.2.1 build contract now requests `softpipe,d3d12,zink` and includes the version-pinned Vulkan Loader 1.4.368. Zink can be requested as an **experimental** backend, but its BCC64X native build, working Vulkan ICD, rendered output and performance are **[not verified]**. Explicit DXGI device selection works only with D3D12; Zink currently supports automatic Vulkan device selection. The measured DirectX Prism comparison (Intel UHD: 5.062 ms median / 5.524 ms P95, 105 samples; NVIDIA RTX 4000 Ada: 0.157 ms median / 0.162 ms P95, 210 samples) belongs solely to the DirectX Prism shader workload. It must not be attributed to this application.

The updated selector, timing instrumentation and managed DXIL/DirectX-Guids staging remain **[not verified] on native BCC64X** for this showcase until a Windows build and interactive check complete. This does not change the already recorded DirectX Prism benchmark PASS.


### Latest GPU caption and backend contracts

The live caption is a **rolling arithmetic mean of the last 64 completed GPU draw operations**, resetting with the new process after a backend change. This is not the historical median/P95 benchmark nor complete CPU-plus-GPU frame time. The Mesa Zink source contract now includes the managed Vulkan Loader, but successful Vulkan execution and a native benchmark are **[not verified]**. Full separation of UI event processing from a Softpipe OpenGL render context requires separate shared WGL contexts with nonblocking completed-frame synchronization; oneTBB owns any asynchronous scheduling, not `std::thread` or `std::async`.
