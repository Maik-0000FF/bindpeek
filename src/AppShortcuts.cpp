// SPDX-FileCopyrightText: 2026 shlomalone
// SPDX-License-Identifier: GPL-3.0-or-later

#include "AppShortcuts.h"

#include "SourceKdeApp.h"
#include "SourceKxmlgui.h"

#include <QCoreApplication>
#include <QSet>

namespace bindpeek {

QString kxmlguiComponentOf(const QString &appId) {
    return appId.section(QLatin1Char('.'), -1).toLower();
}

QList<Bind> mergeAppBinds(const QList<Bind> &live, const QList<Bind> &saved,
                          const QString &heading) {
    QList<Bind> merged;
    QSet<QString> shownKeys;
    for (Bind bind : live) {
        shownKeys.insert(shortcutText(bind));
        bind.group = heading;
        merged.append(bind);
    }
    for (Bind bind : saved) {
        if (shownKeys.contains(shortcutText(bind))) {
            continue;
        }
        bind.group = heading;
        merged.append(bind);
    }
    return merged;
}

QList<Bind> readAppBinds(const QString &appId, QString *note) {
    QString liveError;
    const QList<Bind> live = SourceKdeApp(appId).read(&liveError);

    QList<Bind> saved;
    const QString component = kxmlguiComponentOf(appId);
    if (!component.isEmpty()) {
        QString savedError; // only notes about disabled actions; not shown
        saved = SourceKxmlgui(component).read(&savedError);
    }

    // The app's own name when it reported one, its id otherwise.
    const QString name = live.isEmpty() ? appId : live.first().group;
    const QString heading =
        QCoreApplication::translate("AppShortcuts", "This app: %1").arg(name);
    const QList<Bind> merged = mergeAppBinds(live, saved, heading);
    if (merged.isEmpty()) {
        *note = QCoreApplication::translate(
                    "AppShortcuts", "Application shortcuts unavailable for %1.")
                    .arg(appId);
    }
    return merged;
}

} // namespace bindpeek
