"""Install the Mite CLI binaries from a built Luau source tree.

The Luau fork is built with `.mite` file extensions compiled into the CLI
source itself (VfsNavigator.cpp, Repl.cpp, FileUtils.cpp), so no binary
string patching is needed. This script just copies the three CLIs into the
runtime folder with Mite names.

Usage:
  python patch-runtime.py <build-dir>
"""
import shutil
import sys
from pathlib import Path


PAIRS = {
    "luau.exe": "mite.exe",
    "luau-analyze.exe": "mite-analyze.exe",
    "luau-compile.exe": "mite-compile.exe",
}


def main():
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)

    build = Path(sys.argv[1])
    out = Path(__file__).resolve().parent / "mite-runtime"
    out.mkdir(parents=True, exist_ok=True)

    for src_name, dst_name in PAIRS.items():
        src = build / src_name
        if not src.exists():
            raise SystemExit(f"missing built binary: {src}")

        dst = out / dst_name
        shutil.copy2(src, dst)
        print(f"{src.name} -> {dst.name}")

    launcher = out / "mite-run-file.cmd"
    if not launcher.exists():
        launcher.write_text(
            '@echo off\r\n'
            'title Mite Script - %~nx1\r\n'
            '"%~dp0mite.exe" %*\r\n'
            'echo.\r\n'
            'echo [Mite finished - press any key to close]\r\n'
            'pause >nul\r\n',
            encoding="ascii",
        )
        print(f"created {launcher.name}")


if __name__ == "__main__":
    main()
