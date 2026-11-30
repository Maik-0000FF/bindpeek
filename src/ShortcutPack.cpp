// SPDX-FileCopyrightText: 2026 shlomalone
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ShortcutPack.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace bindpeek {

namespace {

// micro's names for keys that the packs spell differently.
QString microKeyName(const QString &key) {
    static const QHash<QString, QString> names = {
        {QStringLiteral("PageUp"), QStringLiteral("PgUp")},
        {QStringLiteral("PageDown"), QStringLiteral("PgDown")},
        {QStringLiteral("Delete"), QStringLiteral("Del")},
        {QStringLiteral("Insert"), QStringLiteral("Ins")},
        {QStringLiteral("Escape"), QStringLiteral("Esc")},
        {QStringLiteral("Enter"), QStringLiteral("Return")},
    };
    return names.value(key, key);
}

} // namespace

QString packHeading(const QString &name) {
    return QCoreApplication::translate("ShortcutPack",
                                       "%1 (documented defaults)")
        .arg(name);
}

ShortcutPack parsePack(const QByteArray &json, int *invalid) {
    ShortcutPack pack;
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    const QString name = root.value(QStringLiteral("name")).toString();
    if (name.isEmpty()) {
        return pack;
    }
    pack.name = name;
    pack.checkedVersion =
        root.value(QStringLiteral("checkedVersion")).toString();
    const QString heading = packHeading(name);
    for (const QJsonValue &value :
         root.value(QStringLiteral("binds")).toArray()) {
        const QJsonObject entry = value.toObject();
        Bind bind;
        // A modifier on its own is a key only for KDE's launcher; in a pack
        // it means the entry lost its key ("Ctrl+").
        if (!splitKdeShortcut(entry.value(QStringLiteral("keys")).toString(),
                              &bind) ||
            !normalizeModifier(bind.key).isEmpty()) {
            ++*invalid;
            continue;
        }
        bind.description =
            entry.value(QStringLiteral("description")).toString();
        bind.group = heading;
        const QString action = entry.value(QStringLiteral("action")).toString();
        if (!action.isEmpty()) {
            pack.actionOf.insert(shortcutText(bind), action);
        }
        pack.binds.append(bind);
    }
    return pack;
}

ShortcutPack builtInPack(const QString &program) {
    // Only names a pack can have: no path separators, nothing hidden.
    if (program.isEmpty() || program.contains(QLatin1Char('/')) ||
        program.startsWith(QLatin1Char('.'))) {
        return {};
    }
    QFile file(QStringLiteral(":/packs/%1.json").arg(program.toLower()));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    int invalid = 0;
    return parsePack(file.readAll(), &invalid);
}

QString microKeyToShortcut(const QString &microKey) {
    QString rest = microKey.trimmed();
    QStringList parts;
    // Both spellings micro accepts: "Ctrl-s" and "CtrlShiftUp".
    bool found = true;
    while (found) {
        found = false;
        for (const QString &modifier :
             {QStringLiteral("Ctrl"), QStringLiteral("Alt"),
              QStringLiteral("Shift")}) {
            if (rest.startsWith(modifier) && rest.size() > modifier.size()) {
                parts.append(modifier);
                rest = rest.mid(modifier.size());
                if (rest.startsWith(QLatin1Char('-'))) {
                    rest = rest.mid(1);
                }
                found = true;
            }
        }
    }
    if (rest.isEmpty() || parts.isEmpty()) {
        return {};
    }
    parts.append(rest.size() == 1 ? rest.toUpper() : microKeyName(rest));
    return parts.join(QLatin1Char('+'));
}

QList<Bind> applyMicroBindings(const ShortcutPack &pack,
                               const QByteArray &bindingsJson) {
    QList<Bind> binds = pack.binds;
    const QJsonObject overrides =
        QJsonDocument::fromJson(bindingsJson).object();
    for (auto it = overrides.begin(); it != overrides.end(); ++it) {
        const QString action = it.value().toString();
        Bind bind;
        if (action.isEmpty() ||
            !splitKdeShortcut(microKeyToShortcut(it.key()), &bind)) {
            continue; // a mouse button, a chord, or not a plain action
        }
        const QString text = shortcutText(bind);
        binds.removeIf(
            [&](const Bind &old) { return shortcutText(old) == text; });
        if (action == QLatin1String("None")) {
            continue;
        }
        bind.description =
            QCoreApplication::translate("ShortcutPack", "%1 (your binding)")
                .arg(action);
        bind.group = packHeading(pack.name);
        binds.prepend(bind);
    }
    return binds;
}

} // namespace bindpeek
