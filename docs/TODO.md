<!--
SPDX-FileCopyrightText: 2026 shlomalone
SPDX-License-Identifier: GPL-3.0-or-later
-->

# TODO and future goals (fork)

This fork adds the KeyLens ideas (context-aware, honest shortcut reference)
on top of bindpeek. Upstream bindpeek already covers hold-to-reveal, the
modifier watch service and the overlay; the list below is what is left.

Status: `[x]` done, `[ ]` not started, `[~]` in progress.

## Now

- [x] Read KDE shortcuts live from kglobalaccel over D-Bus, file as fallback
      (branch `kde-live-shortcuts`; finds launcher shortcuts the file misses)
- [x] Tests for live conversion, ordering, bare Meta, file/live spelling
      parity, and both fallback paths
- [ ] Refresh `docs/HOW-IT-WORKS.md` and `docs/ARCHITECTURE.md` to describe the
      live source (they still say "kglobalshortcutsrc")
- [ ] Translate the new messages in `translations/bindpeek_de.ts`
- [ ] Decide on default `disclosure`: user prefers `exact` (only what the held
      modifiers fire; more modifiers held = narrower list)
- [ ] Consider an upstream pull request for the live KDE source

## Next: shortcuts of the active app (KeyLens Phase 3)

- [~] Find the focused window on KWin Wayland (KWin script reporting
      `workspace.activeWindow.desktopFileName` over D-Bus); never guess the app
      from the window title
      (`ActiveApp` + `src/kwin/active-app.js` done; not wired in or live-tested)
- [x] "This app" heading on the panel (a heading via `Bind.group`, no new field),
      kept apart from global shortcuts
- [x] Live in-app shortcuts of a running KXmlGui app from the actions it
      exports on the session bus (`SourceKdeApp`, `bindpeek --app
      org.kde.konsole`); read-only (Introspect/Get/GetAll). Only the primary
      shortcut of exported main-window actions; Konsole exports ~10
- [ ] KXMLGUI reader for KDE apps: user overrides in
      `~/.local/share/kxmlgui5/<app>/*.rc`, verified on installed versions
- [ ] First adapters: Kate, Konsole, Dolphin (record which versions were
      checked)
- [x] Show "Application shortcuts unavailable" for unsupported apps instead of
      an empty or invented list
- [ ] Mark conflicts (same keys bound globally and in the app) as ambiguous,
      showing both

## Later: wider coverage (KeyLens Phase 4)

- [ ] VS Code `keybindings.json` (JSONC, profiles); show `when` conditions
      rather than pretending they always apply
- [ ] Browsers: versioned default packs labelled "documented default", never
      "configured"
- [ ] User-written shortcut packs for apps that cannot be read
- [ ] Evidence label per shortcut: live, file, documented default, manual
- [ ] Search window (separate from the hold panel)

## Redesign (deferred until the features above work)

- [ ] Panel look and layout
- [ ] Settings window
- [ ] Name/branding, if the fork diverges far enough (keep upstream credit and
      GPL-3.0)

## Ground rules carried over from the KeyLens spec

- Read-only: never change, intercept or remap a shortcut
- No logging of keystrokes; the watch service only reports modifiers
- No new permissions on `/dev/input`, no `input` group, no root GUI
- Never label a default or a guess as the user's real configuration
