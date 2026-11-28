# Mite project — handoff overview for Claude

Purpose: catch up on everything done so far. Read this before making changes.
Last updated: 2026-11-28 (v0.3.0 release prep).

## 1. Project summary

"Mite" is a small scripting language implemented as a thin syntax layer over **Luau 0.748**.
The runtime lives in `C:\Users\LocalAdmin\AppData\Local\Temp\opencode\Mite-Language`.

Hard constraints still in force:

- Stay Luau-0.748-based. Do **not** add Roblox engine APIs (`game`, `Instance`, `task`, etc.).
- No external preprocessor: Mite syntax is rewritten in memory by `Mite::applySyntax()`.
- Website is static HTML/CSS + minimal vanilla JS, no build step, truthful content only,
  installer link stays `downloads/MiteInstaller.exe`.
- No invented versions, benchmarks, or testimonials. Changelog uses real commit dates/hashes;
  the VSIX is labeled `0.1.0` from `mite-vscode/package.json`.
- Do not push, tag, rewrite history, or commit generated runtime EXEs. The tracked
  `MiteInstaller.exe` is the one deliberate binary release artifact, rebuilt for v0.3.0.

## 2. Current repository state

- Repo: `https://github.com/timetemple/Mite-Language`
- Local path: `C:\Users\LocalAdmin\AppData\Local\Temp\opencode\Mite-Language`
- Branch: `main`, clean, **ahead 29**, **not pushed**
- No tags created. Tag `v0.3.0` is prepared but intentionally not created yet.
- Generated EXEs in `mite-runtime/` are ignored/untracked; rebuild locally with CMake/Ninja and
  `patch-runtime.py`. They were not committed.
- `MiteInstaller.exe` and `website/downloads/MiteInstaller.exe` are tracked and rebuilt with the
  current v0.3.0 payload. Both are identical.
- `CLAUDE_HANDOFF.md` exists both here in `Documents\Standardprojekt` and at the repository root.

### Release-prep commits (in order)

- `8bb28d2` 2026-11-28 — Add for-of list iteration
- `b3210d3` 2026-11-28 — Add frozen enum declarations
- `dd3c1af` 2026-11-28 — Add map, filter, and reduce globals
- `e70e3a0` 2026-11-28 — Document Phase 3 commits in changelog
- `b8b8be6` 2026-11-28 — Label current release as v0.3.0
- `9b71a0a` 2026-11-28 — Rebuild v0.3.0 installer with Phase 3 runtime
- `4a43738` 2026-11-28 — Document v0.3.0 installer rebuild
- Final commit — Add the current handoff document to the repository root

Earlier Phase 2 commits include `220881f`, `714d51d`, `18790c8`, `b088a21`, and `de9a6a3`.

## 3. Work completed

### 3.1 Phase 1 — syntax layer

Implemented in `mite-runtime-src/CLI/src/MiteSyntax.cpp` and expanded before Luau compiles:

- `class` / `struct` declarations, fields, methods, constructors, and `__kind`.
- Single inheritance with `class Dog < Animal`.
- **`super:init(name)` is fixed**: it is rewritten to `super.init(self, name)`. The older
  workaround `super.init(self, name)` still works.
- Generated per-class/self types: under `--!strict`, `self` is typed, so `self.nmae` is an
  analyzer error. Subclasses copy parent members into their generated type.
- Colon-style `super:method(args)` calls, operator overloading, `static`, `override`,
  `abstract`, and explicit `function Name:destroy()` destructors.
- `pass` as a statement-boundary no-op; strings, comments, `password`, and `bypass` are untouched.
- `public:`, `private:`, and `protected:` are accepted as **documentation-only** labels. No
  visibility or access enforcement was added.

### 3.2 Phase 2 — native globals and project hygiene

Native globals declared in `mite-runtime-src/Analysis/src/EmbeddedBuiltinDefinitions.cpp`
and registered in `mite-runtime-src/CLI/src/Repl.cpp`:

- `input(prompt?)` — reads one terminal line, returns `""` at EOF.
- `wait(duration?)` — sleeps and returns elapsed seconds; negative durations are clamped to zero.
- `range(n)`, `range(start, stop[, step])` — returns a real numeric Luau array with an
  `__iter` metamethod for generalized `for ... in`; zero step is an error.
- `len(x)`, `str(x)`, `int(x)`, `float(x)` — with readable runtime errors and strict analyzer
  declarations.

Local or global shadowing of builtins still works. Assigning to a builtin global is a warning
only (`BuiltinGlobalWrite`), with exit code 0.

