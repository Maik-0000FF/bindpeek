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
constexpr char kMenuBarPath[] = "/MenuBar";
constexpr char kDbusMenuInterface[] = "com.canonical.dbusmenu";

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

// Walks one (ia{sv}av) node of a DBusMenu layout and everything below it.
//
// An entry inside a submenu is named with that submenu in front ("Copy Input
// To › None"): its own label alone often means nothing on the panel. The
// top-level menus (File, Edit) are left out; they add length, not meaning.
void walkMenuLayout(const QDBusArgument &node, const QString &parent, int depth,
                    QList<MenuItem> *out) {
    int id = 0;
    QVariantMap properties;
    node.beginStructure();
    node >> id >> properties;
    // Raw, markers kept: menuItemBinds() strips them once for the whole path.
    const QString label = properties.value(QStringLiteral("label")).toString();
    // Depth 0 is the root, 1 a top-level menu, 2 its entries.
    const QString path = depth < 2 || parent.isEmpty()
                             ? label
                             : parent + QStringLiteral(" › ") + label;
    node.beginArray();
    while (!node.atEnd()) {
        QDBusVariant child;
        node >> child;
        walkMenuLayout(child.variant().value<QDBusArgument>(),
                       depth < 2 ? QString() : path, depth + 1, out);
    }
    node.endArray();
    node.endStructure();

    const QVariant shortcut = properties.value(QStringLiteral("shortcut"));
    if (!shortcut.canConvert<QDBusArgument>()) {
        return;
    }
    MenuItem item;
    item.label = path;
    shortcut.value<QDBusArgument>() >> item.shortcut;
    out->append(item);
}

// Every menu entry with a shortcut of every menu bar one process shares.
// GetLayout only reads the menu as it stands; nothing is opened or activated.
void appendMenuItems(const QString &service, QList<MenuItem> *out) {
    for (const QString &menu : children(service, QLatin1String(kMenuBarPath))) {
        const QDBusMessage reply = call(
            service, QLatin1String(kMenuBarPath) + QLatin1Char('/') + menu,
            kDbusMenuInterface, "GetLayout",
            {0, -1,
             QStringList{QStringLiteral("label"), QStringLiteral("shortcut")}});
        if (reply.type() != QDBusMessage::ReplyMessage ||
            reply.arguments().size() < 2) {
            continue;
        }
        walkMenuLayout(reply.arguments().at(1).value<QDBusArgument>(),
                       QString(), 0, out);
    }
}

} // namespace

QString stripMenuMnemonic(const QString &label) {
    QString plain;
    plain.reserve(label.size());
    for (qsizetype index = 0; index < label.size(); ++index) {
        if (label.at(index) == QLatin1Char('_')) {
            ++index; // drop the marker; "__" keeps its second '_'
            if (index == label.size()) {
                break;
            }
        }
        plain.append(label.at(index));
    }
    return plain;
}

QList<Bind> menuItemBinds(const QList<MenuItem> &items, const QString &group,
                          int *invalid) {
    QList<Bind> binds;
    for (const MenuItem &item : items) {
        if (item.shortcut.isEmpty()) {
            continue;
        }
        Bind bind;
        if (item.shortcut.size() > 1 ||
            !splitKdeShortcut(item.shortcut.first().join(QLatin1Char('+')),
                              &bind)) {
            ++*invalid;
            continue;
        }
        bind.description = stripMenuMnemonic(item.label);
        bind.group = group;
        binds.append(bind);
    }
    return binds;
}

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
    QList<MenuItem> menuItems;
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
        appendMenuItems(service, &menuItems);
        appendActions(service, &actions);
    }
    if (group.isEmpty()) {
        group = appId;
    }

    // The menu first: it is the fuller list, with the labels the user sees.
    // An exported action adds only what the menu does not already show.
    int invalid = 0;
    QList<Bind> binds = menuItemBinds(menuItems, group, &invalid);
    QSet<QString> shown;
    for (const Bind &bind : std::as_const(binds)) {
        shown.insert(shortcutText(bind));
    }
    for (const Bind &bind : appActionBinds(actions, group, &invalid)) {
        if (!shown.contains(shortcutText(bind))) {
            binds.append(bind);
        }
    }
    if (error != nullptr) {
        if (actions.isEmpty() && menuItems.isEmpty()) {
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
