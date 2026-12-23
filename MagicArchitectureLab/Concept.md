# Magic Architecture Lab — research and showcase concept

Status: brainstorming baseline, 2026-12-23. This is a concept, not an implementation contract or a claim of measured superiority. No application, dependency migration or build is authorized by this document.

## Purpose and motivation

Re-evaluate CORBA as a constitutive architecture for distributed, strongly typed systems, using modern C++23, the adecc-core-lib, CMake and BuildEngine. Our explicit working hypothesis is that this combination can outperform conventional service architectures in structural complexity, resource efficiency, changeability and interoperability. We seek evidence, not a predetermined benchmark outcome. Publish unfavorable results as well as favorable ones.

The real Magic: The Gathering card data already maintained in PostgreSQL provides a meaningful common domain and reproducible workloads. The architecture experiment and the language experiment are separate; advanced mathematical and scientific C++ showcases form a later extension, not a prerequisite or a source of bias in the baseline.

## Sources and continuity

- [Architecture, efficiency and responsibility — original article](https://adecc.de/blog/Architektur_Final_mit_Management_Summary.html): motivation for examining architecture, resources and responsibility.
- [WorkTimeRecording](https://github.com/adeccscholar/WorkTimeRecording): earlier concrete CORBA prototype, predating the current adecc-core-lib.
- [Basics.idl](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/IDL/Basics.idl), [Organization.idl](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/IDL/Organization.idl), [Weather.idl](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/IDL/Weather.idl), [Sensors.idl](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/IDL/Sensors.idl): shared types, interface inheritance and independent domains.
- [IDLGen CMake](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/IDLGen/CMakeLists.txt), [CORBA tools CMake](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/CorbaTools/CMakeLists.txt), [TAO settings](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/adecc_tao_settings.cmake): generation, library boundaries and historical toolchain.
- [Role composition](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/CorbaTools/include/Corba_CombiInterface.h), [ORB/client/server and lifetime wrappers](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/CorbaTools/include/Corba_Interfaces.h), [Phalanx](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/CorbaTools/include/Corba_PhalanxInterface.h), [Naming](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/CorbaTools/include/Corba_Nameservice.h).
- [Value traits](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/CorbaTools/include/BasicTraits.h), [Value wrappers](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/CorbaTools/include/CorbaAccessor.h), [Lifecycle servant](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/CorbaTools/Basics_i.cpp), [Employee inheritance](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/ApplicationServer/Employee_i.h), [Company factory](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/ApplicationServer/Company_i.cpp), [Application server](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/ApplicationServer/AppServer.cpp), [Weather server](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/WeatherAPIServer/WeatherServer.cpp), [Event composition](https://github.com/adeccscholar/WorkTimeRecording/blob/main/src/CorbaTools/include/Corba_EventServer.h).
- [adecc-core-lib](https://github.com/adeccscholar/adecc-core-lib), [BuildEngine](https://github.com/adeccscholar/BuildEngine), [Admin catalog](https://github.com/adeccscholar/BuildEngine-Admin/blob/main/admin/build-libraries.xml), [Common](https://github.com/adeccscholar/BuildEngine-Common), [Server](https://github.com/adeccscholar/BuildEngine-Server), [Tests conventions](../README.md).
- [OMG CORBA](https://www.omg.org/spec/CORBA/), [ACE/TAO](https://github.com/DOCGroup/ACE_TAO), [Scryfall API](https://scryfall.com/docs/api).

Links to main are navigational; pin source commits, package coordinates and dataset checksums when an experiment is defined. The article is a motivation reference, not a reproduced or independently validated set of quantitative claims.

## Architecture foundations

CORBA is not a replaceable byte transport in the reference architecture. IDL supplies language-neutral typed contracts, interface inheritance, typed object references, distributed polymorphism, user/system exceptions and standardized mappings. POA supplies object activation and lifecycle policies; ORB implementations may optimize collocated calls. These properties are distinct from application-level authorization, availability, ownership and performance, which are not guaranteed merely by using CORBA.

WorkTimeRecording demonstrates three distinct inheritance/composition levels: IDL Employee derives from Person, which derives from DestroyableInterface; native Employee_i and Person_i combine generated POA skeletons with virtual implementation inheritance; CORBAClientServer composes client and server roles using Stub<T>, Skel<T>, concepts, typelist filtering, conditional bases and a shared virtual ORBBase. Heterogeneous references and servants are stored in typed tuples. ClientPhalanx addresses multiple instances of one interface. Naming resolves runtime endpoints. A component is characterized by provided and required interfaces, not by a fixed client/server classification.

The existing prototype also separates persistent service POA and transient employee POA, returns either remote objects or value snapshots, and uses Destroyable_Var for explicit remote cleanup. This is a useful experiment in object identity versus value transfer. Local reference counting is not remote ownership; duplicated references do not imply independent servants. Review activation failure, idempotent cleanup, disconnects, leases, timeouts, concurrent destruction and reference counting before reuse. Destructor-triggered remote calls require explicit latency and failure policies. Event composition is a candidate, not an established complete implementation.

The old prototype predates the current core library. Reuse its architectural ideas, not necessarily its older typelist, conversion, optional and cleanup implementations. Evaluate current core typedomains, concepts, Projection/Mapping, persistent data classes and scope utilities. Keep generic core independent of CORBA; implement CORBA-specific mappings as adapters. Preserve null versus empty, ownership, range, encoding, exception and numeric semantics.

## Shared IDL libraries: a first-class architectural principle

Basics.idl is a common type foundation. The design intent is to prevent independently realized native reference/type implementations when dependent IDLs include the same definitions in separate DLLs. Generate and own common definitions in dedicated Basics stub and skeleton libraries; dependent domain libraries import those implementations rather than independently compiling copies. Preserve separate client and server link closures.

```mermaid
flowchart TD
  B[Basics.idl] --> BS[Basics Stubs DLL]
  B --> BK[Basics Skeletons DLL]
  BS --> BK
  O[Organization.idl] --> OS[Organization Stubs DLL]
  O --> OK[Organization Skeletons DLL]
  BS --> OS
  BK --> OK
  OS --> OK
  BS --> WS[Weather Stubs DLL]
  BK --> WK[Weather Skeletons DLL]
  WS --> WK
```

This is the intended dependency model, not an exhaustive transcription of current linker inputs. Inspect actual tao_idl flags, generated includes, export/import macros, generated source ownership, CMake targets and link maps before implementing. Distinguish logical CORBA repository IDs and remote object identity from native C++ type/symbol identity, TypeCode instances, static state and ABI. Multiple native copies do not automatically create distinct remote objects. Verify shared-library behavior with cross-DLL reference creation, narrowing, inheritance, Any/TypeCode where applicable, exception propagation, destruction, symbol/import inspection and mixed client/server libraries. Measure code duplication, binary size, build impact and memory. No binary-level identity guarantee has yet been established for the new stack.

## Independent experimental axes

### A. Architecture and middleware

Hold language, domain semantics, dataset, resource budget and workload constant. Compare direct in-process reference, integrated server, collocated CORBA objects, separate processes on one host, selective distribution and fully distributed components. Compare CORBA with REST/JSON, optionally REST/XML, and gRPC/Protobuf if supported. Native TCP may serve as a transport control. Separate topology from protocol; do not compare a monolith against distributed services and attribute all differences to middleware.

Use two complementary comparison modes:
1. Functional equivalence: identical operations, results, errors and consistency.
2. Architectural capability equivalence: also require specified typing, interface evolution, identity/lifecycle, interoperability and deployment flexibility. Allow competing systems their best idiomatic mechanisms; record extra implementation effort or unsupported capabilities instead of pretending equivalence.

Do not hide CORBA behind a lowest-common-denominator transport abstraction. Preserve its native strengths. Reuse transport-independent domain algorithms where appropriate.

### B. Language and runtime

Run actual C++ and Java servers, not just Java clients. Compare C++ CORBA vs Java CORBA, C++ REST vs Java REST, and within-language middleware comparisons. Add C++ client to Java CORBA server and Java client to C++ server; later mixed components. A Java ORB such as JacORB is a candidate requiring verification with the selected JDK and TAO. Java HTTP framework and JDBC driver remain open. A full framework comparison is separate from a minimal server comparison. Native C++ uses BCC64X, C++23, dynamic runtime and managed DLLs. Java has its own pinned reproducible toolchain, not a replacement for the native build contract. Record JIT warmup, GC, heap limits, concurrency and runtime configuration.

### C. Advanced C++ showcase (later, separate)

Use the same real data for hypergeometric probabilities and Monte Carlo deck draws, mana curve and constrained deck optimization, graph relations and similarity, numerical/statistical analysis, parallel processing, images/OCR and report generation. Candidate libraries include Boost.Math, Random, Multiprecision, Int128, Graph, MultiIndex, Unordered, Container, Asio, Beast, JSON, oneTBB, OpenMP, Eigen, OpenCV, Skia and PDF/report libraries. These are candidates, not newly approved dependencies. Validate mathematical models and distinguish explicit card relationships from inferred synergy. Advanced calculations may later become additional services without changing baseline measurements.

## Domain and workloads

Inspect the actual PostgreSQL schema and data before fixing contracts. Cards, printings and sets are the starting domain; images are conditional on actual availability. Freeze a dataset snapshot, schema, indexes, query plans where relevant and data checksums. Candidate operations: GetCard, GetPrintings, GetSet, GetSetCards, FindCards, bulk export and aggregated statistics. Specify types, ordering, pagination, missing values, errors, transaction and consistency semantics. Compare remote object navigation with value snapshots as distinct workloads; count all calls including cleanup. Avoid inventing data volume or schema fields.

Use reproducible seeded request traces, realistic distributions, hot/cold keys, small and large payloads, fan-out and batch operations. Include idle, steady load, bursts, saturation and endurance. Separate database-limited workloads from cached/in-memory middleware workloads. Validate results independently. Use a separate load generator when feasible, measure offered versus achieved load, errors and timeouts, and avoid coordinated omission. Equalize TLS/security, compression, connection reuse, caching, hardware and concurrency budgets; document intentional differences. Run cold startup, warmup and steady-state separately, repeat runs and report distributions and uncertainty.

## Measurement and evidence

- Correctness and successful throughput; p50/p95/p99 latency, timeout/error rates.
- CPU time per successful operation, working set/private memory, network bytes, DB calls and transferred rows.
- Measured energy per successful operation: integral of power over time divided by successful operations. Record idle baseline, measurement boundary and instrument accuracy; distinguish measured energy from modeled cost or carbon.
- Startup, warmup, deployment footprint and idle resource cost.
- Structural complexity: manual versus generated integration code, duplicate definitions, dependency graph, build/rebuild scope, binary duplication, changed artifacts and effort for controlled contract changes.
- Lifecycle and failure experiments: server restart, stale references, cancellation, partial failure, cleanup, concurrency, authorization and recovery. No claims of equivalent fault isolation without testing.
- Report Pareto tradeoffs rather than arbitrary aggregate rankings. Predefine acceptance criteria and retain raw results, exact commands, environment and source/package versions.

## Build and deployment principles

Follow current BuildEngine contracts and Tests bootstrap. Independent project configure, Ninja, BCC64X only for native C++, C++23, managed SDK, dynamic runtime and DLLs, exact package coordinates and complete transitive closure, Release/Debug separation, no PATH fallback. IDL generation belongs in CMake dependency graph; model shared stub/skeleton targets and explicit generated outputs. CMake creates integrated and distributed artifacts; runtime configuration determines activation and location. Do not copy historical fixed paths or static library assumptions. No package changes or Java installation implied by this concept. Verify actual ACE/TAO and Boost versions from the catalog at implementation time.

## Proposed stages and open decisions

1. Freeze requirements, inspect schema and source revisions, specify correctness oracle and workload.
2. Establish shared IDL DLL and cross-boundary type/reference tests; verify Java ORB interoperability.
3. Build direct reference and minimal C++/Java servers with equivalent contracts.
4. Implement load generator, independent validation and resource measurement.
5. Compare middleware and topology independently; perform controlled interface evolution and deployment changes.
6. Extend to advanced C++ calculations and visual/scientific demonstrations.
7. Publish reproducible results, limitations and architecture conclusions.

Open: exact domain contracts, Java JDK/ORB/framework, gRPC availability, collocation mode and security equivalence, reference ownership, energy instrumentation, hardware, dataset size, workload distributions, component boundaries and eventual project layout. These require explicit decisions before implementation. This document is a durable restart point; update it as decisions are approved, preserving the distinction between hypothesis, source observation and verified result.
