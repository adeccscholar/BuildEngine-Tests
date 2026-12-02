# Build OpenCV Barcode Vision

## Purpose and build contract

This application is a standalone Windows x64 C++23 showcase compiled with Embarcadero BCC64X (Clang) through the BuildEngine Ninja/CMake toolchain. Its primary purpose is to demonstrate the cooperation of **OpenCV 5.1, ZXing-C++ 3.1.1, Zint 2.16.0, Dear ImGui and SDL2**, not to substitute bundled image processing, barcode readers, OCR engines or unrelated host SDK libraries. The program is built against installed, independently managed BuildEngine packages; active versions are selected exclusively from `admin/build-libraries.xml`. The test is executable without a camera, network connection or separately downloaded test fixture.

**Working directory:** the root of the `BuildEngine-Tests` checkout, normally `D:\local\embarcadero\test_v3\tests`. Use a Windows terminal with the BCC64X environment already initialized. Run each command as **one complete line**; every code block contains exactly one copyable command. Do not merge Release and Debug caches.

## 1. Prepare the installed toolchain

Bootstrap the existing BuildEngine test-toolchain integration. It reads the installed C++Builder tools and configures the native CMake startup cache. It does not download another compiler or install a fallback SDK.

```bat
cmake -P bootstrap/Bootstrap.cmake
```

## 2. Configure Release

Run a fresh CMake configuration for the individual showcase. The initial cache file supplies the BCC64X toolchain, while `BUILDENGINE_CONFIGURATION` selects matching Release import libraries and DLLs from the managed packages. The install prefix is intentionally separate from the compiler's `cmake/runtime` build output.

```bat
cmake -S graphics/opencv-barcode-vision -B ../build/Test/opencv-barcode-vision/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/opencv-barcode-vision/Release
```

If configuration reports a missing package, CMake target, import library or traineddata file, correct that package in BuildEngine and rerun configuration. Do not silence `find_package` failures or link a system-installed substitute.

## 3. Build Release and stage native DLL dependencies

Compile the application with four parallel Ninja jobs. The shared `adecc_test_install(... RUNTIME_CLOSURE ...)` infrastructure also resolves the recursive PE import closure from declared package roots and stages only the verified DLLs required by this executable. An unmanaged DLL is a build failure, not a reason to copy an entire SDK.

```bat
cmake --build ../build/Test/opencv-barcode-vision/Release/cmake --parallel 4
```

After a successful build the **build-tree executable** is located under `../build/Test/opencv-barcode-vision/Release/cmake/runtime/opencv-barcode-vision/`. This executable is not necessarily the same file as the separately installed application.

## 4. Run the headless integration test

The CTest test name is `OpenCVBarcodeVisionNative`. It uses the real native libraries and prints structured `SHOWCASE|CHECK` and `SHOWCASE|RESULT` evidence. A PASS should be accepted only if the process exits successfully and the actual recognition assertions pass.

```bat
ctest --test-dir ../build/Test/opencv-barcode-vision/Release/cmake --output-on-failure
```

The same verification can be invoked without CTest on the staged build-tree executable:

```bat
..\build\Test\opencv-barcode-vision\Release\cmake\runtime\opencv-barcode-vision\opencv-barcode-vision.exe --verify
```

**What is checked:** ZXing-C++ with its external Zint backend generates actual EAN-13 and QR bitmap pixels. The native OpenCV 5.1 barcode and QR detectors then independently decode those pixels. The expected text must match the OpenCV result; successful image generation alone is not sufficient.

## 5. Install the verified executable

Install the application and its staged runtime DLL closure into the configured `Release` application directory. This is a separate step: recompiling in the CMake build directory does **not** automatically replace an earlier installed executable.

```bat
cmake --install ../build/Test/opencv-barcode-vision/Release/cmake
```

Launch the **installed** interactive application:

```bat
..\build\Test\opencv-barcode-vision\Release\opencv-barcode-vision.exe
```

The GUI offers EAN-13 and QR modes, editable payload generation, and PNG/JPEG file import. It reports the actual OpenCV decoded text, a detection overlay and processing time. Imported files are not treated as a synthetic round-trip assertion.

## 6. Optional Debug variant

