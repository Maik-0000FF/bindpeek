// SPDX-FileCopyrightText: 2026 shlomalone
// SPDX-License-Identifier: GPL-3.0-or-later

#include "SourceKdeApp.h"

#include "SourceKde.h"

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusVariant>
#include <QRegularExpression>
#include <QSet>
#include <QXmlStreamReader>

namespace bindpeek {
namespace {

constexpr char kIntrospectable[] = "org.freedesktop.DBus.Introspectable";
constexpr char kProperties[] = "org.freedesktop.DBus.Properties";
constexpr char kActionInterface[] = "org.qtproject.Qt.QAction";
constexpr char kAppObject[] = "/MainApplication";
constexpr char kCoreAppInterface[] = "org.qtproject.Qt.QCoreApplication";
constexpr char kGuiAppInterface[] = "org.qtproject.Qt.QGuiApplication";
constexpr char kMainWindowPrefix[] = "MainWindow";

// An app busy in its event loop must not hold the caller for D-Bus's default
// 25 seconds.
constexpr int kCallTimeoutMs = 1000;

// "org.kde.konsole-1234" -> "-1234".
const QRegularExpression &pidSuffix() {
    static const QRegularExpression suffix(QStringLiteral("-\\d+$"));
    return suffix;
}

QDBusMessage call(const QString &service, const QString &path,
                  const char *interface, const char *method,
                  const QVariantList &arguments = {}) {
    QDBusMessage message = QDBusMessage::createMethodCall(
        service, path, QLatin1String(interface), QLatin1String(method));
    message.setArguments(arguments);
    return QDBusConnection::sessionBus().call(message, QDBus::Block,
                                              kCallTimeoutMs);
}

QStringList children(const QString &service, const QString &path) {
    const QDBusReply<QString> xml =
        call(service, path, kIntrospectable, "Introspect");
    return xml.isValid() ? introspectChildren(xml.value()) : QStringList();
}

// Properties.Get of one string property; empty when unanswered.
QString stringProperty(const QString &service, const QString &path,
                       const char *interface, const char *property) {
    const QDBusReply<QDBusVariant> reply =
        call(service, path, kProperties, "Get",
             {QLatin1String(interface), QLatin1String(property)});
    return reply.isValid() ? reply.value().variant().toString() : QString();
}

// QKeySequence goes over the bus as a struct of one int array, (ai).
QList<int> decodeShortcut(const QVariant &value) {
    QList<int> keys;
    if (!value.canConvert<QDBusArgument>()) {
        return keys;
    }
    const QDBusArgument argument = value.value<QDBusArgument>();
    argument.beginStructure();
    argument >> keys;
    argument.endStructure();
    return keys;
}

// Every action of every main window one process exports.
void appendActions(const QString &service, QList<AppAction> *out) {
    const QString root =
        QLatin1Char('/') + stringProperty(service, QLatin1String(kAppObject),
                                          kCoreAppInterface, "applicationName");
    for (const QString &window : children(service, root)) {
        if (!window.startsWith(QLatin1String(kMainWindowPrefix))) {
            continue;
        }
        const QString actionsPath =
            root + QLatin1Char('/') + window + QStringLiteral("/actions");
        for (const QString &name : children(service, actionsPath)) {
            const QDBusReply<QVariantMap> properties =
                call(service, actionsPath + QLatin1Char('/') + name,
                     kProperties, "GetAll", {QLatin1String(kActionInterface)});
            if (!properties.isValid()) {
                continue;
            }
            out->append(
                {name,
                 properties.value().value(QStringLiteral("text")).toString(),
                 decodeShortcut(
                     properties.value().value(QStringLiteral("shortcut")))});
        }
    }
}

} // namespace

QString stripMnemonic(const QString &text) {
    QString plain;
    plain.reserve(text.size());
    for (qsizetype index = 0; index < text.size(); ++index) {
        if (text.at(index) == QLatin1Char('&')) {
            ++index; // drop the marker; "&&" keeps its second '&'
            if (index == text.size()) {
                break;
            }
        }
        plain.append(text.at(index));
    }
    return plain;
}

bool isAppService(const QString &service, const QString &appId) {
    if (appId.isEmpty() || !service.startsWith(appId)) {
        return false;
    }
    const QString rest = service.mid(appId.size());
    return rest.isEmpty() || pidSuffix().match(rest).capturedStart() == 0;
}

QStringList introspectChildren(const QString &xml) {
    QStringList names;
    QXmlStreamReader reader(xml);
    int depth = 0;
    while (!reader.atEnd()) {
        const QXmlStreamReader::TokenType token = reader.readNext();
        if (token == QXmlStreamReader::StartElement) {
            ++depth;
            // Depth 2: a <node> directly inside the root <node>.
            if (depth == 2 && reader.name() == QLatin1String("node")) {
                const QString name =
                    reader.attributes().value(QLatin1String("name")).toString();
                if (!name.isEmpty()) {
                    names.append(name);
                }
            }
        } else if (token == QXmlStreamReader::EndElement) {
            --depth;
        }
    }
    return names;
}

QList<Bind> appActionBinds(const QList<AppAction> &actions,
                           const QString &group, int *invalid) {
    QList<KdeLiveShortcut> shortcuts;
    QSet<QString> seen;
    for (const AppAction &action : actions) {
        if (seen.contains(action.name)) {
            continue;
        }
        seen.insert(action.name);
        // The global reader already turns key codes into binds; an app action
        // is the same shape with the app as its component.
        shortcuts.append({action.name, stripMnemonic(action.text), group, group,
                          action.keys});
    }
    return kdeBindsFromLive(shortcuts, invalid);
}

SourceKdeApp::SourceKdeApp(QString appId) : m_appId(std::move(appId)) {}

QString SourceKdeApp::name() const { return m_appId; }

QList<Bind> SourceKdeApp::read(QString *error) const {
    // A bus name with a pid asks only that process; a plain id asks them all.
    const bool singleProcess = pidSuffix().match(m_appId).hasMatch();
    const QString appId = QString(m_appId).remove(pidSuffix());

    QList<AppAction> actions;
    QString group;
    const QStringList services =
        QDBusConnection::sessionBus().interface()->registeredServiceNames();
    for (const QString &service : services) {
        if (singleProcess ? service != m_appId
                          : !isAppService(service, appId)) {
            continue;
        }
        if (group.isEmpty()) {
            group = stringProperty(service, QLatin1String(kAppObject),
                                   kGuiAppInterface, "applicationDisplayName");
        }
        appendActions(service, &actions);
    }
    if (group.isEmpty()) {
        group = appId;
    }

    int invalid = 0;
    const QList<Bind> binds = appActionBinds(actions, group, &invalid);
    if (error != nullptr) {
        if (actions.isEmpty()) {
            *error = QCoreApplication::translate(
                         "SourceKdeApp",
                         "%1 is not running or exports no actions on the "
                         "session bus")
                         .arg(m_appId);
        } else if (binds.isEmpty()) {
            *error =
                QCoreApplication::translate(
                    "SourceKdeApp", "%1: no exported action has a shortcut")
                    .arg(m_appId);
        } else if (invalid > 0) {
            *error =
                QCoreApplication::translate(
                    "SourceKdeApp", "%1: skipped %n unreadable shortcut(s)",
                    nullptr, invalid)
                    .arg(m_appId);
        }
    }
    return binds;
}

} // namespace bindpeek
