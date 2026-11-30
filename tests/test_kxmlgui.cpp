// SPDX-FileCopyrightText: 2026 Shlomo Hess
// SPDX-License-Identifier: GPL-3.0-or-later

// The saved shortcut overrides of KDE applications (kxmlgui5/<app>/*.rc).
// The parser is measured on bytes; the reader on files in a temporary data
// home, so nothing under the real ~/.local is ever touched.

#include "SourceKxmlgui.h"

#include <QDir>
#include <QFile>
#include <QStringConverter>
#include <QTemporaryDir>
#include <QTest>

#include <sys/stat.h>

using namespace bindpeek;

namespace {

const QString kGroup = QStringLiteral("konsole");
const QString kDefault = QStringLiteral("Default");

QByteArray wrap(const QByteArray &actions,
                const QByteArray &scheme = "Default") {
    return "<gui><ActionProperties scheme=\"" + scheme + "\">" + actions +
           "</ActionProperties></gui>";
}

QStringList shortcuts(const QList<Bind> &binds) {
    QStringList texts;
    for (const Bind &bind : binds) {
        texts.append(shortcutText(bind));
    }
    return texts;
}

bool writeFile(const QString &path, const QByteArray &content) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) &&
           file.write(content) == content.size();
}

} // namespace

class TestKxmlgui : public QObject {
    Q_OBJECT

private slots:
    void readsOnlySavedActionProperties();
    void alternatesBecomeSeparateBinds();
    void chordsAreNotedNotGuessed();
    void emptyShortcutIsADisabledNoteNotABind();
    void otherSchemesAreNotedNotShown();
    void actionPropertiesWithoutSchemeIsDefault();
    void keepsThePlusKey();
    void decodesUnicodeAndCharacterReferences();
    void readsEncodings_data();
    void readsEncodings();
    void refusesBadDocuments_data();
    void refusesBadDocuments();
    void allowsAnExternalDoctypeWithoutFetchingIt();
    void readsTheCurrentScheme_data();
    void readsTheCurrentScheme();

    void sourceReadsEveryRcFile();
    void sourceFollowsTheAppsScheme();
    void sourceSaysMissingIsNotEmpty();
    void sourceRefusesWhatIsNotAFile();
    void sourceRefusesBrokenLinksOnTheWay();
    void sourceEnforcesTheSizeLimit();
    void sourceFailsWholeOnOneBadFile();
    void sourceRefusesAPathAsComponent();
};

void TestKxmlgui::readsOnlySavedActionProperties() {
    const QByteArray xml = R"(<?xml version="1.0"?>
<!DOCTYPE gui SYSTEM "kpartgui.dtd">
<gui name="konsole">
 <MenuBar><Action name="not_a_binding" shortcut="Ctrl+F"/></MenuBar>
 <ActionProperties scheme="Default">
  <Action name="edit_copy" shortcut="Ctrl+Alt+Shift+C"/>
  <Action name="only_text" text="Not a binding"/>
  <Action shortcut="Ctrl+N"/>
  <Menu><Action name="nested" shortcut="Ctrl+M"/></Menu>
 </ActionProperties>
</gui>)";
    const KxmlguiShortcuts result =
        parseKxmlguiShortcuts(xml, kGroup, kDefault);
    QVERIFY(result.error.isEmpty());
    QCOMPARE(shortcuts(result.binds), QStringList{"CTRL+ALT+SHIFT+C"});
    QCOMPARE(result.binds.first().description, QStringLiteral("edit_copy"));
    QCOMPARE(result.binds.first().group, kGroup);
    QVERIFY(result.notes.isEmpty());
}

void TestKxmlgui::alternatesBecomeSeparateBinds() {
    const KxmlguiShortcuts result = parseKxmlguiShortcuts(
        wrap(
            R"(<Action name="edit_copy" shortcut="Ctrl+Shift+C; Ctrl+Insert"/>)"),
        kGroup, kDefault);
    QCOMPARE(shortcuts(result.binds),
             (QStringList{"CTRL+SHIFT+C", "CTRL+Insert"}));
    QVERIFY(result.notes.isEmpty());
}

void TestKxmlgui::chordsAreNotedNotGuessed() {
    const KxmlguiShortcuts result = parseKxmlguiShortcuts(
        wrap(R"(<Action name="multi" shortcut="Ctrl+K, Ctrl+C; Alt+C"/>)"),
        kGroup, kDefault);
    QCOMPARE(shortcuts(result.binds), QStringList{"ALT+C"});
    QCOMPARE(result.notes.size(), 1);
    QVERIFY(result.notes.first().contains(QLatin1String("Ctrl+K, Ctrl+C")));
}

