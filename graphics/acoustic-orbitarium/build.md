# Build Acoustic Orbitarium
Run from BuildEngine-Tests root under RAD Studio 13/BCC64X. The OpenAL package import library must be taken from the exact native Release or Debug producer, not Windows SDK or a second compiler.
**Bootstrap and validate the managed toolchain:**

```bat
cmake -P bootstrap/Bootstrap.cmake
```

**Configure Release with Ninja and the BuildEngine initial cache:**

```bat
cmake -S graphics/acoustic-orbitarium -B ../build/Test/acoustic-orbitarium/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/acoustic-orbitarium/Release
```

**Compile the native application:**

```bat
cmake --build ../build/Test/acoustic-orbitarium/Release/cmake --parallel 4
```

**Execute the registered CTest checks:**

```bat
ctest --test-dir ../build/Test/acoustic-orbitarium/Release/cmake --output-on-failure
```

**Install the executable and exact runtime closure:**

```bat
cmake --install ../build/Test/acoustic-orbitarium/Release/cmake
```

**Launch the interactive showcase:**

```bat
..\build\Test\acoustic-orbitarium\Release\acoustic-orbitarium.exe
```
Headless CTest never requires speakers. Click to enable actual audio after GUI launch. Use distinct Debug paths and matching native packages.
**[not verified]** The application and its sound playback are not yet accepted under BCC64X.

## Explicit physical-device regression

Run separately from the headless CTest, after installation. Use one process per backend because OpenAL initializes backend selection once per process. The diagnostic log is appended in the working directory.

```bat
set ALSOFT_DRIVERS=wasapi
```

Run the audio playback verification and wait for it to finish.

```bat
start "" /wait ..\build\Test\acoustic-orbitarium\Release\acoustic-orbitarium.exe --verify-audio
```

Select the OpenAL Soft DSOUND backend for the next process.

```bat
set ALSOFT_DRIVERS=dsound
```

Run the audio playback verification and wait for it to finish.

```bat
start "" /wait ..\build\Test\acoustic-orbitarium\Release\acoustic-orbitarium.exe --verify-audio
```

Select the OpenAL Soft WINMM backend for the next process.

```bat
set ALSOFT_DRIVERS=winmm
```

Run the audio playback verification and wait for it to finish.

```bat
start "" /wait ..\build\Test\acoustic-orbitarium\Release\acoustic-orbitarium.exe --verify-audio
```

Clear the explicit OpenAL Soft backend selection.

```bat
set ALSOFT_DRIVERS=
```

Read the diagnostic log.

```bat
type acoustic-orbitarium-diagnostic.log
```
