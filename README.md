# FR1-VOCAL RACK

Plugin VST3 de procesado vocal (rack de 7 módulos) hecho con JUCE 8, C++17 y CMake.

## Compilar en Windows

Requisitos: Visual Studio 2022 (carga de trabajo "Desarrollo para escritorio con C++"), CMake 3.22+ y Git.

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

El VST3 se genera en `build\FR1VocalRack_artefacts\Release\VST3\` y se copia a `C:\Program Files\Common Files\VST3\` si tienes permisos.
