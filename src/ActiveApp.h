// SPDX-FileCopyrightText: 2026 Maik-0000FF
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QDBusContext>
#include <QObject>
#include <QString>

namespace bindpeek {

// Which application has focus, as KWin reports it.
//
// Nothing here guesses from window titles. A small KWin script
// (src/kwin/active-app.js) sends workspace.activeWindow.desktopFileName over
// D-Bus to the object this class exports; an empty id means "unknown".
//
// The D-Bus names, shared with the script:
//   service   io.github.bindpeek
//   path      /ActiveApp
//   interface io.github.bindpeek.ActiveApp
//   method    setActiveApp(QString desktopFileName)
class ActiveApp : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.bindpeek.ActiveApp")

public:
    static constexpr const char *kService = "io.github.bindpeek";
    static constexpr const char *kPath = "/ActiveApp";
    static constexpr const char *kPluginName = "bindpeek-active-app";

    explicit ActiveApp(QObject *parent = nullptr);

    /// Turns what KWin reports into an app id: no directory, no ".desktop",
    /// no surrounding space. Empty in, empty (unknown) out.
    static QString normalize(const QString &desktopFileName);

    /// The focused app's desktop file id, or empty when unknown.
    QString appId() const { return m_appId; }

    /// Claims the service name and exports this object on the session bus.
    bool exportOnBus();

    /// Loads the KWin script into the running KWin and starts it. Reads the
    /// script from the resources and writes it to the runtime directory,
    /// because KWin wants a file path. Call exportOnBus() first.
    bool loadKWinScript();

    /// Removes the script from KWin again. Call before exiting.
    void unloadKWinScript();

public slots:
    /// Called by the KWin script. Calls from anyone but KWin are ignored.
    Q_SCRIPTABLE void setActiveApp(const QString &desktopFileName);

signals:
    void appIdChanged(const QString &appId);

private:
    QString m_appId;
};

} // namespace bindpeek
