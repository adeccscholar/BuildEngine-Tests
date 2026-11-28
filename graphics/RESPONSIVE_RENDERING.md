# Responsive OpenGL and Softpipe presentation

## Purpose and verified baseline

The Mesa 26.2.1 D3D12 GPU path has passed the DirectX Prism 30-frame test and GPU benchmark on the Intel UHD and NVIDIA RTX 4000 Ada adapters. The Softpipe path performs expensive CPU rasterization inside OpenGL calls. Merely moving xtensor or other numerical computation to the background does not make a synchronous `glDrawArrays` or `SDL_GL_SwapWindow` on the UI thread nonblocking. No full separate Softpipe GL-context pipeline has yet passed native BCC64X acceptance.

## Threading contract

Use **only the installed BuildEngine oneTBB package** (prefer `oneapi::tbb::task_group` within a bounded `oneapi::tbb::task_arena`) or the installed LLVM OpenMP package for CPU parallelism. Do not introduce `std::thread`, `std::jthread`, `std::async` or Python workers. SDL event polling, native window ownership, controls and Dear ImGui frame construction stay on the UI thread. OpenGL calls must execute only when an explicitly owned GL context is current on the calling execution thread; the main SDL/WGL context is never used concurrently by a worker.

### Dedicated worker context acceptance architecture

1. Create the window and main UI GL context on the UI thread. Request GL context sharing using `SDL_GL_SHARE_WITH_CURRENT_CONTEXT` while the main context is current, create a second context for offscreen rendering and restore the original UI context before entering the loop. Treat the two contexts as separate GL state machines: VAO and FBO container objects cannot be assumed to be shared, even if shader programs and textures are shared. Create worker-only objects on the worker context.
2. Submit immutable scene parameters and requested resolution to a bounded **oneTBB** worker through a latest-request-wins mailbox. Avoid queueing every intermediate UI slider value; stale requests may be discarded. The worker claims the second context with `SDL_GL_MakeCurrent`, builds an offscreen texture using worker-owned VAO/FBO state, emits `glFenceSync` after rendering, flushes and releases its context.
3. Publish completed texture slot, generation ID and fence together with a release/acquire handshake. Use at least three texture slots so the worker never overwrites a resource the UI is currently sampling. Poll `glClientWaitSync(..., 0, 0)` on the UI context; **never** block in `glFinish` or a blocking fence wait on the UI thread. If a new frame is not complete, reuse the most recently verified texture, displaying the queued/latest scene age.
4. Display the completed texture through the existing official ImGui OpenGL3 backend on the UI context. The worker must not touch ImGui objects or SDL events. Use a bounded oneTBB concurrency limit that leaves CPU capacity for UI scheduling and the OS. Do not start a new worker task when the previous Softpipe frame has not finished.
5. On backend or adapter change, stop accepting jobs, wait for all tasks on the scheduling side, drain GL synchronization and delete each resource while its owning context is current. Tear down both contexts, launch the new executable with explicit driver arguments, and reset GPU timing statistics. **No** in-process Gallium driver hot-swap.

## Benchmarks and acceptance

Measure CPU simulation, GL offscreen draw pass, UI ImGui draw/pass, swap/present and complete end-to-end input-to-visible-frame latency separately. The caption presents the **arithmetic rolling mean of the last 64 completed GPU operations**, not a copied historical Intel/NVIDIA measurement, and resets on a backend restart. Under Softpipe the GL timer can represent CPU-driven raster work; label it as a completed GL pass rather than declaring physical GPU execution.

Acceptance requires: an interactive slider and window resize remain responsive while heavy Softpipe scene requests are pending; no concurrent current-context ownership; no stale texture overwrites; controlled shutdown without context destruction races; minimal GPU time query evidence; screenshot equality against the single-thread baseline; and Release/Debug runs on both full developer and reduced production machines when graphics desktops are available.

## Existing oneTBB use

`TensorNebula/AsyncField.h` now uses a managed `oneapi::tbb::task_group` and bounded arena for numerical field calculation, replacing its prior `std::jthread`. This is the **CPU simulation split**, not the separate GL-context presentation pipeline described above. The latter remains **[not verified]** and must be implemented and tested separately before promising fluid Softpipe presentation.
