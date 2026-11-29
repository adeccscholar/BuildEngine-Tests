# WinRT Observatory — dependency evidence

Direct BuildEngine-managed package coordinates:

| Package | Active version | Role |
| --- | --- | --- |
| cppwinrt | 3.0.260818.1 | Managed Windows Runtime projection tool contract |
| winmd | 0f1eae3b | Metadata reader dependency |

Actual executable functionality uses the built-in Windows combase.dll
WinRT ABI and Win32/common-controls display (comctl32.dll). This source does not yet consume
generated C++/WinRT projections. No independent DLL from cppwinrt is
claimed as an OS runtime dependency. Final runtime SBOM must be
determined from PE scanning and the installed BuildEngine lock.

**[not verified]** Binary import closure pending native build.
