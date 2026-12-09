# Structural Tuple Projection Tests

Independent C++23/BCC64X acceptance tests for `adecc::Projection` and its structural bindings. Compile-time checks cover implicit transfer, dropping, insertion, reordering, repeated source indices, invalid indices, duplicate destinations, incomplete plans, incompatible mappings and move-only constraints. Runtime checks cover multiple mappings of the same key, member pointers, zero/unary/multi-source computations, reusable values, qualified missing-key errors, move/copy behavior, lazy ranges and coexistence with legacy `Transform`.

No database or third-party package is required. Native BCC64X execution is not yet verified.

[Build instructions](build.md) · [License](LICENSE.md) · [SBOM](SBOM.md)
