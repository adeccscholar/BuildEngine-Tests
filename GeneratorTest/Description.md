# Generator and Range Tests

The independent C++23 console test invokes the shared adecc-core-lib generator regression suite for SimpleGenerator and StoppableGenerator. It verifies move-only, copy-only and mixed value construction counts, frame ownership, repeated begin, exhaustion, and tuple-to-map conversion with int and long long identities. The C++23 as_rvalue/transform/ranges::to pipeline is conditional on the standard library feature macros.

No database or third-party package is required. Native BCC64X execution has not yet been verified.

[Build instructions](build.md) · [License](LICENSE.md) · [SBOM](SBOM.md)
