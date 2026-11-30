// SPDX-FileCopyrightText: 2026 Maik-0000FF
// SPDX-License-Identifier: GPL-3.0-or-later

// The focused-app id KWin reports, turned into an app id without a session:
// nothing is exported on the bus, the slot is called directly.

#include "ActiveApp.h"

#include <QFile>
#include <QSignalSpy>
#include <QTest>

using namespace bindpeek;

class TestActiveApp : public QObject {
    Q_OBJECT

private slots:
    void normalize_data() {
        QTest::addColumn<QString>("reported");
        QTest::addColumn<QString>("expected");
        QTest::newRow("plain") << "org.kde.konsole" << "org.kde.konsole";
        QTest::newRow("suffix") << "org.kde.kate.desktop" << "org.kde.kate";
        QTest::newRow("path")
            << "/usr/share/applications/firefox.desktop" << "firefox";
        QTest::newRow("spaces") << "  org.kde.dolphin \n" << "org.kde.dolphin";
        QTest::newRow("empty") << "" << "";
        QTest::newRow("only suffix") << ".desktop" << "";
        QTest::newRow("suffix inside")
            << "foo.desktop.bar" << "foo.desktop.bar";
    }

    void normalize() {
        QFETCH(QString, reported);
        QFETCH(QString, expected);
        QCOMPARE(ActiveApp::normalize(reported), expected);
    }

    void signalsOnlyOnChange() {
        ActiveApp activeApp;
        QSignalSpy spy(&activeApp, &ActiveApp::appIdChanged);
        activeApp.setActiveApp(QStringLiteral("org.kde.kate.desktop"));
        activeApp.setActiveApp(QStringLiteral("org.kde.kate"));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(activeApp.appId(), QStringLiteral("org.kde.kate"));
        activeApp.setActiveApp(QString());
        QCOMPARE(spy.count(), 2);
        QVERIFY(activeApp.appId().isEmpty());
    }

    // The script and the class name the same object; a rename on one side
    // alone would leave the panel never hearing from KWin.
    void scriptMatchesClass() {
        QFile script(QStringLiteral(BINDPEEK_SRC "/kwin/active-app.js"));
        QVERIFY(script.open(QIODevice::ReadOnly));
        const QString text = QString::fromUtf8(script.readAll());
        QVERIFY(text.contains(QLatin1String(ActiveApp::kService)));
        QVERIFY(text.contains(QLatin1String(ActiveApp::kPath)));
        QVERIFY(text.contains(QLatin1String("io.github.bindpeek.ActiveApp")));
        QVERIFY(text.contains(QLatin1String("setActiveApp")));
    }
};

QTEST_GUILESS_MAIN(TestActiveApp)
#include "test_active_app.moc"
