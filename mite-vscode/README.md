# Mite Language for VS Code

**Mite is now powered by Luau 0.748 (Roblox's language)**, not Lua 5.5. This
extension gives `.mite` files Luau syntax highlighting plus commands that run
them with the Luau-based `mite.exe`.

## Install

For end users, just double-click `..\setup-mite.cmd` — it installs this
extension, adds `mite` to PATH and registers double-click running of `.mite`
files. For development, rebuild and reinstall manually:

```bat
python C:\Users\LocalAdmin\AppData\Local\Temp\opencode\build_mite_vsix.py
"C:\Users\LocalAdmin\AppData\Local\Programs\Microsoft VS Code\bin\code.cmd" --install-extension C:\Users\LocalAdmin\Documents\Mite\mite-language-0.1.0.vsix --force
```

Open a new VS Code window. The **Mite Dark (Luau)** theme is already set in
user settings.

## Run a `.mite` file

- Press **Ctrl+F5** in a `.mite` file, or
- right-click the editor / file in Explorer → **Mite: Run File**, or
- click the ▶ play button in the editor title bar.

Output appears in a **Mite** integrated terminal. Other commands:

| Command | What it does |
| --- | --- |
| `Mite: Run File` | Runs the current `.mite` file with `mite.exe` |
| `Mite: Run Selection` (`Ctrl+Alt+R`) | Runs selected lines as a temporary `.mite` script |
| `Mite: Analyze File` | Runs `mite-analyze.exe` (Luau type checker) |
| `Mite: Open REPL` | Starts the interactive Luau interpreter |

The interpreter paths are settings: `mite.interpreterPath` and
`mite.analyzerPath`. `setup-mite.cmd` writes the correct absolute paths for
your installation into VS Code user settings automatically. The VSIX defaults
are the bare commands `mite` / `mite-analyze`, for users who add the runtime to
PATH themselves.

## Runtime

Runtime binaries live in `C:\Users\LocalAdmin\Documents\Mite\mite-runtime`:

- `mite.exe` — Luau CLI, patched to look for `*.mite` / `init.mite` instead of
  `*.luau` / `init.luau` (so `require("./mod")` loads `mod.mite`)
- `mite-analyze.exe` — Luau type checker, same patch
- `mite-compile.exe` — bytecode compiler
- original `luau*.exe` files kept alongside for reference

The old Lua 5.5-based interpreter is preserved as
`lua-master\mite-lua55.exe`; the source tree in `lua-master` is legacy.

## Syntax

The grammar is the official
[Luau TextMate grammar](https://github.com/JohnnyMorganz/Luau.tmLanguage/blob/main/Luau.YAML-tmLanguage)
adapted to `source.mite` / `.mite`, plus Mite-only keywords (`global`, `goto`,
`::label::`, `<const>`, `class`, `struct`, access labels, `super`). Luau features
such as `+=`, `continue`, type annotations, type aliases and string interpolation
now **execute**, not just highlight. `class` / `struct` declarations are expanded
by the rebuilt Mite interpreter into Luau tables and metatables, so inheritance
and constructors work at runtime, not only in the editor. See
`highlight-demo.mite`.
