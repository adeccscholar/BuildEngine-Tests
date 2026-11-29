# Windows Runtime Observatory — Native WinRT Activation Laboratory

## Purpose and architecture

This independent C++23/BCC64X showcase makes the **actual Windows Runtime
activation ABI** visible rather than substituting COM mocks or decorative
Windows-themed graphics. The native Win32 UI creates a multithreaded WinRT
apartment through `RoInitialize(RO_INIT_MULTITHREADED)`, constructs true
`HSTRING` class identifiers, requests `IActivationFactory` through
`RoGetActivationFactory`, and uses `RoActivateInstance` to create
Windows Runtime objects.

Three classes are exercised: `Windows.Globalization.Calendar`,
`Windows.Data.Json.JsonObject` and
`Windows.Foundation.Collections.PropertySet`. For each instance,
`IInspectable::GetRuntimeClassName`, `GetIids` and `GetTrustLevel`
report actual runtime metadata, with elapsed wall-clock microseconds.
R refreshes the results. No fake test data or simulated success values
are displayed.

## Runtime boundary

The program deliberately declares only the minimal standard COM/WinRT
ABI signatures it needs and dynamically obtains the official functions
from the Windows OS `combase.dll`. It does **not** include missing
Windows Kits `roapi.h`, `roerrorapi.h`, `winstring.h`, ATL, WRL or TAEF;
it does not load unmanaged third-party binaries.

BuildEngine `cppwinrt@3.0.260818.1` is a separately managed C++/WinRT
**projection generator/tool**, and `winmd` is its managed metadata
dependency. This first showcase is an ABI consumer, **not yet a
generated C++/WinRT projection consumer**. A later projection test
requires a version-pinned generated projection and explicit source
metadata; it must not silently acquire them from an installed SDK.

The output is a functional diagnostics observatory, not the
`DirectX` gaming showcase. It presents live WinRT class results with
a dark Windows UI and does not claim to exercise notifications,
devices or capability-restricted UWP APIs.

## Verification

The console companion also verifies an HSTRING round-trip containing an embedded NUL code unit, then executes the same activation probes, prints
`WINRT|CLASS`, `SHOWCASE|CHECK` and `SHOWCASE|RESULT` records,
and returns nonzero if any instance fails, if its runtime name is
empty, or if it exposes no inspectable interfaces. The UI refreshes
on R without restarting its apartment.

**[not verified]** Native BCC64X build and Windows Server 2025
execution have not been performed in this development session.
Class availability and expected interface enumeration remain
runtime acceptance criteria, not predeclared successes.