Debug is a fully separate configuration and must resolve Debug package import libraries, never Release artifacts. The package catalog still selects the same active *versions*; the configuration changes the corresponding binary variants and their runtime dependencies.

```bat
cmake -S graphics/opencv-barcode-vision -B ../build/Test/opencv-barcode-vision/Debug/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Debug -DBUILDENGINE_CONFIGURATION=Debug -DCMAKE_INSTALL_PREFIX=../build/Test/opencv-barcode-vision/Debug
```

```bat
cmake --build ../build/Test/opencv-barcode-vision/Debug/cmake --parallel 4
```

```bat
ctest --test-dir ../build/Test/opencv-barcode-vision/Debug/cmake --output-on-failure
```

```bat
cmake --install ../build/Test/opencv-barcode-vision/Debug/cmake
```

```bat
..\build\Test\opencv-barcode-vision\Debug\opencv-barcode-vision.exe
```

## 7. Diagnosing stale builds or failed recognition

Reconfigure after changing an active library version, a package's CMake export, the showcase's direct dependencies, or the BuildEngine runtime-closure rules. Always check whether you started the `cmake/runtime` executable or the **installed** executable before investigating apparently unchanged behavior. Do not interpret successful compilation as proof that barcode decoding, OCR model initialization or the GUI works.

If the runtime closure rejects a DLL, investigate the original installed managed package root and its declared transitive dependencies. If CTest fails, preserve the exact `SHOWCASE|CHECK` diagnostics and native stack/compiler messages rather than masking detection failures with a different decoder or model.

**Validation status: [not verified].** The CMake commands follow the existing BuildEngine test layout and project configurations, but native BCC64X compilation, CTest execution and interactive behavior must be verified on the Windows host.

## 8. Enumerate and select webcams without opening them

The interactive application offers a dropdown of DirectShow video input devices, including available friendly names. The **REFRESH REGISTERED CAMERAS** action enumerates devices but does not open them, avoiding unnecessary delays on inactive inputs. Use **CONNECT SELECTED** to open the selected DirectShow index through the installed OpenCV `videoio` component. You can also supply a numeric index with **CONNECT BY INDEX**. A disconnected or disabled source may refuse to open; this is reported as a connection error, not silently redirected to a different camera.

For a machine with six registered devices where the first four are currently inactive, the UI is intended to let you select the fifth or sixth device directly, without trying the inactive devices sequentially. The actual indices and ordering must be confirmed on that machine. Windows may exclude fully disabled devices from enumeration, and reconnecting hardware can reorder indices.

Inspect the registered DirectShow inventory using the installed application. This operation only enumerates source names and device paths and does **not** open them:

```bat
..\build\Test\opencv-barcode-vision\Release\opencv-barcode-vision.exe --list-cameras
```

For a quick check before installation, the same diagnostic can be run from the build-tree runtime directory:

```bat
..\build\Test\opencv-barcode-vision\Release\cmake\runtime\opencv-barcode-vision\opencv-barcode-vision.exe --list-cameras
```

In the GUI, select **EAN-13 / UPC barcode** or **QR Code**, connect a camera and enable **Scan live frames**. A live SDL2 image displays frames captured by OpenCV and overlays any detector-supplied barcode boundaries. If a device stops returning frames repeatedly, the stream is released with a visible diagnostic. Use **DISCONNECT** before switching to another physical capture source; selecting a new device or running a file-based test also releases the previous capture.

The existing `--verify` remains camera-independent. It generates known barcode fixtures with managed ZXing/Zint and requires native OpenCV to decode them. The new `--list-cameras` is a diagnostic rather than an automated availability test.

**[not verified]** DirectShow enumeration and live camera behavior must be tested on the BCC64X Windows host.

## 9. Read-once camera recognition and stable result visibility

The live scanner does not re-decode a confirmed QR or barcode while its region remains tracked in the video. The initial successful OpenCV decoding result activates a local grayscale template tracker. The camera may continue streaming without repeatedly running the expensive QR/linear decoding algorithm. The green frame follows the tracked region. The recognized text stays available in **Last confirmed reading (retained)**, even after the symbol disappears and scanning is enabled for the next symbol.

