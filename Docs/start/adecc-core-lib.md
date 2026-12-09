# adecc-core-lib — Test area

[TOC]

Independent C++23/BCC64X projects using the separately licensed header-only adecc-core-lib. This is a documentation category, not a physical source directory or a combined CMake project.

| Test | Scope | Build |
| --- | --- | --- |
| [Structural Tuple Projection Tests](/docs/ProjectionTest/Description.md) | Compile-time structural plans, multiple mappings, ownership and lazy ranges | [Build and CTest](/docs/ProjectionTest/build.md) |
| [Generator and Range Tests](/docs/GeneratorTest/Description.md) | Move/copy semantics, coroutine lifetime, tuple and map pipelines | [Build and CTest](/docs/GeneratorTest/build.md) |
| [C++ Domain Policy Acceptance Suite](/docs/PolicyTest/Description.md) | IBAN, SEPA, dates, amounts, VAT and negative policy tests | [Build](/docs/PolicyTest/build.md) |
| [CompareTest](/docs/CompareTest/Description.md) | Parallel geographic file processing and optimized I/O | [Build](/docs/CompareTest/build.md) |
| [Database overview](/docs/database/README.md) | Shared logical database algorithms | [Shared tests](/docs/database/common/README.md) |
| [PostgreSQL](/docs/database/postgre/Description.md) | Native queries, transactions, output ranges | [Build](/docs/database/postgre/build.md) |
| [SQL Server](/docs/database/mssql/Description.md) | ODBC queries and logical database tests | [Build](/docs/database/mssql/build.md) |
| [MariaDB](/docs/database/mariadb/Description.md) | Native Connector/C and logical database tests | [Build](/docs/database/mariadb/build.md) |

The generator tests need no database. Live database tests require an isolated BuildEngineTest database. Existing project paths and installation locations are unchanged.

[adecc-core-lib license notice](/docs/ADECC_CORE_LIB_NOTICE.md)