void TestKxmlgui::emptyShortcutIsADisabledNoteNotABind() {
    const KxmlguiShortcuts result = parseKxmlguiShortcuts(
        wrap(R"(<Action name="sigkill-signal" shortcut=""/>)"), kGroup,
        kDefault);
    QVERIFY(result.error.isEmpty());
    QVERIFY(result.binds.isEmpty());
    QCOMPARE(result.notes.size(), 1);
    QVERIFY(result.notes.first().contains(QLatin1String("sigkill-signal")));
}

void TestKxmlgui::otherSchemesAreNotedNotShown() {
    const QByteArray xml =
        "<gui>"
        R"(<ActionProperties scheme="Default"><Action name="a" shortcut="Alt+A"/></ActionProperties>)"
        R"(<ActionProperties scheme="Other"><Action name="a" shortcut="Alt+B"/>)"
        R"(<Action name="b" shortcut="Alt+C"/></ActionProperties>)"
        "</gui>";
    KxmlguiShortcuts result = parseKxmlguiShortcuts(xml, kGroup, kDefault);
    QCOMPARE(shortcuts(result.binds), QStringList{"ALT+A"});
    QCOMPARE(result.notes.size(), 1);
    QVERIFY(result.notes.first().contains(QLatin1String("Other")));

    result = parseKxmlguiShortcuts(xml, kGroup, QStringLiteral("Other"));
    QCOMPARE(shortcuts(result.binds), (QStringList{"ALT+B", "ALT+C"}));
    QVERIFY(result.notes.first().contains(QLatin1String("Default")));
}

void TestKxmlgui::actionPropertiesWithoutSchemeIsDefault() {
    const KxmlguiShortcuts result = parseKxmlguiShortcuts(
        R"(<gui><ActionProperties><Action name="n" shortcut="Alt+N"/></ActionProperties></gui>)",
        kGroup, kDefault);
    QCOMPARE(shortcuts(result.binds), QStringList{"ALT+N"});
}

void TestKxmlgui::keepsThePlusKey() {
    const KxmlguiShortcuts result = parseKxmlguiShortcuts(
        wrap(R"(<Action name="enlarge-font" shortcut="Ctrl++"/>)"), kGroup,
        kDefault);
    QCOMPARE(result.binds.size(), 1);
    QCOMPARE(result.binds.first().key, normalizeKey(QStringLiteral("+")));
    QCOMPARE(result.binds.first().modifiers, QStringList{"CTRL"});
}

void TestKxmlgui::decodesUnicodeAndCharacterReferences() {
    const KxmlguiShortcuts result = parseKxmlguiShortcuts(
        wrap(R"(<Action name="העתקה" shortcut="Ctrl+&lt;; Alt+&amp;"/>)",
             "עברית"),
        kGroup, QStringLiteral("עברית"));
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.binds.size(), 2);
    QCOMPARE(result.binds.at(0).key, QStringLiteral("<"));
    QCOMPARE(result.binds.at(1).key, QStringLiteral("&"));
    QCOMPARE(result.binds.at(0).description, QStringLiteral("העתקה"));
}

void TestKxmlgui::readsEncodings_data() {
    QTest::addColumn<QByteArray>("bytes");
    const QString body = QStringLiteral(
        R"(<gui><ActionProperties><Action name="copy" shortcut="Ctrl+Ö"/></ActionProperties></gui>)");
    QTest::newRow("utf-8 bom")
        << QByteArray("\xEF\xBB\xBF"
                      R"(<?xml version="1.0" encoding="UTF-8"?>)") +
               body.toUtf8();
    QStringEncoder utf16(QStringConverter::Utf16,
                         QStringEncoder::Flag::WriteBom);
    QTest::newRow("utf-16") << QByteArray(utf16.encode(
        QStringLiteral(R"(<?xml version="1.0" encoding="UTF-16"?>)") + body));
}

void TestKxmlgui::readsEncodings() {
    QFETCH(QByteArray, bytes);
    const KxmlguiShortcuts result =
        parseKxmlguiShortcuts(bytes, kGroup, kDefault);
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.binds.size(), 1);
    QCOMPARE(result.binds.first().key, normalizeKey(QStringLiteral("Ö")));
}

