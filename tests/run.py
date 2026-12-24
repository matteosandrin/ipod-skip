#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Run the host tests: python3 tests/run.py [SDK].

The tests build main.c for the host against a fake player, with the
sanitizers on. The SDK is sdk/ by default. SANITIZE=undefined leaves the
address sanitizer out. Needs Python 3.11 or newer, as the SDK does."""

import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parent
sdk = Path(sys.argv[1] if len(sys.argv) > 1 else root.parent / "sdk").resolve()
sys.path.insert(0, str(sdk))
from translations import Catalog  # noqa: E402

with tempfile.TemporaryDirectory(prefix="skip-tests-") as name:
    work = Path(name)
    # Make the MediaItem layout wide enough for host pointers.
    header = (sdk / "osos-2.0.5.h").read_text()

    def widen(match):
        key, value = match.groups()
        if key.startswith("MediaItem_"):
            return f"#define {key} {int(value, 16) * 2:#x}"
        return match[0]

    (work / "osos-2.0.5.h").write_text(
        re.sub(r"#define (\w+) (0x[0-9a-f]+)", widen, header)
    )
    for file in ("rv_api.h", "rv_libc.h", "rv_media.h", "rv_menus.h", "rv_sites.h",
                 "rv_text.h", "rv_ui.h"):
        (work / file).write_text((sdk / file).read_text())
    # The text ids, as rv.mk makes them.
    (work / "translations.h").write_text(
        Catalog(root.parent / "translations").header(symbol=False)
    )
    executable = work / "contracts"
    subprocess.run(
        [
            "cc",
            "-std=c11",
            "-Wall",
            "-Wextra",
            "-Werror",
            "-g",
            "-fsanitize=" + os.environ.get("SANITIZE", "address,undefined"),
            "-fno-sanitize-recover=undefined",
            "-I",
            str(work),
            "-include",
            "translations.h",
            str(root / "contracts.c"),
            "-o",
            str(executable),
        ],
        check=True,
    )
    subprocess.run([str(executable)], check=True)
print("Skip contracts passed")
