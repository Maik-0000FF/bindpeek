// SPDX-FileCopyrightText: 2026 shlomalone
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "Source.h"

#include <QByteArray>
#include <QHash>

namespace bindpeek {

// A program's documented default shortcuts, shipped with bindpeek for programs
// that cannot be asked (browsers, terminal programs). Never the user's own
// configuration: the heading says "documented defaults" so nobody mistakes it.
struct ShortcutPack {
    QString name;           // "Firefox"
    QString checkedVersion; // the version the list was checked against
    QList<Bind> binds;      // group = the heading below
    // micro only: action name per shortcut text ("CTRL+S" -> "Save"), so the
    // user's own bindings.json can be laid over the defaults.
    QHash<QString, QString> actionOf;
};

// The heading a pack's shortcuts are shown under.
QString packHeading(const QString &name);

// Parses a pack file (see src/packs/). Entries whose keys cannot be read are
// counted in *invalid and left out. Empty name means the file was unusable.
ShortcutPack parsePack(const QByteArray &json, int *invalid);

// The built-in pack for a program, by desktop file name or process name
// ("firefox", "chromium", "micro"). Empty when there is none.
ShortcutPack builtInPack(const QString &program);

// micro's key spelling ("Ctrl-s", "CtrlShiftUp", "Alt-{") in the Ctrl+S form
// the packs use. Empty when it is not one key with modifiers.
QString microKeyToShortcut(const QString &microKey);

// Lays the user's micro bindings.json over micro's defaults: a key bound to
// "None" is removed, a key bound to an action shows that action and is marked
// as the user's own. `bindingsJson` is the file's content.
QList<Bind> applyMicroBindings(const ShortcutPack &pack,
                               const QByteArray &bindingsJson);

} // namespace bindpeek
