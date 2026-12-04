# StackBuilder dependency closure regression

This is a standalone BCC64X C++23 console test of
`BuildEngine-Common/src/StackDependencyResolver.h`. It tests five cases:
shared transitive version, explicit selection precedence, explicit/transitive
version conflict, incompatible transitive versions, and immediate parent
provenance on a nested dependency path.

The test does not run PostgreSQL, alter XML, generate ZIPs or change FSM state.

From the BuildEngine-Tests checkout in the RAD Studio Developer Command Prompt:

```bat
cmake -S StackDependencyResolver -B ../build/Test/StackDependencyResolver/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/StackDependencyResolver/Release
```

```bat
cmake --build ../build/Test/StackDependencyResolver/Release/cmake
```

```bat
ctest --test-dir ../build/Test/StackDependencyResolver/Release/cmake --output-on-failure
```

```bat
cmake --install ../build/Test/StackDependencyResolver/Release/cmake
```

Only the managed `pugixml/1.16/include` include root is added for the
catalog header; it does not guess any nested include directory. No
additional package or system compiler is selected.
