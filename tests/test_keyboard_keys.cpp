// SPDX-FileCopyrightText: 2026 shlomalone
// SPDX-License-Identifier: GPL-3.0-or-later

// The keyboard panel's question: with exactly these modifiers held, what does
// each key do, and is it the app's or the desktop's?

#include "KeyboardKeys.h"

#include <QTest>

using namespace bindpeek;

namespace {

Bind bind(QStringList modifiers, const char *key, const char *description) {
    return {std::move(modifiers), QString::fromUtf8(key),
            QString::fromUtf8(description), QStringLiteral("group")};
}

} // namespace

class TestKeyboardKeys : public QObject {
    Q_OBJECT

private slots:
    void putsShiftedSymbolsOnTheirKey() {
        QCOMPARE(physicalKeyOf(QStringLiteral("(")), QStringLiteral("9"));
        QCOMPARE(physicalKeyOf(QStringLiteral("Plus")), QStringLiteral("="));
        QCOMPARE(physicalKeyOf(QStringLiteral("~")), QStringLiteral("`"));
        QCOMPARE(physicalKeyOf(QStringLiteral("Escape")),
                 QStringLiteral("Esc"));
        QCOMPARE(physicalKeyOf(QStringLiteral("C")), QStringLiteral("C"));
        QCOMPARE(physicalKeyOf(QStringLiteral("Volume Up")),
                 QStringLiteral("Volume Up"));
    }

    void matchesExactlyTheHeldModifiers() {
        const QStringList ctrlShift = {QStringLiteral("CTRL"),
                                       QStringLiteral("SHIFT")};
        const QList<Bind> binds = {
            bind(ctrlShift, "C", "Copy"), // app
            bind({QStringLiteral("CTRL")}, "C",
                 "Interrupt"),                    // app, other combo
            bind(ctrlShift, "Q", "Close Window"), // desktop
        };

        // Held in another order: the set is what counts.
        const QVariantMap keys = keyboardKeys(
            binds, 2, {QStringLiteral("SHIFT"), QStringLiteral("CTRL")});

        QCOMPARE(keys.size(), 2);
        QCOMPARE(
            keys.value(QStringLiteral("C")).toMap().value("app").toStringList(),
            QStringList{QStringLiteral("Copy")});
        QCOMPARE(keys.value(QStringLiteral("Q"))
                     .toMap()
                     .value("global")
                     .toStringList(),
                 QStringList{QStringLiteral("Close Window")});
    }

    void keepsBothSidesOfAClash() {
        const QStringList ctrl = {QStringLiteral("CTRL")};
        const QList<Bind> binds = {bind(ctrl, "F1", "App help"),
                                   bind(ctrl, "F1", "Switch to Desktop 1")};

        const QVariantMap entry =
            keyboardKeys(binds, 1, ctrl).value(QStringLiteral("F1")).toMap();

        QCOMPARE(entry.value("app").toStringList(),
                 QStringList{QStringLiteral("App help")});
        QCOMPARE(entry.value("global").toStringList(),
                 QStringList{QStringLiteral("Switch to Desktop 1")});
    }

    void showsNothingWhileNothingIsHeld() {
        const QList<Bind> binds = {bind({}, "Volume Up", "Increase Volume")};
        QVERIFY(keyboardKeys(binds, 0, {}).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestKeyboardKeys)
#include "test_keyboard_keys.moc"
