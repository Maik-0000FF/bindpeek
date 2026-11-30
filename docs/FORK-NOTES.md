<!--
SPDX-FileCopyrightText: 2026 Shlomo Hess
SPDX-License-Identifier: GPL-3.0-or-later
-->

# Fork development notes

## 2026-11-30 — Konsole saved-shortcut extraction prototype

This fork is exploring hold-to-show shortcut hints on KDE Plasma/Wayland.
Desktop-wide hints are the core experience; per-app shortcuts are an optional
extension. Functionality comes before layout. The changes below do **not**
alter Bindpeek's existing panel or its desktop readers.

### Added

- `scripts/konsole-shortcuts.py`: a standalone Python 3, read-only reader for
  Konsole's local `konsoleui.rc` and `sessionui.rc` shortcut overrides.
- `tests/test_konsole_shortcuts.py`: 25 CLI tests, including a deterministic
  100-case generated shortcut round-trip check per test-suite run.
- `docs/APP-SHORTCUTS-STEP1.md`: usage, data-source references, limitations and
  reversible real-desktop acceptance instructions.

The probe reports raw action IDs, shortcut strings, scheme labels, explicit
empty/disabled bindings and source paths. It rereads files on each invocation
and supports human-readable output and JSON. No application settings are written.

### Hardened during testing and review

- Malformed XML and unknown encodings produce clean errors, not tracebacks.
- Broken file **and directory** symlinks cannot masquerade as empty results.
- Nonregular files, including FIFOs, are rejected before reading.
- Input reads are bounded; XML entity declarations are rejected conservatively.
- Nonprinting characters are escaped in terminal output; JSON preserves values.
- Tests check configuration contents, permissions and directory entries remain
  unchanged, and that an external DTD is not fetched.

The code separates file validation, record extraction, terminal presentation and
CLI handling. Comments explain the non-obvious KDE path and parsing decisions.
Both Python files use consistent formatting.

### Verification

The suite passed on Python 3.13.5 and 3.14.9, and again from an extracted source
package. Initial independent review found error-handling bugs; they were
reproduced, fixed and covered by regression tests. Full Qt application and
real-desktop verification are separate from these parser/CLI tests.

```sh
python3 -m unittest discover -s tests -p test_konsole_shortcuts.py -v
python3 scripts/konsole-shortcuts.py
python3 scripts/konsole-shortcuts.py --json
```

### Not implemented or verified

- Complete/default/effective shortcut enumeration or active-scheme resolution.
- Active-window detection or integration with the modifier-triggered panel.
- Shortcuts belonging to shell programs running inside Konsole.
- Dynamic plugins or LLM-generated plugin installation.
- Layout changes, laptop installation or real-Konsole acceptance.

**Next gate:** confirm that changing one shortcut through Konsole's settings is
reflected by the probe, change it again and check again, then restore the original.
Do not infer desktop compatibility from synthetic fixtures alone.
