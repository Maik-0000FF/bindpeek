<!--
SPDX-FileCopyrightText: 2026 shlomalone
SPDX-License-Identifier: GPL-3.0-or-later
-->

# Instructions for coding agents

This is a fork of bindpeek (upstream: `Maik-0000FF/bindpeek`, remote
`upstream`; fork remote `origin`). The work plan and future goals are in
[`docs/TODO.md`](docs/TODO.md). Read it first and tick items off as they land.

## Build and test

```bash
cmake --build build-install          # incremental build
ctest --test-dir build-install       # all suites; must stay green
build-install/src/bindpeek --list    # real shortcuts from this session
```

`scripts/check.sh` runs the full gate (formatting, REUSE headers, clang-tidy,
qmllint) but needs Nix. Without Nix, at least run `clang-format -i` on changed
C++ files.

## How the code is laid out

- `src/Source.h` is the contract every shortcut backend implements
  (`name()`, `read()`); one `Source*.cpp` per environment
- `src/SourceKde.cpp` asks kglobalaccel over D-Bus, falls back to
  `kglobalshortcutsrc`
- `src/ActiveApp.{h,cpp}` and `src/kwin/active-app.js` learn the focused app
  from a script loaded into KWin; never guess it from a window title
- `src/SourceKdeApp.cpp` reads a running app's menu (DBusMenu) and exported
  actions, read-only
- `src/SourceKxmlgui.cpp` reads the user's saved overrides in
  `~/.local/share/kxmlgui5/<component>/*.rc`
- `src/AppShortcuts.cpp` merges the app sources under one "This app" heading
- `src/KeyboardKeys.cpp` (logic) and `src/KeyboardPanel.qml` (drawing) are the
  keyboard arrangement
- `src/watch/` is the separate service that reads `/dev/input`; treat it as
  security-sensitive
- QML panel: `src/Overlay.qml`, `PanelBody.qml`, `GroupCard.qml`; settings
  window: `src/editor/`
- Tests: `tests/test_*.cpp` (QtTest), samples in `tests/samples/`

## Rules

- Every new file carries an SPDX header (see existing files); REUSE checks it.
- Add a test with each feature; keep pure logic (parsing, conversion) apart
  from D-Bus/IO so it can be tested without a live session.
- Read-only by design: never change, grab, inject or remap keys or shortcuts.
- Never widen `/dev/input` access, add users to `input`, or install services
  or run `sudo` without asking the owner.
- Never label a default or guessed shortcut as the user's configuration.
- Do not commit; suggest a commit and message for the owner to run (see the
  owner's global instructions).
- Work on a branch, not `main`; do not open upstream pull requests without
  asking.
