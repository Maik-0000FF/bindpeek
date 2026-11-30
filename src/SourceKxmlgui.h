// SPDX-FileCopyrightText: 2026 Shlomo Hess
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "Source.h"

#include <QByteArray>

namespace bindpeek {

// What one kxmlgui file says about its saved shortcuts.
struct KxmlguiShortcuts {
    QList<Bind> binds;
    // Things deliberately not shown: disabled actions, chords, other schemes,
    // shortcuts that could not be split. Each a full sentence.
    QStringList notes;
    // Set when the file as a whole was refused. binds and notes are then
    // empty: a half-read file is not passed off as a whole one.
    QString error;
};

// Reads the user's saved overrides out of one kxmlgui file (for example
// ~/.local/share/kxmlgui5/konsole/sessionui.rc). Pure: bytes in, result out.
//
// Only <gui>/<ActionProperties>/<Action shortcut="..."> counts; an <Action>
// in a menu or toolbar is a placement, not a binding. Only the properties of
// `scheme` become binds; other schemes are named in a note. Each bind gets
// `group` as its heading and the action id as its description, because the
// saved file carries no label.
//
// The shortcut text is what QKeySequence::listToString() wrote: alternates
// joined by "; ", the keys of a chord by ", ". Alternates become separate
// binds. A chord has no place in Bind and is left out with a note rather than
// shown as its first key. An empty shortcut means the user set the action to
// none; that is a note too, never a bind.
//
// Refused outright: malformed XML, a root other than <gui>, and any entity
// declaration in the document type (the files KDE writes have none).
KxmlguiShortcuts parseKxmlguiShortcuts(const QByteArray &xml,
                                       const QString &group,
                                       const QString &scheme);

// The shortcut scheme an application uses, read from its own rc file
// (~/.config/konsolerc): [Shortcut Schemes] Current Scheme. "Default" when the
// key is absent, which is also what kxmlgui falls back to.
QString currentShortcutScheme(const QByteArray &appRc);

// The saved shortcut overrides of one KDE application, by its kxmlgui
// component name ("konsole", "dolphin", "kate").
//
// Reads every *.rc file in $XDG_DATA_HOME/kxmlgui5/<component>/ and nothing in
// the system data directories: those hold installed defaults, and a default is
// not the user's configuration. So this is never the full list of what the
// application binds, only what the user changed, and the report says so.
class SourceKxmlgui : public Source {
public:
    // Empty homes mean the XDG defaults; the tests hand in their own.
    explicit SourceKxmlgui(QString component, QString dataHome = QString(),
                           QString configHome = QString());

    QString name() const override;
    QList<Bind> read(QString *error) const override;

private:
    QString m_component;
    QString m_dataHome;
    QString m_configHome;
};

} // namespace bindpeek
