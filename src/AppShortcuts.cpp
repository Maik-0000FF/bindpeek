// SPDX-FileCopyrightText: 2026 shlomalone
// SPDX-License-Identifier: GPL-3.0-or-later

#include "AppShortcuts.h"

#include "ShortcutPack.h"
#include "SourceKdeApp.h"
#include "SourceKxmlgui.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QSet>
#include <QStandardPaths>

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

namespace {

constexpr int kCallTimeoutMs = 1000;

// The program in the front tab of Konsole ("micro"), read from Konsole's own
// bus interface and /proc. Read-only: only Introspect and two getters.
//
// ponytail: Konsole does not say which of its windows is focused, so this
// answers only when every window's front tab runs the same program; track
// the focused window's id from the KWin script if that proves too narrow.
QString konsoleFrontProgram() {
    QSet<QString> programs;
    QDBusConnection bus = QDBusConnection::sessionBus();
    for (const QString &service :
         bus.interface()->registeredServiceNames().value()) {
        if (!isAppService(service, QStringLiteral("org.kde.konsole"))) {
            continue;
        }
        QDBusInterface root(
            service, QStringLiteral("/Windows"),
            QStringLiteral("org.freedesktop.DBus.Introspectable"), bus);
        root.setTimeout(kCallTimeoutMs);
        const QDBusReply<QString> xml = root.call(QStringLiteral("Introspect"));
        if (!xml.isValid()) {
            continue;
        }
        for (const QString &window : introspectChildren(xml.value())) {
            QDBusInterface windowObject(
                service, QStringLiteral("/Windows/") + window,
                QStringLiteral("org.kde.konsole.Window"), bus);
            windowObject.setTimeout(kCallTimeoutMs);
            const QDBusReply<int> session =
                windowObject.call(QStringLiteral("currentSession"));
            if (!session.isValid()) {
                continue;
            }
            QDBusInterface sessionObject(
                service, QStringLiteral("/Sessions/%1").arg(session.value()),
                QStringLiteral("org.kde.konsole.Session"), bus);
            sessionObject.setTimeout(kCallTimeoutMs);
            const QDBusReply<int> pid =
                sessionObject.call(QStringLiteral("foregroundProcessId"));
            if (!pid.isValid() || pid.value() <= 0) {
                continue;
            }
            QFile comm(QStringLiteral("/proc/%1/comm").arg(pid.value()));
            if (comm.open(QIODevice::ReadOnly)) {
                programs.insert(QString::fromUtf8(comm.readAll()).trimmed());
            }
        }
    }
    return programs.size() == 1 ? *programs.begin() : QString();
}

// micro's defaults with the user's own bindings.json laid over them.
QList<Bind> microBinds(const ShortcutPack &pack) {
    QFile bindings(QDir(QStandardPaths::writableLocation(
                            QStandardPaths::GenericConfigLocation))
                       .filePath(QStringLiteral("micro/bindings.json")));
    const QByteArray json = bindings.open(QIODevice::ReadOnly)
                                ? bindings.read(1024 * 1024)
                                : QByteArray();
    return applyMicroBindings(pack, json);
}

} // namespace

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
    QList<Bind> merged = mergeAppBinds(live, saved, heading);

    // A program running inside the terminal comes before the terminal's own.
    if (component == QLatin1String("konsole")) {
        const QString program = konsoleFrontProgram();
        const ShortcutPack pack = builtInPack(program);
        if (!pack.name.isEmpty()) {
            merged = (program == QLatin1String("micro") ? microBinds(pack)
                                                        : pack.binds) +
                     merged;
        }
    }

    // A program that cannot be asked at all: its documented defaults.
    if (merged.isEmpty()) {
        merged = builtInPack(component).binds;
    }
    if (merged.isEmpty()) {
        *note = QCoreApplication::translate(
                    "AppShortcuts", "Application shortcuts unavailable for %1.")
                    .arg(appId);
    }
    return merged;
}

} // namespace bindpeek
