# Mite patches to Luau 0.748

This folder is a copy of the upstream Luau 0.748 source tree with the Mite
language extensions applied. Mite is **Luau underneath**: the parser, VM,
analyzer, and compiler are stock Luau except for the changes below.

## What was changed

| File | Change |
| --- | --- |
| `CLI/src/MiteSyntax.cpp` (new) | Source expansion pass that turns `class` / `struct` declarations into analyzer-safe plain Luau (`Name = setmetatable(Name, ...) :: any`, dot functions with explicit `self`, generated constructors, `super`, etc.). |
| `CLI/include/Luau/MiteSyntax.h` (new) | Public `Mite::applySyntax(source)` declaration. |
| `CLI/src/Repl.cpp` | Runs `Mite::applySyntax()` before compiling scripts, `loadstring`, REPL input, and `require`d files; registers the native globals `input(prompt?)` and `wait(duration?)`; uses `.mite` history and path strings. |
| `CLI/src/ReplRequirer.cpp` | Applies the same expansion when loading required modules. |
| `CLI/src/Analyze.cpp` | Applies the expansion before type checking. |
| `CLI/src/Compile.cpp` | Applies the expansion before bytecode compilation. |
| `CLI/src/VfsNavigator.cpp` | Adds `.mite` / `init.mite` as resolvable module suffixes. |
| `CLI/src/FileUtils.cpp` | Treats `.mite` like `.lua` where file extensions are inspected. |
| `Analysis/src/EmbeddedBuiltinDefinitions.cpp` | Declares `input(prompt: string?): string` and `wait(duration: number?): number` for the analyzer so `--!strict` accepts them. |

No Roblox engine globals (`game`, `Instance`, `task`, …) are added. `input()`
is a plain global function that reads one line from stdin, strips the trailing
newline, and returns `""` at EOF. `wait(duration)` sleeps for that many seconds
and returns the elapsed time; it provides Roblox-style delays without the
Roblox engine.

## Building on Windows

The released binaries are fully static and were built with MSYS2 UCRT64 GCC
plus CMake/Ninja:

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;' + $env:PATH
cmake -S . -B build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_EXE_LINKER_FLAGS=-static
cmake --build build --target Luau.Repl.CLI Luau.Analyze.CLI Luau.Compile.CLI
```

The resulting `luau.exe`, `luau-analyze.exe`, and `luau-compile.exe` are copied
to `../mite-runtime/` as `mite.exe`, `mite-analyze.exe`, and
`mite-compile.exe` by `../patch-runtime.py`.

The class/struct feature is implemented as a built-in source expansion pass
compiled into the CLI — it is not an external transpiler, and no binary
patching of compiled `.luau` files is used.
