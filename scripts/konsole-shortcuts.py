#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Shlomo Hess
# SPDX-License-Identifier: GPL-3.0-or-later
"""Read Konsole's saved local overrides, not its complete shortcut list.

This is a standalone, read-only probe. It does not detect the active window,
resolve the active shortcut scheme, or connect to Bindpeek's overlay.
"""

import argparse
import json
import os
from pathlib import Path
import stat
import sys
import xml.etree.ElementTree as ET

MAX_SOURCE_BYTES = 1024 * 1024
SOURCE_FILENAMES = ("konsoleui.rc", "sessionui.rc")


def read_source(source: Path):
    """Return a validated XML root, or None when the source is absent.

    Broken links and invalid/unreadable files are errors, not empty baselines.
    OSError and ValueError propagate to the CLI's single error handler.
    """
    try:
        metadata = source.stat()
    except FileNotFoundError:
        # A dangling directory link also makes the leaf look absent.
        for candidate in (source, *source.parents):
            if candidate.is_symlink() and not candidate.exists():
                raise ValueError(f"{candidate}: broken symlink")
        return None

    if not stat.S_ISREG(metadata.st_mode):
        raise ValueError(f"{source}: not a regular file")

    with source.open("rb") as stream:
        payload = stream.read(MAX_SOURCE_BYTES + 1)
    if len(payload) > MAX_SOURCE_BYTES:
        raise ValueError(f"{source}: exceeds 1 MiB limit")

    # NUL removal also catches declarations in UTF-16/32. This conservative
    # check can reject declaration-like text inside comments and CDATA too.
    # External DTD identifiers are allowed; ElementTree does not fetch them.
    if b"<!ENTITY" in payload.replace(b"\x00", b"").upper():
        raise ValueError(f"{source}: entity declarations are not allowed")

    try:
        root = ET.fromstring(payload)
    except (ET.ParseError, LookupError, ValueError) as exc:
        raise ValueError(f"{source}: invalid XML ({exc})") from exc
    if root.tag != "gui":
        raise ValueError(f"{source}: expected a gui document")
    return root


def collect(data_home: Path) -> dict:
    """Read saved records from both local files, preserving scheme labels.

    Never scan system data directories: those can contain installed defaults,
    which must not be presented as the user's saved customizations.
    """
    report = {
        "scope": "saved-overrides-only",
        "defaults_inspected": False,
        "active_scheme_determined": False,
        "sources": [],
        "entries": [],
    }

    for filename in SOURCE_FILENAMES:
        # Current KDE Frameworks still uses this kxmlgui5 directory name.
        source = data_home / "kxmlgui5" / "konsole" / filename
        root = read_source(source)
        if root is None:
            continue

        report["sources"].append(str(source))
        for properties in root.findall("ActionProperties"):
            for action in properties.findall("Action"):
                if "shortcut" not in action.attrib or not action.get("name"):
                    continue

                # Preserve chords/alternatives exactly; commas are ambiguous.
                shortcut = action.get("shortcut")
                report["entries"].append(
                    {
                        "action": action.get("name"),
                        "shortcut": shortcut,
                        "disabled": shortcut == "",
                        "scheme": properties.get("scheme", "Default"),
                        "source": str(source),
                    }
                )
    return report


def safe_text(value: str) -> str:
    """Escape nonprinting characters for terminals; leave JSON values raw."""
    return "".join(
        char if char.isprintable() else f"\\u{ord(char):04x}" for char in value
    )


def print_report(report: dict) -> None:
    """Print saved records without implying they are all effective bindings."""
    print(
        "Konsole saved overrides only; defaults NOT inspected; "
        "active scheme NOT determined."
    )
    if not report["entries"]:
        print("No saved overrides found. This does not mean no shortcuts exist.")

    for entry in report["entries"]:
        binding = "[disabled]" if entry["disabled"] else entry["shortcut"]
        print(
            f"{safe_text(entry['action'])}: {safe_text(binding)} "
            f"[scheme={safe_text(entry['scheme'])}]\n"
            f"  {safe_text(entry['source'])}"
        )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--json", action="store_true", help="Print a JSON report")
    parser.add_argument(
        "--data-home",
        type=Path,
        help="Explicit absolute XDG data home (read-only)",
    )
    args = parser.parse_args()

    warnings = []
    data_home = args.data_home
    if data_home is not None and not data_home.is_absolute():
        parser.error("--data-home must be absolute")
    if data_home is None:
        configured_home = os.environ.get("XDG_DATA_HOME", "")
        data_home = (
            Path(configured_home) if configured_home else Path.home() / ".local/share"
        )
        if not data_home.is_absolute():
            warnings.append("Ignored relative XDG_DATA_HOME; using ~/.local/share")
            data_home = Path.home() / ".local/share"

    try:
        report = collect(data_home)
    except (OSError, ValueError) as exc:
        print(f"error: {safe_text(str(exc))}", file=sys.stderr)
        return 2

    report["data_home"] = str(data_home)
    report["warnings"] = warnings
    if args.json:
        print(json.dumps(report, indent=2))
    else:
        print_report(report)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
