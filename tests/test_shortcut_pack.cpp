// SPDX-FileCopyrightText: 2026 shlomalone
// SPDX-License-Identifier: GPL-3.0-or-later

// Documented default packs: read them, never pass them off as the user's own,
// and lay micro's bindings.json over micro's defaults.

#include "ShortcutPack.h"

#include <QTest>

using namespace bindpeek;

namespace {

const QByteArray kMicroPack = R"({
  "name": "micro",
  "checkedVersion": "2.0.15",
  "binds": [
    { "keys": "Ctrl+S", "action": "Save", "description": "Save" },
    { "keys": "Ctrl+Q", "action": "Quit", "description": "Quit" },
    { "keys": "Ctrl+Shift+Right", "action": "SelectWordRight",
      "description": "Select word right" },
    { "keys": "Ctrl+", "description": "broken entry" }
  ]
})";

} // namespace

class TestShortcutPack : public QObject {
    Q_OBJECT

private slots:
    void readsAPackUnderAnHonestHeading() {
        int invalid = 0;
        const ShortcutPack pack = parsePack(kMicroPack, &invalid);

        QCOMPARE(pack.name, QStringLiteral("micro"));
        QCOMPARE(pack.binds.size(), 3);
        QCOMPARE(invalid, 1);
        QCOMPARE(shortcutText(pack.binds.at(0)), QStringLiteral("CTRL+S"));
        QCOMPARE(shortcutText(pack.binds.at(2)),
                 QStringLiteral("CTRL+SHIFT+→"));
        // Never presented as the user's configuration.
        QVERIFY(pack.binds.at(0).group.contains(
            QStringLiteral("documented defaults")));
    }

    void refusesAFileWithoutAName() {
        int invalid = 0;
        QVERIFY(parsePack("{}", &invalid).name.isEmpty());
        QVERIFY(parsePack("not json", &invalid).name.isEmpty());
    }

    void convertsMicroKeySpellings() {
        QCOMPARE(microKeyToShortcut(QStringLiteral("Ctrl-s")),
                 QStringLiteral("Ctrl+S"));
        QCOMPARE(microKeyToShortcut(QStringLiteral("CtrlShiftUp")),
                 QStringLiteral("Ctrl+Shift+Up"));
        QCOMPARE(microKeyToShortcut(QStringLiteral("Alt-{")),
                 QStringLiteral("Alt+{"));
        QCOMPARE(microKeyToShortcut(QStringLiteral("CtrlPageDown")),
                 QStringLiteral("Ctrl+PgDown"));
        QCOMPARE(microKeyToShortcut(QStringLiteral("F5")), QString());
    }

    void laysTheUsersBindingsOverTheDefaults() {
        int invalid = 0;
        const ShortcutPack pack = parsePack(kMicroPack, &invalid);
        const QList<Bind> binds =
            applyMicroBindings(pack, R"({ "Ctrl-q": "None", "Ctrl-s": "SaveAll",
                       "Alt-g": "ToggleHelp" })");

        QStringList shown;
        for (const Bind &bind : binds) {
            shown.append(shortcutText(bind) + QLatin1Char(' ') +
                         bind.description);
        }
        QVERIFY(!shown.join(QLatin1Char('|')).contains(QStringLiteral("Quit")));
        QVERIFY(
            shown.contains(QStringLiteral("CTRL+S SaveAll (your binding)")));
        QVERIFY(
            shown.contains(QStringLiteral("ALT+G ToggleHelp (your binding)")));
        QVERIFY(!shown.contains(QStringLiteral("CTRL+S Save")));
    }

    void anEmptyBindingsFileChangesNothing() {
        int invalid = 0;
        const ShortcutPack pack = parsePack(kMicroPack, &invalid);
        QCOMPARE(applyMicroBindings(pack, "{}").size(), pack.binds.size());
        QCOMPARE(applyMicroBindings(pack, QByteArray()).size(),
                 pack.binds.size());
    }
};

QTEST_GUILESS_MAIN(TestShortcutPack)
#include "test_shortcut_pack.moc"
