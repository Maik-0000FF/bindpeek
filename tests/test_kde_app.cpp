// SPDX-FileCopyrightText: 2026 shlomalone
// SPDX-License-Identifier: GPL-3.0-or-later

// The pure half of SourceKdeApp: what a running app exported, turned into
// binds. No D-Bus and no running app needed.

#include "SourceKdeApp.h"

#include <QKeyCombination>
#include <QTest>

using namespace bindpeek;

namespace {

int combined(Qt::KeyboardModifiers modifiers, Qt::Key key) {
    return QKeyCombination(modifiers, key).toCombined();
}

} // namespace

class TestKdeApp : public QObject {
    Q_OBJECT

private slots:
    void stripsMnemonics_data() {
        QTest::addColumn<QString>("raw");
        QTest::addColumn<QString>("plain");
        QTest::newRow("marker") << "F&ull Screen Mode" << "Full Screen Mode";
        QTest::newRow("first letter") << "&Quit" << "Quit";
        QTest::newRow("escaped") << "Save && Quit" << "Save & Quit";
        QTest::newRow("trailing") << "Odd&" << "Odd";
        QTest::newRow("none") << "Find Action…" << "Find Action…";
    }
    void stripsMnemonics() {
        QFETCH(QString, raw);
        QFETCH(QString, plain);
        QCOMPARE(stripMnemonic(raw), plain);
    }

    void matchesAppServices() {
        const QString konsole = QStringLiteral("org.kde.konsole");
        QVERIFY(isAppService(QStringLiteral("org.kde.konsole"), konsole));
        QVERIFY(isAppService(QStringLiteral("org.kde.konsole-9972"), konsole));
        QVERIFY(!isAppService(QStringLiteral("org.kde.konsolex"), konsole));
        QVERIFY(!isAppService(QStringLiteral("org.kde.konsole-x"), konsole));
        QVERIFY(!isAppService(QStringLiteral("org.kde.kon"), konsole));
        QVERIFY(!isAppService(QStringLiteral("org.kde.konsole"), QString()));
    }

    void readsIntrospectChildren() {
        // Trimmed from a real Konsole reply: interfaces carry no children,
        // only the direct <node> elements count.
        const QString xml = QStringLiteral(
            "<!DOCTYPE node PUBLIC \"-//freedesktop//DTD D-BUS Object "
            "Introspection 1.0//EN\"\n"
            "\"http://www.freedesktop.org/standards/dbus/1.0/"
            "introspect.dtd\">\n"
            "<node>\n"
            "  <interface name=\"org.freedesktop.DBus.Introspectable\">\n"
            "    <method name=\"Introspect\">\n"
            "      <arg name=\"xml_data\" type=\"s\" direction=\"out\"/>\n"
            "    </method>\n"
            "  </interface>\n"
            "  <node name=\"fullscreen\"/>\n"
            "  <node name=\"hamburger_menu\"/>\n"
            "</node>\n");
        QCOMPARE(introspectChildren(xml),
                 QStringList({QStringLiteral("fullscreen"),
                              QStringLiteral("hamburger_menu")}));
        QVERIFY(introspectChildren(QStringLiteral("not xml")).isEmpty());
    }

    void turnsActionsIntoBinds() {
        const QList<AppAction> actions = {
            // Real Konsole value: F11, three unused slots.
            {QStringLiteral("fullscreen"),
             QStringLiteral("F&ull Screen Mode"),
             {combined(Qt::NoModifier, Qt::Key_F11), 0, 0, 0}},
            // Two slots set: two binds, same description.
            {QStringLiteral("find"),
             QStringLiteral("&Find"),
             {combined(Qt::ControlModifier, Qt::Key_F), 0,
              combined(Qt::NoModifier, Qt::Key_F3), 0}},
            // No shortcut: no bind.
            {QStringLiteral("bookmark"), QStringLiteral("&Bookmarks"), {0, 0}},
            // Same action from a second window: counted once.
            {QStringLiteral("fullscreen"),
             QStringLiteral("F&ull Screen Mode"),
             {combined(Qt::NoModifier, Qt::Key_F11), 0, 0, 0}},
            // No text: the action name stands in.
            {QStringLiteral("options_show_menubar"),
             QString(),
             {combined(Qt::ControlModifier | Qt::ShiftModifier, Qt::Key_M)}},
        };
        int invalid = 0;
        const QList<Bind> binds =
            appActionBinds(actions, QStringLiteral("Konsole"), &invalid);

        QCOMPARE(invalid, 0);
        QStringList seen;
        for (const Bind &bind : binds) {
            QCOMPARE(bind.group, QStringLiteral("Konsole"));
            seen.append(shortcutText(bind) + QLatin1Char('=') +
                        bind.description);
        }
        seen.sort();
        QCOMPARE(seen, QStringList({
                           QStringLiteral("CTRL+F=Find"),
                           QStringLiteral("CTRL+SHIFT+M=options_show_menubar"),
                           QStringLiteral("F11=Full Screen Mode"),
                           QStringLiteral("F3=Find"),
                       }));
    }
};

QTEST_GUILESS_MAIN(TestKdeApp)
#include "test_kde_app.moc"
