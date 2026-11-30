// SPDX-FileCopyrightText: 2026 shlomalone
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "Source.h"

namespace bindpeek {

// The kxmlgui component of a KDE app, from its desktop file name:
// "org.kde.konsole" -> "konsole". Empty when nothing usable is left.
//
// The last dot-separated part, which is how KDE names both for its own apps.
// An app that names them differently is simply not found, never guessed at.
QString kxmlguiComponentOf(const QString &appId);

// Puts an app's shortcuts under one "This app" heading.
//
// `live` is what the running app reports, which already includes the user's
// changes. `saved` is the user's saved changes, which also cover actions the
// app does not report live. A saved shortcut whose keys a live one already
// shows is dropped, so one change is not listed twice.
QList<Bind> mergeAppBinds(const QList<Bind> &live, const QList<Bind> &saved,
                          const QString &heading);

// Reads the shortcuts of the app with this desktop file name, live and saved,
// under the heading "This app: <name>". *note is set when there is something
// to say, including that the app reports no shortcuts at all.
QList<Bind> readAppBinds(const QString &appId, QString *note);

} // namespace bindpeek