To begin scanning a new code manually, click **RESET / SCAN NEXT**. Otherwise the tracker waits for five consecutive captured frames without a satisfactory image match before permitting a new decode. The 180 ms recognition interval applies only when no code is currently tracked. Switching recognition modes, selecting another webcam and disconnecting also release the tracking state.

The `--verify` CTest includes an additional synthetic-camera regression: a recognized QR must remain tracked through twelve identical input frames without re-decoding; the tracker must subsequently release it when the code is removed. The video capture and UI still require testing on the actual Windows camera. **[not verified]** until native test evidence is available.

## 10. Choose the symbology and verify book ISBNs

The **Detection format** combo box defaults to automatic scanning. OpenCV 5.1 handles QR and linear EAN/UPC decoding first, followed by ZXing-C++ for additional supported formats. Choosing a concrete entry restricts scanning to that library format; this is especially useful for Codabar, Code 39/93/128, ITF, Data Matrix, PDF417, Aztec, additional QR variants and ISBN. Only formats reported readable by the exact installed ZXing build are listed.

Most printed book barcodes encode an ISBN-13 as EAN-13 with prefix `978` or `979`. The application verifies the EAN check digit before assigning ISBN semantics, and it computes the corresponding ISBN-10 only for valid `978` ISBN-13 numbers. For example, the ISBN-13 `9780306406157` corresponds to ISBN-10 `0306406152`. A `979`-prefixed ISBN-13 does not, in general, admit ISBN-10 conversion.

A selected format affects file scans and live camera scans. Changing the format resets the current tracking lock so the code may be decoded under the new filter. The last successfully decoded data remains visible independently in the retained reading area. To test the selection without camera access, run the normal CTest command described above: `--verify` includes a ZXing-readable catalog check, selected-format QR test and real ISBN-13 EAN barcode check. The producer's installed format list, not this documentation, determines the exact entries shown on your machine.

**[not verified]** The full format list and ISBN test results require execution with the installed BCC64X ZXing-C++ package.

## 11. ISBN REST book metadata and cover retrieval

The selected ISBN is available immediately after detection. By default **Auto lookup after confirmed ISBN** launches exactly one asynchronous request for a new, valid ISBN; the live scanner and retained reading continue independently. Uncheck this option for manual-only lookup, enter an ISBN-13 with or without punctuation and click **LOOK UP BOOK**. The application normalizes punctuation, verifies the 978/979 prefix and EAN-13 checksum before opening a network connection. Open Library and Google Books are consulted in that order. The source, title, publisher, author and optionally a downloaded and decoded cover are displayed in a separate results section. The **COPY CATALOG LINK** control copies the catalog URL for external inspection.

The application uses the active **curl 8.23.0**, **nlohmann-json 3.12.0** and OpenCV image-decoding interfaces. BuildEngine's existing installed OpenSSL and zlib packages supply libcurl's transitive runtime. All dependencies are declared and staged via the regular managed package closure. The HTTPS request verifies certificate and host, is size limited, and never follows an arbitrary server redirect. Unavailable book metadata and cover images are explicit outcomes, not recognition failures.

The following command queries the exact ISBN provided for acceptance and outputs the live REST result, including the catalog name, matched book metadata and cover availability. It is an online diagnostic and may return a nonzero exit status even for a valid ISBN if neither public catalog contains that edition.

```bat
..\build\Test\opencv-barcode-vision\Release\cmake\runtime\opencv-barcode-vision\opencv-barcode-vision.exe --lookup-isbn 978-3-6967-1009-5
```

Once the application has been installed, the corresponding command is:

```bat
..\build\Test\opencv-barcode-vision\Release\opencv-barcode-vision.exe --lookup-isbn 978-3-6967-1009-5
```

The known publisher reference for this edition is https://buchshop.bod.de/die-antwort-klingt-richtig-volker-hillmann-9783696710095 . It establishes that this is a real title even if a public REST catalog returns no entry; it is not a hardcoded lookup fallback. The offline `--verify` also checks that this ISBN corresponds mathematically to ISBN-10 `3696710091`.

**[not verified]** The new libcurl / nlohmann JSON BCC64X integration and remote metadata/cover results must be tested on the Windows host.

## 12. OpenSSL transitive DLL closure for ISBN HTTPS

