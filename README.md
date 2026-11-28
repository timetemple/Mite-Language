# Mite

![Deploy website](https://github.com/timetemple/Mite-Language/actions/workflows/pages.yml/badge.svg)

**Website:** https://timetemple.github.io/Mite-Language/ ·
**Repository:** https://github.com/timetemple/Mite-Language

Mite v0.3.0 is the current release. Mite is a scripting language powered by
**Luau 0.748** (Roblox's language).
Scripts use the `.mite` extension. Luau syntax such as `+=`, `continue`, type
aliases, type annotations and string interpolation executes on the Luau
runtime. Mite's built-in syntax expander (`MiteSyntax.cpp`) rewrites
`class` / `struct` declarations, `super:` calls and `pass` statements into
plain Luau text in memory before compilation. There is no external
preprocessor and no generated file to manage.

```lua
class Animal
  name: string = "unknown"

  function Animal:init(name: string)
    self.name = name
  end

  function Animal:speak()
    print(self.name .. " makes a sound")
  end
end

class Dog < Animal
  breed: string = "mixed"

  function Dog:init(name: string, breed: string)
    super.init(self, name)
    self.breed = breed
  end
end

local d = Dog("Rex", "lab")
d:speak()
```

`class Name < Base` supports single inheritance; `super` is available inside
methods. Parent methods can be called either as `super.method(self, ...)` or
with colon sugar, `super:method(...)`, which forwards `self` for you:

```lua
class Dog < Animal
  function Dog:init(name: string, breed: string)
    super:init(name) -- same as super.init(self, name)
    self.breed = breed
  end
end
```

`virtual` is documentation only: it marks an instance method that subclasses
may replace. `override` is checked: the method must use `:` with the owning
class name, and a parent class or ancestor must already declare that method
name. A bad `override` fails when the class is defined, with the class, method,
and line in the message. Plain redefinition without `override` is still
allowed.

```lua
--!strict
class Animal
  virtual function Animal:speak(): string
    return "sound"
  end
end

class Dog < Animal
  override function Dog:speak(): string
    local parent = super:speak()
    return `{parent}, woof`
  end
end
```

Abstract method declarations count as parent methods, so
`override function Circle:area()` can implement one. See
`examples/override.mite` and `tests/override.mite`.

An explicit `function Name:destroy()` adds a destructor. There is no GC hook:
call `object:destroy()` yourself. If both a class and its parent define
`destroy`, your code runs first and the parent's destructor is then called
automatically, so do not call `super:destroy()` from a destructor. After the
chain finishes, all fields are cleared and the object is sealed with a metatable
whose reads and writes raise `Mite: attempt to use destroyed object 'Name'`;
using the object again, including a second `destroy()` call, raises that error.
`rawget` and `rawset` bypass the guard.

```lua
--!strict
class Resource
  name: string = ""

  function Resource:destroy()
    print(`released {self.name}`)
  end
end

local resource = Resource()
resource.name = "buffer"
resource:destroy()
-- resource.name now raises: Mite: attempt to use destroyed object 'Resource'
```

See `examples/destroy.mite` and `tests/destroy.mite`.

`struct` uses the same syntax but sets `__kind = "struct"`. Fields
become defaults on `Name.fields`, methods live on `Name`, and `Name(...)` /
`Name.new(...)` construct instances. `public:`, `private:` and `protected:`
labels are accepted as documentation only; they do not change visibility or
access at runtime.

Under `--!strict`, Mite generates a type for each class and struct from its
declared fields and methods and uses it as the type of `self` inside methods.
Misspelled field or method names on `self` are therefore analyzer errors, and a
subclass's generated type includes its parent's fields and methods. **This is
an analyzer behavior change:** code that previously passed `--!strict` with an
undeclared `self` field will now fail analysis. Runtime behavior is unchanged,
and files without `--!strict` are not affected.

```lua
--!strict
class Person
  name: string = ""

  function Person:say()
    print(self.nmae) -- analyzer error: undeclared field
  end
end
```

Operator overloading uses the same colon methods inside `class` and `struct`
blocks. The generated self type still checks field names under `--!strict`:

```lua
--!strict
class Vec
  x: number = 0

  function Vec:init(x: number)
    self.x = x
  end

  function Vec:__add(other: any): any
    return Vec(self.x + other.x)
  end

  function Vec:__tostring(): string
    return `Vec({self.x})`
  end
end

print(Vec(1) + Vec(2)) -- Vec(3)
```

Supported metamethods are `__add`, `__sub`, `__mul`, `__div`, `__mod`,
`__idiv`, `__pow`, `__unm`, `__concat`, `__eq`, `__lt`, `__le`, `__tostring`,
`__len`, and `__call`. Subclasses inherit a parent's metamethods unless they
define their own: Luau raw-gets metamethods from the metatable instead of
following `__index`, so the expander copies them into the subclass table.
See `examples/operators.mite` and `tests/operator_inheritance.mite`.

Static fields and methods live on the class table. Use `static name: type =
value` and `static function Name.method(...)`, then access them through the
class name:

```lua
--!strict
class Counter
  static count: number = 0

  static function Counter.create(): any
    Counter.count += 1
    return Counter("item" .. tostring(Counter.count))
  end
end

local c = Counter.create()
print(c, Counter.count) -- item1, 1
print((c :: any).count) -- nil: statics are not instance fields
```

Under `--!strict`, `Counter.cnt` is reported as an unknown key. Subclasses
inherit statics, but instances do not expose them: an instance lookup for a
static name returns `nil`. A static method must be declared with `.` and the
owning class name; `static function Counter:create()` raises a clear
class-definition error. See `examples/static.mite` and `tests/static.mite`.

Use `abstract class Name` for a base class that cannot be constructed directly.
Inside it, declare required methods with `abstract function Name:method(...):
Type`. Abstract method declarations have no `end`; the generated self type
includes their signatures, so concrete methods can call them under
`--!strict`:

```lua
--!strict
abstract class Shape
  abstract function Shape:area(): number

  function Shape:describe(): string
    return `area={self:area()}`
  end
end

class Circle < Shape
  r: number = 0

  function Circle:init(r: number)
    self.r = r
  end

  function Circle:area(): number
    return 3 * self.r * self.r
  end
end

print(Circle(2):describe()) -- area=12
-- Shape() raises: Mite: cannot instantiate abstract class 'Shape' (line 2)
```

A concrete subclass must implement every inherited abstract method. If one is
missing, constructing the subclass fails with a message naming the missing
methods, for example `Mite: cannot instantiate class 'Partial' with missing
abstract methods: perimeter`. A subclass may itself be declared `abstract class`
and leave methods unimplemented. An `abstract function` inside a non-abstract
class is a clear class-definition error. See `examples/abstract.mite` and
`tests/abstract.mite`.

Mite also has native `input()` and `wait()` globals — Python-style input and
Roblox-style delay, but plain Luau syntax:

```lua
local name = input("What is your name? ")
print(`Hello, {name}!`)
wait(1)
```

`input()` writes the optional prompt, reads one line from the terminal, and
returns it as a string without the trailing newline (or `""` at EOF).
`wait(duration)` sleeps for `duration` seconds (negative values are treated as
zero) and returns the elapsed time. Unlike `task.wait()`, it is a plain global
and needs no Roblox engine — Roblox APIs such as `task`, `game`, and `Instance`
are not available in Mite. Both globals work in scripts, the REPL, and
`mite-analyze` under `--!strict`.

`range()` returns an array of numbers that works with Luau's generalized
iteration:

```lua
for i in range(3) do print(i) end       -- 0 1 2
for i in range(2, 5) do print(i) end    -- 2 3 4
for i in range(5, 0, -2) do print(i) end -- 5 3 1
```

`range(n)` covers `0..n-1`, `range(start, stop)` covers `start..stop-1`, and a
negative `step` counts down. A zero step is an error. `range()` builds a real
Luau array — a numeric-indexed table returned to the caller — rather than a
lazy iterator. These are plain globals, so a script can still declare its own
local `range`.

Mite also accepts Python-style list iteration:

```lua
local names: {string} = {"Ada", "Grace", "Linus"}

for name of names do
    print(name)
end

for i, name of names do
    print(`{i}: {name}`)
end
```

`for x of list do` and `for i, x of list do` expand to 1-based `ipairs` iteration
in memory before Luau compiles the script. Iteration stops at the first `nil`,
just like `ipairs`. For dictionaries, keep using Luau's `for key, value in
pairs(dict) do`. The `do` may be on the next line, and `of` is not a reserved
word: strings, comments, and variables named `of` are left alone. A non-table
operand produces a clear Mite error. Under `--!strict`, element types are
inferred from typed arrays and from `range(5)`. See `examples/for_of.mite`.

Mite also has C-style enums:

```lua
enum Color {
    Red,        -- 0
    Green = 5,  -- 5
    Blue,       -- 6
}

print(Color.Red, Color.Green, Color.Blue)
```

Members auto-increment from the previous value; trailing commas are allowed.
The generated table is frozen, so assigning to `Color.Red` fails at runtime.
Under `--!strict`, the enum members are read-only and `Color.Reed` is reported
as an unknown key, while `Color.Red == Color.Green` and passing `Color.Red` to
a parameter typed `Color` are valid. `enum` is only a declaration keyword at
statement start followed by a name and `{`; variables and fields named `enum`
keep working. See `examples/enum.mite`.

`len(x)` returns the byte length of a string, the element count of an array, or
the number of entries in a dictionary-style table:

```lua
print(len(""))            -- 0
print(len("hello"))       -- 5
print(len({1, 2, 3}))     -- 3
print(len({a = 1, b = 2})) -- 2
```

Other values produce a clear runtime error. Under `--!strict`, passing a number
is an analyzer error.

`str(x)` is just a shorter name for `tostring(x)`, including `__tostring`
metamethods:

```lua
assert(str(42) == "42")
assert(str(nil) == "nil")
```

`int(x)` truncates numbers toward zero and parses numeric strings. Invalid
strings and non-numeric values produce a clear error instead of `nil`:

```lua
assert(int(3.9) == 3)
assert(int(-3.9) == -3)
assert(int("42") == 42)
```

`float(x)` converts numbers and numeric strings to floating-point values
without truncating, and gives a clear error for invalid strings:

```lua
assert(float(3.9) == 3.9)
assert(float("-2.5") == -2.5)
```

`map(list, fn)`, `filter(list, fn)`, and `reduce(list, fn, init)` are native
globals for arrays:

```lua
local numbers: {number} = {1, 2, 3, 4}
local doubled: {number} = map(numbers, function(n: number): number return n * 2 end)
local even: {number} = filter(numbers, function(n: number): boolean return n % 2 == 0 end)
local total: number = reduce(numbers, function(a: number, n: number): number return a + n end, 0)
```

They return new arrays (`map` and `filter`) or one accumulated value
(`reduce`). Under `--!strict`, their signatures are generic: result and
callback types are checked, so wrong list or callback types are analyzer
errors. A script can still define its own local or global `map`, `filter`, or
`reduce`; overwriting a builtin global produces a `BuiltinGlobalWrite` warning
but remains legal. There is no comprehension syntax. See
`examples/map_filter_reduce.mite`.

`pass` is a no-op statement, useful as a placeholder in an empty block:

```lua
if ready then
    doWork()
else
    pass
end
```

It works on its own line or inline (`if x then pass end`). It is only
recognized at statement boundaries. Strings, comments, and identifiers such as
`password` or `bypass` are left untouched. All of these
builtins work in scripts, the REPL, and under `--!strict`; see
`examples/builtins.mite` for one program using them together.

## Install (recommended)

Double-click:

```
MiteInstaller.exe
```

It is a self-contained Windows installer — no admin rights, no extra tools.
The installer is unsigned, so Windows may show “Windows protected your PC”
(SmartScreen). Click **More info**, then **Run anyway**. Check the SHA-256 in
PowerShell with `Get-FileHash .\MiteInstaller.exe`; the expected hash is
`84C5EC175C90410C3E05EBACF9484814C423529928847DF3218479F949D3A59B`.
It copies Mite to:

```
%LOCALAPPDATA%\Mite
```

and automatically:

1. adds the runtime to your user PATH,
2. associates `.mite` files with Mite (double-click to run),
3. installs the VS Code extension,
4. configures VS Code (theme, `*.mite` association, interpreter/analyzer paths),
5. drops a runnable `welcome.mite` sample.

After installing, open a `.mite` file in VS Code and press **Ctrl+F5** or click
**▶ Run Mite** in the status bar. Output appears in a **Mite** terminal. The
extension builds the command correctly for PowerShell, so you never need to
type `&` yourself.

To remove it later, run:

```
%LOCALAPPDATA%\Mite\uninstall-mite.cmd
```

## Running Mite

- **VS Code:** open a `.mite` file → **Ctrl+F5** / **▶ Run Mite**. Also: **Mite: Run Selection** (`Ctrl+Alt+R`), **Mite: Analyze File**, **Mite: Open REPL**.
- **Explorer:** double-click a `.mite` file. The window stays open until you press a key.
- **New terminal:**
  ```powershell
  mite "hello 10x.mite"
  mite-analyze "hello 10x.mite"
  ```

You never need to type quoted executable paths or know PowerShell's `&` rule.
The installer writes the VS Code settings for you.

## Layout

| Path | Purpose |
| --- | --- |
| `MiteInstaller.exe` | Self-contained installer (start here) |
| `install-mite.cmd` | Payload install script used by the installer |
| `uninstall-mite.cmd` / `.ps1` | Payload uninstall scripts |
| `mite-installer.sed` | IExpress recipe used to rebuild `MiteInstaller.exe` |
| `setup-mite.cmd` / `.ps1` | Configures PATH, association, VSIX and VS Code settings |
| `mite-runtime\mite.exe` | Mite interpreter (Luau CLI, patched for `.mite` modules) |
| `mite-runtime\mite-analyze.exe` | Luau type checker |
| `mite-runtime\mite-compile.exe` | Bytecode compiler |
| `mite-runtime\mite-run-file.cmd` | Double-click launcher (keeps console open) |
| `mite-vscode\` | VS Code extension source + highlighting demo |
| `mite-language-0.1.0.vsix` | Installable VS Code extension package |
| `mite-runtime-src\` | Patched Luau 0.748 source; see `MITE-PATCHES.md` for build steps |
| `website\` | Landing page published to GitHub Pages |
| `welcome.mite` | Sample script installed with Mite |
| `lua-master\` | Legacy rebranded Lua 5.5 C source (reference only) |

## Building the runtime from source

The EXEs under `mite-runtime\` are build artifacts and are not tracked in Git.
The installer recipe still expects them on disk, so build them before rebuilding
the installer in a fresh clone. The patched Luau 0.748 source is in
`mite-runtime-src\`; see `mite-runtime-src\MITE-PATCHES.md` for details.

On Windows with MSYS2 UCRT64 and CMake/Ninja installed:

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;C:\msys64\usr\bin;' + $env:PATH
cmake -S .\mite-runtime-src -B .\build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_EXE_LINKER_FLAGS=-static
cmake --build .\build --target Luau.Repl.CLI Luau.Analyze.CLI Luau.Compile.CLI
python .\patch-runtime.py .\build
```

`patch-runtime.py` copies `luau.exe`, `luau-analyze.exe`, and
`luau-compile.exe` into `mite-runtime\` as `mite.exe`,
`mite-analyze.exe`, and `mite-compile.exe`. `mite-run-file.cmd` is a tracked
text launcher, so it needs no build step.

## Rebuilding the installer

`MiteInstaller.exe` is a Windows IExpress self-extracting installer. The recipe
is `mite-installer.sed`; it bundles the install/setup/uninstall scripts, the VS
Code extension (`mite-language-0.1.0.vsix`), `README.md`, `welcome.mite`, both
logo files, and the four files in `mite-runtime\`: `mite.exe`,
`mite-analyze.exe`, `mite-compile.exe`, and `mite-run-file.cmd`.

The recipe uses an absolute staging directory. Copy those payload files into:

```
C:\Users\LocalAdmin\Documents\Mite\
```

Then run from that directory:

```bat
iexpress /N mite-installer.sed
```

It writes `C:\Users\LocalAdmin\Documents\Mite\MiteInstaller.exe`. Wait for the
file to finish growing, then copy the same EXE to the repository root and to
`website\downloads\MiteInstaller.exe` for GitHub Pages.
