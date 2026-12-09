# Structural Tuple Projection Tests

Independent C++23/BCC64X acceptance tests for `adecc::Projection` and its structural bindings. Compile-time checks cover explicit transfer, omission of unused source columns, insertion, reordering, repeated source indices, invalid indices, duplicate destinations, missing destination bindings, including equal-arity projections, incomplete plans, incompatible mappings and move-only constraints. Runtime checks cover multiple mappings of the same key, member pointers, zero/unary/multi-source computations, reusable values, qualified missing-key errors, move/copy behavior, lazy ranges and coexistence with legacy `Transform`.

No database or third-party package is required. The previous implicit-projection revision passed native BCC64X Release acceptance. This explicit-only revision requires a new native run.

[Build instructions](build.md) · [License](LICENSE.md) · [SBOM](SBOM.md)