### 3.3 Phase 3 — language features

#### for-of (`8bb28d2`)

- `for x of list do` and `for i, x of list do` expand to `__MiteForOf(...)` then Luau
  generalized iteration. Semantics are 1-based and stop at the first `nil`, like `ipairs`.
- `for ... in` is untouched. `of` is **not** reserved globally: strings, comments, and variables
  named `of` keep working. `do` may be on the next line.
- Dictionaries still use `for key, value in pairs(dict) do`.
- `__MiteForOf` is a hidden generic helper with strict declarations, so `range(5)` and typed
  arrays infer element types. Invalid operands report
  `Mite: 'for ... of' expects an array/table, got <type> (line N)`.

#### enum (`b3210d3`)

- `enum Name { A, B = 5, C }` expands to a frozen Luau table plus a hidden number alias and a
  read-only table annotation.
- Values auto-increment C-style from the previous value; trailing commas are allowed; duplicate
  names raise a clear Mite error.
- Expansion keeps the original line count: generated code is on the first line and remaining
  declaration lines are blanked.
- `Color.Reed` is an analyzer error under `--!strict`. Comparisons and `Color`-typed parameters
  do not produce false errors.
- `enum` is recognized only at statement start followed by a name and `{`; variables and fields
  named `enum` keep working.

#### map / filter / reduce (`dd3c1af`)

- Added native globals `map(list, fn)`, `filter(list, fn)`, and `reduce(list, fn, init)` in
  `Repl.cpp` with generic analyzer declarations in `EmbeddedBuiltinDefinitions.cpp`.
- Wrong list or callback types are analyzer errors under `--!strict`.
- Scripts can define their own local or global `map`/`filter`/`reduce`. Global reassignment is
  legal and reports `BuiltinGlobalWrite` warnings.
- No comprehension syntax was added.

#### access labels

Skipped by decision. `public:`, `private:`, and `protected:` remain documentation-only; no
compile-time or runtime enforcement was added.

### 3.4 v0.3.0 release prep

- Version text says **v0.3.0** in `README.md`, `website/index.html`, and the
  `website/changelog.html` lede. The changelog explicitly says the tag has not been pushed yet.
- Runtime CLIs were rebuilt from current source with a clean CMake/Ninja build and copied via
  `patch-runtime.py`.
- `MiteInstaller.exe` was rebuilt with IExpress from the staging directory
  `C:\Users\LocalAdmin\Documents\Mite\` and copied to both tracked locations.
- Both installer copies and the staging original have SHA-256:
  `84C5EC175C90410C3E05EBACF9484814C423529928847DF3218479F949D3A59B`.
- The embedded CAB was extracted and all 14 payload files were confirmed. The bundled runtime
  hashes match the current repository runtime:
  - `mite.exe` `5AC09AE44A53ADEA862A4D48D7CDB4FCDF2856E34650BA8C1E6215CA12ECB8D8`
  - `mite-analyze.exe` `4180B0C1499600BC33D55A2E215DC8D79CD095236177CB2A7AF9689E271111BD`
  - `mite-compile.exe` `421ADC390E53AD6E60538B31582247C5E30C4AEBD50EC844BB127C849EBCB30A`
  - `mite-run-file.cmd` `FF940BDD72421BABE899D094AA589D3E5CC1D2F465871FD0336EA6994292667B`
- A combined Phase 3 script (`enum`, `range`, `filter`, `map`, `reduce`, and `for ... of`) run
  and analyzed cleanly with the **extracted** `mite.exe` and `mite-analyze.exe`.
- **Install/uninstall was not executed** in this session. Do not claim otherwise.

## 4. Verification performed after release prep

- Full harness: `TOTAL 69  PASS 69  FAIL 0`.
- All tests + examples sweep with both executables: `SWEEP TOTAL 81  PASS 81  FAIL 0`.
- `C:\Users\LocalAdmin\Documents\Mite\welcome.mite`: run and analyze exit 0.
- `C:\Users\LocalAdmin\Documents\MITE Test\test.mite`: run and analyze exit 0
  with `"Tester"` piped to stdin; prints `ALL FEATURE TESTS PASSED`.
- Website changelog includes the installer rebuild with real commit hash `9b71a0a` and date
  `2026-11-28`, plus the installer SHA-256.

## 5. Important gotchas

- Luau 0.748 has no singleton literal types: `type Color = 0 | 1 | 2` is a syntax error.
  Enums therefore use `type Color = number` plus a read-only table annotation.
- `table.freeze(...)` returns read-only properties, so the annotation must use
  `{ read Red: Color, ... }`, not `{ Red: Color, ... }`.
- Global reassignment of a builtin is only a warning; it must not become a hard error.
- The harness supports `-- expect: analyze-error line N` to assert the exact analyzer error
  line, and `-- expect: warning <text>` to assert a warning is present.
- `data.mite` in the external test folder calls `input()`, so automated runs must pipe a name
  to stdin.
- `write` can emit a UTF-8 BOM; strip `EF BB BF` before running `.mite` files.
- `assert(Vec2.__kind == "struct", ...)` breaks strict analysis; the external test prints the
  kind instead.
- IExpress EXEs contain a CAB at the first `MSCF` byte signature. Scanning for that signature,
  writing the remaining bytes to a `.cab`, and using `expand.exe -F:*` is a reliable extraction
  check.

## 6. Build and verification recipes

Build locally:

```powershell
$env:PATH='C:\msys64\ucrt64\bin;C:\msys64\usr\bin;'+$env:PATH
cmake.exe --build 'C:\Users\LocalAdmin\AppData\Local\Temp\opencode\luau-build-repo' --target Luau.Repl.CLI Luau.Analyze.CLI Luau.Compile.CLI --config Release --clean-first
python 'C:\Users\LocalAdmin\AppData\Local\Temp\opencode\Mite-Language\patch-runtime.py' 'C:\Users\LocalAdmin\AppData\Local\Temp\opencode\luau-build-repo'
```

Rebuild the installer:

```powershell
# Copy tracked payload files and mite-runtime\* into C:\Users\LocalAdmin\Documents\Mite\
# Then run from that directory:
iexpress /N mite-installer.sed
# Copy the resulting MiteInstaller.exe to the repo root and website\downloads\
```

Run the harness:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File 'C:\Users\LocalAdmin\AppData\Local\Temp\opencode\Mite-Language\tests\run_all.ps1' -Runtime 'C:\Users\LocalAdmin\AppData\Local\Temp\opencode\Mite-Language\mite-runtime'
```

