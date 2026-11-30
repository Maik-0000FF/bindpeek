// SPDX-FileCopyrightText: 2026 Shlomo Hess
// SPDX-License-Identifier: GPL-3.0-or-later

#include "SourceKxmlgui.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QStandardPaths>
#include <QXmlStreamReader>

namespace bindpeek {
namespace {

// Larger than any file KDE writes here by orders of magnitude.
constexpr qint64 kMaxFileBytes = 1024 * 1024;

// The scheme kxmlgui uses when nothing else is set, and the one an
// <ActionProperties> without a scheme attribute belongs to.
constexpr char kDefaultScheme[] = "Default";

// QKeySequence::listToString() joins alternates with this, and
// QKeySequence::toString() joins the keys of a chord with the second.
constexpr char kAlternateSeparator[] = "; ";
constexpr char kChordSeparator[] = ", ";

// Element depth of <gui>, <ActionProperties> and <Action>.
constexpr int kDepthRoot = 1;
constexpr int kDepthProperties = 2;
constexpr int kDepthAction = 3;

// Turns one saved shortcut attribute into binds, or into notes saying why not.
void addShortcut(const QString &action, const QString &shortcut,
                 const QString &group, KxmlguiShortcuts *result) {
    if (shortcut.trimmed().isEmpty()) {
        result->notes.append(
            QCoreApplication::translate("SourceKxmlgui", "%1 is disabled")
                .arg(action));
        return;
    }
    const QStringList alternates =
        shortcut.split(QLatin1String(kAlternateSeparator), Qt::SkipEmptyParts);
    for (const QString &alternate : alternates) {
        const QString single = alternate.trimmed();
        if (single.isEmpty()) {
            continue;
        }
        if (single.contains(QLatin1String(kChordSeparator))) {
            result->notes.append(QCoreApplication::translate(
                                     "SourceKxmlgui", "%1: chord %2 not shown")
                                     .arg(action, single));
            continue;
        }
        Bind bind;
        if (!splitKdeShortcut(single, &bind)) {
            result->notes.append(
                QCoreApplication::translate("SourceKxmlgui",
                                            "%1: unreadable shortcut %2")
                    .arg(action, single));
            continue;
        }
        bind.description = action;
        bind.group = group;
        result->binds.append(bind);
    }
}

// Fails with a message when the document type declares entities. Qt would
// expand internal ones; none belongs in a file KDE wrote, so any is refused.
bool dtdIsHarmless(const QXmlStreamReader &reader) {
    return reader.entityDeclarations().isEmpty() &&
           !reader.text().contains(QLatin1String("<!ENTITY"),
                                   Qt::CaseInsensitive);
}

// A path that does not exist because a link on the way to it points nowhere.
// Without this check it would read as "no saved shortcuts", which is a claim.
QString brokenLinkOnTheWay(const QString &path) {
    QString current = QDir::cleanPath(path);
    while (!current.isEmpty() && current != QLatin1String("/")) {
        const QFileInfo info(current);
        if (info.isSymLink() && !info.exists()) {
            return current;
        }
        if (info.exists()) {
            return QString();
        }
        current = info.path();
    }
    return QString();
}

// Reads a regular file of bounded size. Sets *error and returns false
// otherwise; a FIFO is refused before it is opened, so nothing waits on it.
bool readBounded(const QString &path, QByteArray *content, QString *error) {
    const QFileInfo info(path);
    if (info.isSymLink() && !info.exists()) {
        *error =
            QCoreApplication::translate("SourceKxmlgui", "%1: broken symlink")
                .arg(path);
        return false;
    }
    if (!info.isFile()) {
        *error = QCoreApplication::translate("SourceKxmlgui",
                                             "%1: not a regular file")
                     .arg(path);
        return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        *error = QCoreApplication::translate("SourceKxmlgui", "%1: %2")
                     .arg(path, file.errorString());
        return false;
    }
    *content = file.read(kMaxFileBytes + 1);
    if (content->size() > kMaxFileBytes) {
        *error = QCoreApplication::translate("SourceKxmlgui",
                                             "%1: exceeds the 1 MiB limit")
                     .arg(path);
        return false;
    }
    return true;
}

} // namespace

KxmlguiShortcuts parseKxmlguiShortcuts(const QByteArray &xml,
                                       const QString &group,
                                       const QString &scheme) {
    KxmlguiShortcuts result;
    // Overrides of schemes not shown, counted per scheme.
    QMap<QString, int> otherSchemes;
    QXmlStreamReader reader(xml);
    int depth = 0;
    // Scheme of the <ActionProperties> being read; null outside of one.
    QString currentScheme;

    while (!reader.atEnd()) {
        switch (reader.readNext()) {
        case QXmlStreamReader::DTD:
            if (!dtdIsHarmless(reader)) {
                return {{},
                        {},
                        QCoreApplication::translate(
                            "SourceKxmlgui",
                            "entity declarations are not allowed")};
            }
            break;
        case QXmlStreamReader::StartElement: {
            ++depth;
            const QStringView element = reader.name();
            const QXmlStreamAttributes attributes = reader.attributes();
            if (depth == kDepthRoot && element != QLatin1String("gui")) {
                return {{},
                        {},
                        QCoreApplication::translate("SourceKxmlgui",
                                                    "expected a gui document")};
            }
            if (depth == kDepthProperties &&
                element == QLatin1String("ActionProperties")) {
                currentScheme =
                    attributes.hasAttribute(QLatin1String("scheme"))
                        ? attributes.value(QLatin1String("scheme")).toString()
                        : QString::fromLatin1(kDefaultScheme);
            }
            const QString action =
                attributes.value(QLatin1String("name")).toString();
            if (depth == kDepthAction && !currentScheme.isNull() &&
                element == QLatin1String("Action") && !action.isEmpty() &&
                attributes.hasAttribute(QLatin1String("shortcut"))) {
                if (currentScheme == scheme) {
                    addShortcut(
                        action,
                        attributes.value(QLatin1String("shortcut")).toString(),
                        group, &result);
                } else {
                    ++otherSchemes[currentScheme];
                }
            }
            break;
        }
        case QXmlStreamReader::EndElement:
            if (depth == kDepthProperties) {
                currentScheme = QString();
            }
            --depth;
            break;
        default:
            break;
        }
    }

    if (reader.hasError()) {
        return {{},
                {},
                QCoreApplication::translate("SourceKxmlgui",
                                            "invalid XML (line %1: %2)")
                    .arg(reader.lineNumber())
                    .arg(reader.errorString())};
    }
    for (auto it = otherSchemes.cbegin(); it != otherSchemes.cend(); ++it) {
        result.notes.append(QCoreApplication::translate(
                                "SourceKxmlgui",
                                "%n saved shortcut(s) of scheme %1 not shown",
                                nullptr, it.value())
                                .arg(it.key()));
    }
    return result;
}

// ponytail: a plain line scan, not KConfig. It sees the user's own rc file
// only, not a scheme set system-wide under XDG_CONFIG_DIRS, and ignores
// KConfig's [$i] markers and escapes; neither shows up in a scheme name KDE
// writes. Switch to KConfig if one ever does.
QString currentShortcutScheme(const QByteArray &appRc) {
    bool inSection = false;
    const QList<QByteArray> lines = appRc.split('\n');
    for (const QByteArray &raw : lines) {
        const QByteArray line = raw.trimmed();
        if (line.startsWith('[')) {
            inSection = (line == "[Shortcut Schemes]");
            continue;
        }
        const qsizetype equals = line.indexOf('=');
        if (inSection && equals > 0 &&
            line.left(equals).trimmed() == "Current Scheme") {
            const QString value =
                QString::fromUtf8(line.mid(equals + 1)).trimmed();
            if (!value.isEmpty()) {
                return value;
            }
        }
    }
    return QString::fromLatin1(kDefaultScheme);
}

SourceKxmlgui::SourceKxmlgui(QString component, QString dataHome,
                             QString configHome)
    : m_component(std::move(component)),
      m_dataHome(dataHome.isEmpty() ? QStandardPaths::writableLocation(
                                          QStandardPaths::GenericDataLocation)
                                    : std::move(dataHome)),
      m_configHome(configHome.isEmpty()
                       ? QStandardPaths::writableLocation(
                             QStandardPaths::GenericConfigLocation)
                       : std::move(configHome)) {}

QString SourceKxmlgui::name() const { return m_component; }

// Inputs read() is measured against (tests/test_kxmlgui.cpp):
//
//   situation                                  | result
//   -------------------------------------------|------------------------------
//   folder missing                             | empty + "no saved shortcut"
//   folder or a parent is a dangling link      | empty + "broken symlink"
//   *.rc is a FIFO, folder, dangling link      | empty + the reason
//   *.rc over 1 MiB, malformed, has entities   | empty + the reason
//   several *.rc files                         | binds of all, in name order
//   disabled action, chord, other scheme       | left out, named in *error
QList<Bind> SourceKxmlgui::read(QString *error) const {
    QString ignored;
    QString &message = (error != nullptr) ? *error : ignored;
    message.clear();

    if (m_component.isEmpty() || m_component.contains(QLatin1Char('/')) ||
        m_component.startsWith(QLatin1Char('.'))) {
        message = QCoreApplication::translate("SourceKxmlgui",
                                              "%1: not a component name")
                      .arg(m_component);
        return {};
    }

    const QString folder =
        m_dataHome + QLatin1String("/kxmlgui5/") + m_component;
    if (!QFileInfo(folder).isDir()) {
        const QString broken = brokenLinkOnTheWay(folder);
        if (!broken.isEmpty()) {
            message = QCoreApplication::translate("SourceKxmlgui",
                                                  "%1: broken symlink")
                          .arg(broken);
        } else if (QFileInfo::exists(folder)) {
            message =
                QCoreApplication::translate("SourceKxmlgui", "%1: not a folder")
                    .arg(folder);
        } else {
            message =
                QCoreApplication::translate(
                    "SourceKxmlgui",
                    "%1: no saved shortcut to show (defaults are not read)")
                    .arg(folder);
        }
        return {};
    }

    QString scheme = QString::fromLatin1(kDefaultScheme);
    const QString appRc =
        m_configHome + QLatin1Char('/') + m_component + QLatin1String("rc");
    if (QFileInfo::exists(appRc)) {
        QByteArray content;
        if (!readBounded(appRc, &content, &message)) {
            return {};
        }
        scheme = currentShortcutScheme(content);
    }

    // System and hidden entries are listed on purpose: a FIFO or a dangling
    // link named *.rc must be refused by name, not skipped without a word.
    const QStringList files = QDir(folder).entryList(
        {QStringLiteral("*.rc")},
        QDir::AllEntries | QDir::System | QDir::Hidden | QDir::NoDotAndDotDot,
        QDir::Name);

    QList<Bind> binds;
    QStringList notes;
    for (const QString &fileName : files) {
        const QString path = folder + QLatin1Char('/') + fileName;
        QByteArray content;
        if (!readBounded(path, &content, &message)) {
            return {};
        }
        const KxmlguiShortcuts parsed =
            parseKxmlguiShortcuts(content, m_component, scheme);
        if (!parsed.error.isEmpty()) {
            message = QCoreApplication::translate("SourceKxmlgui", "%1: %2")
                          .arg(path, parsed.error);
            return {};
        }
        binds.append(parsed.binds);
        for (const QString &note : parsed.notes) {
            notes.append(QCoreApplication::translate("SourceKxmlgui", "%1: %2")
                             .arg(fileName, note));
        }
    }

    if (binds.isEmpty()) {
        notes.prepend(
            QCoreApplication::translate(
                "SourceKxmlgui",
                "%1: no saved shortcut to show (defaults are not read)")
                .arg(folder));
    }
    message = notes.join(QLatin1String(kNoteSeparator));
    return binds;
}

} // namespace bindpeek
