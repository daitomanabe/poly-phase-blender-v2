#!/usr/bin/env python3

from __future__ import annotations

import json
import platform
import shutil
import subprocess
import sys
from pathlib import Path


def strip_trailing_commas(source: str) -> str:
    output: list[str] = []
    in_string = False
    escape = False
    index = 0

    while index < len(source):
        char = source[index]

        if in_string:
            output.append(char)
            if escape:
                escape = False
            elif char == "\\":
                escape = True
            elif char == '"':
                in_string = False
            index += 1
            continue

        if char == '"':
            in_string = True
            output.append(char)
            index += 1
            continue

        if char == ",":
            probe = index + 1
            while probe < len(source) and source[probe] in " \t\r\n":
                probe += 1
            if probe < len(source) and source[probe] in "}]":
                index += 1
                continue

        output.append(char)
        index += 1

    return "".join(output)


def run_command(args: list[str]) -> None:
    subprocess.run(args, check=True)


def main() -> int:
    if len(sys.argv) != 2:
        print(f"usage: {Path(sys.argv[0]).name} /absolute/path/to/Plugin.vst3", file=sys.stderr)
        return 1

    bundle = Path(sys.argv[1]).resolve()
    if not bundle.is_dir():
        print(f"bundle not found: {bundle}", file=sys.stderr)
        return 1

    moduleinfo = bundle / "Contents" / "Resources" / "moduleinfo.json"
    if moduleinfo.exists():
        original = moduleinfo.read_text()
        normalized = strip_trailing_commas(original)
        json.loads(normalized)
        if normalized != original:
            moduleinfo.write_text(normalized)
            print(f"[fixup] normalized {moduleinfo}")
        else:
            print(f"[fixup] moduleinfo already normalized: {moduleinfo}")
    else:
        print(f"[fixup] moduleinfo missing, skipping normalization: {moduleinfo}")

    if platform.system() == "Darwin":
        codesign = shutil.which("codesign")
        if codesign is None:
            print("[fixup] codesign not available", file=sys.stderr)
            return 1

        print(f"[fixup] re-signing {bundle}")
        run_command([codesign, "--force", "--deep", "--sign", "-", "--timestamp=none", str(bundle)])

        print(f"[fixup] verifying {bundle}")
        run_command([codesign, "--verify", "--deep", "--strict", "--verbose=2", str(bundle)])

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
