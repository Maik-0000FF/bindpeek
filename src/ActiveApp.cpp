// SPDX-FileCopyrightText: 2026 Maik-0000FF
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ActiveApp.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QStandardPaths>

namespace bindpeek {

namespace {

const char *const kKWinService = "org.kde.KWin";
const char *const kScriptResource = ":/kwin/active-app.js";
const QLatin1String kDesktopSuffix(".desktop");

QDBusMessage scriptingCall(const QString &method) {
    return QDBusMessage::createMethodCall(
        QLatin1String(kKWinService), QStringLiteral("/Scripting"),
        QStringLiteral("org.kde.kwin.Scripting"), method);
}

} // namespace

ActiveApp::ActiveApp(QObject *parent) : QObject(parent) {}

QString ActiveApp::normalize(const QString &desktopFileName) {
    QString appId = desktopFileName.trimmed();
    appId = appId.mid(appId.lastIndexOf(QLatin1Char('/')) + 1);
    if (appId.endsWith(kDesktopSuffix)) {
        appId.chop(kDesktopSuffix.size());
    }
    return appId;
}

void ActiveApp::setActiveApp(const QString &desktopFileName) {
    // Anyone on the session bus can call this; only KWin knows the answer.
    if (calledFromDBus()) {
        const QString kwinOwner =
            connection()
                .interface()
                ->serviceOwner(QLatin1String(kKWinService))
                .value();
        if (kwinOwner.isEmpty() || message().service() != kwinOwner) {
            return;
        }
    }
    const QString appId = normalize(desktopFileName);
    if (appId == m_appId) {
        return;
    }
    m_appId = appId;
    emit appIdChanged(m_appId);
}

bool ActiveApp::exportOnBus() {
    QDBusConnection bus = QDBusConnection::sessionBus();
    return bus.registerService(QLatin1String(kService)) &&
           bus.registerObject(QLatin1String(kPath), this,
                              QDBusConnection::ExportScriptableSlots);
}

bool ActiveApp::loadKWinScript() {
    QFile resource{QLatin1String(kScriptResource)};
    if (!resource.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QString runtimeDir =
        QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    QFile script(
        QDir(runtimeDir).filePath(QStringLiteral("bindpeek-active-app.js")));
    if (!script.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
        script.write(resource.readAll()) < 0) {
        return false;
    }
    script.close();

    // A copy left behind by a crash would make loadScript refuse the name.
    unloadKWinScript();

    QDBusMessage load = scriptingCall(QStringLiteral("loadScript"));
    load << script.fileName() << QLatin1String(kPluginName);
    const QDBusReply<int> scriptId = QDBusConnection::sessionBus().call(load);
    if (!scriptId.isValid() || scriptId.value() < 0) {
        return false;
    }
    const QDBusMessage run = QDBusMessage::createMethodCall(
        QLatin1String(kKWinService),
        QStringLiteral("/Scripting/Script%1").arg(scriptId.value()),
        QStringLiteral("org.kde.kwin.Script"), QStringLiteral("run"));
    return QDBusConnection::sessionBus().call(run).type() !=
           QDBusMessage::ErrorMessage;
}

void ActiveApp::unloadKWinScript() {
    QDBusMessage unload = scriptingCall(QStringLiteral("unloadScript"));
    unload << QLatin1String(kPluginName);
    QDBusConnection::sessionBus().call(unload);
}

} // namespace bindpeek