void TestKxmlgui::refusesBadDocuments_data() {
    QTest::addColumn<QByteArray>("bytes");
    QTest::newRow("empty") << QByteArray();
    QTest::newRow("unclosed") << QByteArray("<gui>");
    QTest::newRow("wrong root") << QByteArray("<notgui/>");
    QTest::newRow("internal entity") << QByteArray(
        R"(<!DOCTYPE gui [<!ENTITY x "Ctrl+X">]><gui><ActionProperties><Action name="a" shortcut="&x;"/></ActionProperties></gui>)");
    QTest::newRow("external entity") << QByteArray(
        R"(<!DOCTYPE gui [<!ENTITY x SYSTEM "file:///etc/passwd">]><gui/>)");
    QTest::newRow("parameter entity")
        << QByteArray(R"(<!DOCTYPE gui [<!ENTITY % p "x">]><gui/>)");
    QTest::newRow("undeclared entity") << QByteArray(
        R"(<gui><ActionProperties><Action name="a" shortcut="&x;"/></ActionProperties></gui>)");
    QStringEncoder utf16(QStringConverter::Utf16,
                         QStringEncoder::Flag::WriteBom);
    QTest::newRow("utf-16 entity") << QByteArray(utf16.encode(QStringLiteral(
        R"(<?xml version="1.0" encoding="UTF-16"?><!DOCTYPE gui [<!ENTITY x "y">]><gui/>)")));
    QTest::newRow("unknown encoding") << QByteArray(
        R"(<?xml version="1.0" encoding="made-up-encoding"?><gui/>)");
}

void TestKxmlgui::refusesBadDocuments() {
    QFETCH(QByteArray, bytes);
    const KxmlguiShortcuts result =
        parseKxmlguiShortcuts(bytes, kGroup, kDefault);
    QVERIFY(!result.error.isEmpty());
    QVERIFY(result.binds.isEmpty());
    QVERIFY(result.notes.isEmpty());
}

void TestKxmlgui::allowsAnExternalDoctypeWithoutFetchingIt() {
    // QXmlStreamReader never resolves a SYSTEM identifier; KDE writes one.
    const KxmlguiShortcuts result = parseKxmlguiShortcuts(
        R"(<!DOCTYPE gui SYSTEM "http://127.0.0.1:1/never"><gui/>)", kGroup,
        kDefault);
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
}

void TestKxmlgui::readsTheCurrentScheme_data() {
    QTest::addColumn<QByteArray>("rc");
    QTest::addColumn<QString>("scheme");
    QTest::newRow("empty") << QByteArray() << "Default";
    QTest::newRow("set") << QByteArray("[General]\nCurrent Scheme=Wrong\n"
                                       "[Shortcut Schemes]\n"
                                       "Current Scheme = Mine \n")
                         << "Mine";
    QTest::newRow("other section only")
        << QByteArray("[General]\nCurrent Scheme=Wrong\n") << "Default";
    QTest::newRow("blank value")
        << QByteArray("[Shortcut Schemes]\nCurrent Scheme=\n") << "Default";
}

void TestKxmlgui::readsTheCurrentScheme() {
    QFETCH(QByteArray, rc);
    QFETCH(QString, scheme);
    QCOMPARE(currentShortcutScheme(rc), scheme);
}

void TestKxmlgui::sourceReadsEveryRcFile() {
    QTemporaryDir home;
    const QString folder = home.path() + QLatin1String("/kxmlgui5/konsole");
    QVERIFY(QDir().mkpath(folder));
    QVERIFY(writeFile(folder + QLatin1String("/konsoleui.rc"),
                      wrap(R"(<Action name="new-window" shortcut="Alt+N"/>)")));
    QVERIFY(writeFile(folder + QLatin1String("/sessionui.rc"),
                      wrap(R"(<Action name="edit_copy" shortcut="Alt+C"/>)"
                           R"(<Action name="sigkill-signal" shortcut=""/>)")));
    QVERIFY(writeFile(folder + QLatin1String("/notes.txt"), "<broken"));

    QString error;
    const QList<Bind> binds =
        SourceKxmlgui(kGroup, home.path(), home.path()).read(&error);
    QCOMPARE(shortcuts(binds), (QStringList{"ALT+N", "ALT+C"}));
    QCOMPARE(binds.first().group, kGroup);
    QVERIFY(error.contains(QLatin1String("sessionui.rc")));
    QVERIFY(error.contains(QLatin1String("sigkill-signal")));
}

void TestKxmlgui::sourceFollowsTheAppsScheme() {
    QTemporaryDir home;
    const QString folder = home.path() + QLatin1String("/kxmlgui5/konsole");
    QVERIFY(QDir().mkpath(folder));
    QVERIFY(writeFile(
        folder + QLatin1String("/sessionui.rc"),
        "<gui>"
        R"(<ActionProperties><Action name="a" shortcut="Alt+A"/></ActionProperties>)"
        R"(<ActionProperties scheme="Mine"><Action name="a" shortcut="Alt+M"/></ActionProperties>)"
        "</gui>"));
    QVERIFY(writeFile(home.path() + QLatin1String("/konsolerc"),
                      "[Shortcut Schemes]\nCurrent Scheme=Mine\n"));
    QString error;
    const QList<Bind> binds =
        SourceKxmlgui(kGroup, home.path(), home.path()).read(&error);
    QCOMPARE(shortcuts(binds), QStringList{"ALT+M"});
}

void TestKxmlgui::sourceSaysMissingIsNotEmpty() {
    QTemporaryDir home;
    QString error;
    QVERIFY(
        SourceKxmlgui(kGroup, home.path(), home.path()).read(&error).isEmpty());
    QVERIFY(error.contains(QLatin1String("no saved shortcut")));
}

void TestKxmlgui::sourceRefusesWhatIsNotAFile() {
    QTemporaryDir home;
    const QString folder = home.path() + QLatin1String("/kxmlgui5/konsole");
    QVERIFY(QDir().mkpath(folder));
    const QString path = folder + QLatin1String("/sessionui.rc");
    QString error;

    QVERIFY(::mkfifo(QFile::encodeName(path).constData(), 0600) == 0);
    QVERIFY(
        SourceKxmlgui(kGroup, home.path(), home.path()).read(&error).isEmpty());
    QVERIFY2(error.contains(QLatin1String("not a regular file")),
             qPrintable(error));
    QVERIFY(QFile::remove(path));

    QVERIFY(QFile::link(home.path() + QLatin1String("/gone"), path));
    QVERIFY(
        SourceKxmlgui(kGroup, home.path(), home.path()).read(&error).isEmpty());
    QVERIFY2(error.contains(QLatin1String("broken symlink")),
             qPrintable(error));
    QVERIFY(QFile::remove(path));

    QVERIFY(QDir().mkdir(path));
    QVERIFY(
        SourceKxmlgui(kGroup, home.path(), home.path()).read(&error).isEmpty());
    QVERIFY2(error.contains(QLatin1String("not a regular file")),
             qPrintable(error));
}

void TestKxmlgui::sourceRefusesBrokenLinksOnTheWay() {
    QTemporaryDir home;
    QVERIFY(QFile::link(home.path() + QLatin1String("/gone"),
                        home.path() + QLatin1String("/kxmlgui5")));
    QString error;
    QVERIFY(
        SourceKxmlgui(kGroup, home.path(), home.path()).read(&error).isEmpty());
    QVERIFY2(error.contains(QLatin1String("broken symlink")),
             qPrintable(error));
}

void TestKxmlgui::sourceEnforcesTheSizeLimit() {
    QTemporaryDir home;
    const QString folder = home.path() + QLatin1String("/kxmlgui5/konsole");
    QVERIFY(QDir().mkpath(folder));
    const QString path = folder + QLatin1String("/sessionui.rc");
    const qsizetype limit = 1024 * 1024;
    const QByteArray frame = "<gui></gui>";

    QVERIFY(writeFile(path, "<gui>" + QByteArray(limit - frame.size(), ' ') +
                                "</gui>"));
    QString error;
    SourceKxmlgui(kGroup, home.path(), home.path()).read(&error);
    QVERIFY2(!error.contains(QLatin1String("limit")), qPrintable(error));

    QVERIFY(writeFile(
        path, "<gui>" + QByteArray(limit - frame.size() + 1, ' ') + "</gui>"));
    SourceKxmlgui(kGroup, home.path(), home.path()).read(&error);
    QVERIFY2(error.contains(QLatin1String("limit")), qPrintable(error));
}

void TestKxmlgui::sourceFailsWholeOnOneBadFile() {
    QTemporaryDir home;
    const QString folder = home.path() + QLatin1String("/kxmlgui5/konsole");
    QVERIFY(QDir().mkpath(folder));
    QVERIFY(writeFile(folder + QLatin1String("/a.rc"),
                      wrap(R"(<Action name="ok" shortcut="Alt+V"/>)")));
    QVERIFY(writeFile(folder + QLatin1String("/b.rc"), "<gui>"));
    QString error;
    QVERIFY(
        SourceKxmlgui(kGroup, home.path(), home.path()).read(&error).isEmpty());
    QVERIFY2(error.contains(QLatin1String("invalid XML")), qPrintable(error));
}

void TestKxmlgui::sourceRefusesAPathAsComponent() {
    QTemporaryDir home;
    QString error;
    QVERIFY(SourceKxmlgui(QStringLiteral("../x"), home.path(), home.path())
                .read(&error)
                .isEmpty());
    QVERIFY(error.contains(QLatin1String("not a component")));
}

QTEST_GUILESS_MAIN(TestKxmlgui)
#include "test_kxmlgui.moc"