External smoke test:

```powershell
"Tester" | & 'C:\Users\LocalAdmin\AppData\Local\Temp\opencode\Mite-Language\mite-runtime\mite.exe' 'C:\Users\LocalAdmin\Documents\MITE Test\test.mite'
& 'C:\Users\LocalAdmin\AppData\Local\Temp\opencode\Mite-Language\mite-runtime\mite-analyze.exe' 'C:\Users\LocalAdmin\Documents\MITE Test\test.mite'
```

## 7. Key file paths

- Runtime binaries (generated): `mite-runtime\mite.exe`, `mite-runtime\mite-analyze.exe`
- Syntax expansion: `mite-runtime-src\CLI\src\MiteSyntax.cpp` (`Mite::applySyntax()`)
- Native function implementations: `mite-runtime-src\CLI\src\Repl.cpp`
- Analyzer declarations: `mite-runtime-src\Analysis\src\EmbeddedBuiltinDefinitions.cpp`
- Test harness and tests: `tests\`
- Examples: `examples\`
- Language claims source of truth: `README.md`
- Website guides/changelog: `website\guides.html`, `website\changelog.html`
- Installer recipe: `mite-installer.sed`
- VS Code grammar: `mite-vscode\syntaxes\mite.tmLanguage.json`
- User test file: `C:\Users\LocalAdmin\Documents\MITE Test\test.mite`

## 8. Release steps (not performed)

The branch is clean and ahead 29 locally. Do not run these without explicit permission:

```powershell
$g='C:\Program Files\Git\bin\git.exe'
$w='C:\Users\LocalAdmin\AppData\Local\Temp\opencode\Mite-Language'
& $g -C $w push origin main
& $g -C $w tag -a v0.3.0 -m "Mite v0.3.0"
& $g -C $w push origin v0.3.0
```

Then on GitHub:

1. Open `https://github.com/timetemple/Mite-Language/releases/new`.
2. Choose the existing tag `v0.3.0`.
3. Title: `Mite v0.3.0`.
4. Paste release notes covering Phase 3 (for-of, enum, map/filter/reduce) and the rebuilt installer.
5. Attach `MiteInstaller.exe` from the repository root; verify its SHA-256 is
   `84C5EC175C90410C3E05EBACF9484814C423529928847DF3218479F949D3A59B`.
6. Publish the release. GitHub Pages deploys the updated website from `main` via
   `.github/workflows/pages.yml`.
