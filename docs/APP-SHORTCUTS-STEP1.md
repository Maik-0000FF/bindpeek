<!--
SPDX-FileCopyrightText: 2026 Shlomo Hess
SPDX-License-Identifier: GPL-3.0-or-later
-->

# App shortcuts — step 1: Konsole saved overrides

This is a read-only extraction milestone, **not overlay integration**. The target
is KDE Plasma on Wayland. It needs Python 3 only; no Qt build, root, keyboard
permissions, services, pip packages or configuration installation.

## What it does

```sh
python3 scripts/konsole-shortcuts.py
python3 scripts/konsole-shortcuts.py --json
```

Reads these local files under `$XDG_DATA_HOME` (default `~/.local/share`):

- `kxmlgui5/konsole/konsoleui.rc` — window actions
- `kxmlgui5/konsole/sessionui.rc` — session actions, such as Copy

The `kxmlgui5` spelling is intentional even for current KDE Frameworks.
For each direct `ActionProperties/Action` with a saved `shortcut` attribute,
reports action ID, raw shortcut text, scheme label, disabled state and source
path. Empty shortcut means disabled. Chords and alternate bindings are preserved
as stored, not guessed or split. Every invocation rereads the files. Symlinks
are read without replacing them or changing their targets.

`--data-home /absolute/path` enables reproducible extraction from another data
home. Relative `XDG_DATA_HOME` is ignored with a warning in JSON, as required by
XDG. `XDG_DATA_DIRS` is deliberately not scanned: installed XML can contain
system defaults, which are outside this saved-local-override milestone.

Missing files produce an empty result, **not a claim that the app has no
shortcuts**. Invalid XML, entity declarations, non-file sources, broken symlinks,
unreadable sources and files over 1 MiB fail with exit 2, an error on stderr and
no partial result. External DTD identifiers are not fetched.

## Explicit limitations

- Not a complete list of default or effective shortcuts.
- Reports saved records for all schemes, without identifying the active scheme.
- Not introspection of a running Konsole process; saved records can be stale.
- No friendly action labels yet: IDs are reported faithfully.
- No active-window detection, overlay integration or layout changes.
- Does not see shortcuts of micro, Vim, a shell or another program inside Konsole.
- Does not cover Flatpak/sandbox-specific paths or embedded KonsolePart.
- Must be validated on the real laptop. Container fixture tests do not establish
  compatibility with that installed Konsole version.
- Tested XML encodings are UTF-8 (including BOM) and UTF-16. UTF-32 is not
  supported by this probe's ElementTree parser and produces a clean error.
- Entity detection is deliberately conservative: declaration-like `<!ENTITY`
  text is rejected even inside otherwise valid comments or CDATA.

## Laptop approval test

If using the attached standalone script, save it as
`~/Downloads/konsole-shortcuts.py` and substitute that path in the commands.
Do not overwrite an existing file of that name without checking it first.

1. Run the probe once. An empty saved-override list is a legitimate baseline.
2. In Konsole's **Settings → Configure Keyboard Shortcuts**, record the original
   Copy shortcut and current scheme. Assign an unused temporary shortcut, for
   example `Ctrl+Alt+Shift+C` only if Konsole reports no conflict, then Apply.
3. Rerun the probe. Check that Copy's saved action (normally `edit_copy`) shows
   your exact temporary combination and a source path. The output may include
   other schemes; compare the scheme you edited.
4. Change that temporary combination again and Apply. Rerun the probe. The same
   record should change without restarting anything. Optionally set the action
   to None and confirm `[disabled]` if your version stores an empty override.
5. Restore the original shortcut and scheme, Apply, then rerun. The original
   value may return or the saved override may disappear if KDE removes redundant
   defaults. Confirm Copy still works normally.

**Approve this milestone only if the custom binding is extracted and tracks the
second change.** If not, send the probe output (not unrelated dotfiles or private
terminal contents), your Konsole version and which action/scheme you changed.
Do not continue to overlay work until this is verified.

## Automated verification

```sh
python3 -m unittest discover -s tests -p test_konsole_shortcuts.py -v
```

Twenty-five stdlib tests pass on Python 3.13.5 and 3.14.9. One test performs
100 deterministic generated shortcut round trips per run; those fixtures are
not captured app data. Checks cover CLI output, saved records, disabled
bindings, scheme labels, both files, absent/deleted data, XDG handling,
malformed/unknown-encoding/oversized input, size-limit boundaries, UTF-16 and
UTF-8 BOM, Unicode and XML references, unreadable files, FIFOs, symlink loops,
symlink preservation, fresh reads and exclusion of system defaults. A local
listening socket verifies that an external DTD is not fetched. File/directory
snapshots verify no writes to fixture configuration.

Expanded testing caught and fixed unknown-encoding tracebacks and raw control
characters in human-readable terminal output. JSON preserves original values;
human-readable output escapes nonprintable characters. Test-first red/green
runs reproduced those bugs before each fix.

The existing C++/Qt application was not rebuilt for this standalone addition.

## Implementation references

The paths and XML attributes were checked against KDE's own source:

- https://github.com/KDE/kxmlgui/blob/master/src/kxmlguifactory.cpp
  (`readConfigFile`, `saveConfigFile`, `findActionPropertiesElement`)
- https://github.com/KDE/kxmlgui/blob/master/src/kxmlguiclient.cpp
  (`localXMLFile`)
- https://github.com/KDE/konsole/blob/master/src/MainWindow.cpp
- https://github.com/KDE/konsole/blob/master/src/session/SessionController.cpp

These references explain storage, not evidence that the laptop test passed.
