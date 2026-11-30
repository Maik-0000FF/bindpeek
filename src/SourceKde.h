// SPDX-FileCopyrightText: 2026 Maik-0000FF
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "Source.h"

namespace bindpeek {

// One action as the running kglobalaccel service reports it.
struct KdeLiveShortcut {
    QString action;        // unique name, e.g. "Walk Through Windows"
    QString label;         // translated friendly name, may be empty
    QString componentId;   // e.g. "kwin"
    QString componentName; // translated, e.g. "KWin", may be empty
    QList<int> keys;       // QKeyCombination::toCombined() values, 0 = unset
};

// Turns what the service reported into binds. Pure, so tests need no D-Bus.
// *invalid counts key codes that produced nothing displayable.
QList<Bind> kdeBindsFromLive(QList<KdeLiveShortcut> shortcuts, int *invalid);

// KDE's global shortcuts. Asked of the running kglobalaccel service first, so
// a change made in System Settings shows at once; kglobalshortcutsrc, the
// file the service saves to, is the fallback when the service does not answer.
class SourceKde : public Source {
public:
    // Without a path: live service, then the default file (see
    // defaultPath()). With a path: exactly that file, never the service.
    // `service` overrides the D-Bus name asked, and forces the live attempt
    // even with a path; tests use it to reach the fallback.
    explicit SourceKde(QString path = QString(), QString service = QString());

    QString name() const override;
    QList<Bind> read(QString *error) const override;

    // ~/.config/kglobalshortcutsrc
    static QString defaultPath();

private:
    QList<Bind> readFile(QString *error) const;

    QString m_path;
    QString m_service; // empty: never ask the service
};

} // namespace bindpeek
