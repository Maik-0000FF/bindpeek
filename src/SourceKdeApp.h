// SPDX-FileCopyrightText: 2026 shlomalone
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "Source.h"

namespace bindpeek {

// One QAction as a running KXmlGui app exports it on the session bus
// (/<app>/MainWindow_N/actions/<name>, interface org.qtproject.Qt.QAction).
struct AppAction {
    QString name;    // object name, e.g. "fullscreen"
    QString text;    // as exported, with & mnemonics, e.g. "F&ull Screen Mode"
    QList<int> keys; // the `shortcut` property, (ai): QKeyCombination values,
                     // 0 = unused slot
};

// "F&ull Screen" -> "Full Screen", "Save && Quit" -> "Save & Quit".
QString stripMnemonic(const QString &text);

// Whether a bus name belongs to the app: "org.kde.konsole" or
// "org.kde.konsole-<pid>" for appId "org.kde.konsole".
bool isAppService(const QString &service, const QString &appId);

// The child node names in a D-Bus Introspect reply.
QStringList introspectChildren(const QString &xml);

// One entry of an app's menu as it shares it over DBusMenu (the global menu
// interface). `shortcut` is DBusMenu's aas: one list of key names per key
// press, so more than one list is a chord.
struct MenuItem {
    QString label;               // with "_" mnemonics, e.g. "_Copy"
    QList<QStringList> shortcut; // e.g. {{"Control", "Shift", "C"}}
};

// Drops DBusMenu's "_" mnemonic markers; "__" is a literal underscore.
QString stripMenuMnemonic(const QString &label);

// Turns menu entries into binds under `group`. Entries without a shortcut give
// none; a chord is counted in *invalid rather than shown as its first key.
QList<Bind> menuItemBinds(const QList<MenuItem> &items, const QString &group,
                          int *invalid);

// Turns exported actions into binds under `group`. Every non-zero slot is its
// own bind; actions without a shortcut give none. An action name seen twice
// (two windows, two processes) counts once. *invalid counts key codes that
// produced nothing displayable. Pure, so tests need no D-Bus.
QList<Bind> appActionBinds(const QList<AppAction> &actions,
                           const QString &group, int *invalid);

// The in-app shortcuts a running KDE app exports on the session bus.
//
// Read-only: only ListNames, Introspect and Properties.Get/GetAll are sent,
// never Set or any QAction method. What is read is the live shortcut of each
// exported action, so it reflects the user's configuration as the app holds
// it, but only for the actions the app chooses to export.
class SourceKdeApp : public Source {
public:
    // appId: the desktop file name ("org.kde.konsole") or one bus name of it
    // ("org.kde.konsole-1234"), which then is the only process asked.
    explicit SourceKdeApp(QString appId);

    QString name() const override;
    QList<Bind> read(QString *error) const override;

private:
    QString m_appId;
};

} // namespace bindpeek
