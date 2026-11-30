// SPDX-FileCopyrightText: 2026 shlomalone
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "Source.h"

#include <QVariantMap>

namespace bindpeek {

// The key a shortcut's key is printed on: "(" sits on "9", "Plus" on "=".
// Anything else is its own key, including keys no layout draws (Volume Up).
QString physicalKeyOf(const QString &key);

// What each key does with exactly `held` down, for the keyboard panel.
//
// Exact, never "reachable from here": a key on a keyboard can only say one
// thing, and that has to be what it fires now. The first `appCount` binds are
// the focused app's, the rest the desktop's.
//
// Keyed by physicalKeyOf(); each value is a map with "app" and "global", the
// descriptions of each side as string lists. A key with both is a clash.
// Empty while nothing is held.
QVariantMap keyboardKeys(const QList<Bind> &binds, qsizetype appCount,
                         const QStringList &held);

} // namespace bindpeek