The managed curl 8.23.0 package uses OpenSSL 3.5.9, which declares Brotli 1.2.1 and Zstandard 1.5.7 as transitive runtime dependencies. The OpenCV Barcode Vision runtime-closure contract explicitly includes the active `brotli` and `zstd` package roots so that `libbrotlidec.dll` and any required peer DLLs are resolved from their installed managed locations. The PE closure remains strict: no DLL is copied from an arbitrary host directory, and unresolved imports still fail the build. This correction affects runtime staging only; it does not change barcode decoding or ISBN REST lookup semantics.

Reconfigure after updating the CMake file so that `opencv-barcode-vision.runtime-roots.txt` includes the new managed roots:

```bat
cmake -S graphics/opencv-barcode-vision -B ../build/Test/opencv-barcode-vision/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/opencv-barcode-vision/Release
```

Then build again:

```bat
cmake --build ../build/Test/opencv-barcode-vision/Release/cmake --parallel 4
```

**[not verified]** The corrected PE closure must be executed on the Windows BCC64X host.

## 13. HTTPS certificate validation and network timeouts

The application explicitly enables libcurl's native Windows CA store option for the OpenSSL backend while retaining certificate and hostname verification. This addresses the earlier `SSL peer certificate or SSH remote key was not OK` result, which indicated an unverifiable certificate chain rather than an absent ISBN. Open Library's network operation is limited to three seconds, after which Google Books is tried. The independent diagnostics distinguish connection timeout, TLS failure, HTTP error and no exact ISBN match.

After updating the sources, rebuild the existing Release tree:

```bat
cmake --build ../build/Test/opencv-barcode-vision/Release/cmake --parallel 4
```

Run the same exact ISBN against both live providers and inspect their individual status fields:

```bat
..\build\Test\opencv-barcode-vision\Release\cmake\runtime\opencv-barcode-vision\opencv-barcode-vision.exe --lookup-isbn 978-3-6967-1009-5
```

If the native Windows trust store lacks the CA for a TLS-intercepting corporate proxy, certificate validation will continue to fail deliberately. Correct the Windows certificate deployment rather than disabling `CURLOPT_SSL_VERIFYPEER` or `CURLOPT_SSL_VERIFYHOST`. Likewise, a timeout alone never proves a catalog has no record. **[not verified]** Native provider responses are not asserted until this command has run successfully on the actual Windows host.

## 14. Handling Open Library timeout and Google Books HTTP 429

A `Network timeout` from Open Library does not mean that an ISBN is unlisted. The current connection timeout is 1.5 seconds and the total request timeout is three seconds. After a timeout, the application temporarily skips new Open Library requests for 60 seconds. Google Books HTTP 429 is reported as an explicit rate-limit status, with a cooldown determined by the numeric `Retry-After` header when available, or a conservative 300-second fallback.

The application caches exact book matches for 24 hours and unavailable/error responses for ten minutes, keyed by ISBN. Repeated scans of an already recognized barcode do not initiate repeated lookups. The cache and provider cooldowns are process-local and are cleared by restarting the program. This prevents accidental hammering during one session but does not override external API quotas. No request retries are performed on HTTP 429.

Run the single-line lookup diagnostic after rebuilding:

```bat
cmake --build ../build/Test/opencv-barcode-vision/Release/cmake --parallel 4
```

```bat
..\build\Test\opencv-barcode-vision\Release\cmake\runtime\opencv-barcode-vision\opencv-barcode-vision.exe --lookup-isbn 978-3-6967-1009-5
```

If the Google Books service continues to return 429 after its requested cooldown, check the provider's quota and access policy rather than disabling TLS or retrying repeatedly. An unsuccessful public REST lookup must never overwrite or contradict an independently verified publisher record. **[not verified]** The revised policy requires local Windows execution.


## Retail product lookup

After launching the showcase, enable **Auto lookup retail products (Open Food Facts)** and scan a retail barcode with a valid GTIN. A separate product information window opens. Disable the checkbox to keep arbitrary barcode scanning local. The **PRODUCT INFORMATION** button reopens the most recent result, and **RETRY PRODUCT LOOKUP** allows an explicit retry. The existing offline CTest verification includes the `product-gtin-metadata` check; a live catalog response and product image are not required for this test.
