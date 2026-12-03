# SBOM — CompareTest

Each executable has a CycloneDX 1.6 *declared dependency* SBOM below. **Not yet verified as a complete binary/runtime SBOM**. The final package revision, transitive dependencies, DLLs, checksums and exact license conclusions must be resolved from BuildEngine lock files and an actual executable PE import/staging scan.

- [compare-test](SBOM-compare-test.cdx.json)
- [compare-tune](SBOM-compare-tune.cdx.json)

- [compare-test-blocks](SBOM-compare-test-blocks.cdx.json): optimized full workflow, including Boost.Filesystem, Boost.Iostreams and declared zlib dependency.

The optimized benchmark has native correctness and timing evidence in [Description.md](Description.md). The SBOM remains source-declared, not a complete binary/license audit. The isolated reader shares the fast_float/oneTBB source contract and uses adecc-core-lib; no separate binary SBOM has been verified.
