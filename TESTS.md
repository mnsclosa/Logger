# Testes automatizados

Este projeto inclui uma suite de testes em C++20 sem dependencias externas.
Ela foi pensada para rodar no Windows e no Linux usando CMake/CTest.

## Windows

Com CMake instalado:

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

Ou direto pelo MSBuild do Visual Studio:

```powershell
msbuild LoggerTests.vcxproj /p:Configuration=Debug /p:Platform=x64 /m
.\x64\Debug\LoggerTests.exe
```

## Linux

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

## O que a suite cobre

- valores padrao e setters do `Logger`;
- validacao de enums e conversores;
- filtro de niveis com `ShouldLog`;
- escrita em arquivo de log;
- mensagens curtas, longas e sem quebra de linha;
- comandos de timer;
- override do caminho do arquivo de log;
- gravacao e aplicacao de parametros via `LoggerFileControl`.
