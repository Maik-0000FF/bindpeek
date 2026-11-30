// SPDX-FileCopyrightText: 2026 shlomalone
// SPDX-License-Identifier: GPL-3.0-or-later

#include "KeyboardKeys.h"

#include <QHash>

namespace bindpeek {

namespace {

constexpr char kSideApp[] = "app";
constexpr char kSideGlobal[] = "global";

} // namespace

QString physicalKeyOf(const QString &key) {
    // US ANSI: the shifted symbol and the key it is printed on, and the
    // spellings different sources use for one key.
    static const QHash<QString, QString> shifted = {
        {QStringLiteral("Escape"), QStringLiteral("Esc")},
        {QStringLiteral("Delete"), QStringLiteral("Del")},
        {QStringLiteral("Insert"), QStringLiteral("Ins")},
        {QStringLiteral("PgDn"), QStringLiteral("PgDown")},
        {QStringLiteral("!"), QStringLiteral("1")},
        {QStringLiteral("@"), QStringLiteral("2")},
        {QStringLiteral("#"), QStringLiteral("3")},
        {QStringLiteral("$"), QStringLiteral("4")},
        {QStringLiteral("%"), QStringLiteral("5")},
        {QStringLiteral("^"), QStringLiteral("6")},
        {QStringLiteral("&"), QStringLiteral("7")},
        {QStringLiteral("*"), QStringLiteral("8")},
        {QStringLiteral("("), QStringLiteral("9")},
        {QStringLiteral(")"), QStringLiteral("0")},
        {QStringLiteral("_"), QStringLiteral("-")},
        {QStringLiteral("+"), QStringLiteral("=")},
        {QStringLiteral("Plus"), QStringLiteral("=")},
        {QStringLiteral("~"), QStringLiteral("`")},
        {QStringLiteral("{"), QStringLiteral("[")},
        {QStringLiteral("}"), QStringLiteral("]")},
        {QStringLiteral("|"), QStringLiteral("\\")},
        {QStringLiteral(":"), QStringLiteral(";")},
        {QStringLiteral("\""), QStringLiteral("'")},
        {QStringLiteral("<"), QStringLiteral(",")},
        {QStringLiteral(">"), QStringLiteral(".")},
        {QStringLiteral("?"), QStringLiteral("/")},
    };
    return shifted.value(key, key);
}

QVariantMap keyboardKeys(const QList<Bind> &binds, qsizetype appCount,
                         const QStringList &held) {
    QVariantMap keys;
    if (held.isEmpty()) {
        return keys;
    }
    const QStringList wanted = orderModifiers(held);
    for (qsizetype at = 0; at < binds.size(); ++at) {
        const Bind &bind = binds.at(at);
        if (bind.modifiers != wanted) {
            continue;
        }
        const QString id = physicalKeyOf(bind.key);
        QVariantMap entry = keys.value(id).toMap();
        const QLatin1String side(at < appCount ? kSideApp : kSideGlobal);
        QStringList descriptions = entry.value(side).toStringList();
        descriptions.append(bind.description);
        entry.insert(side, descriptions);
        keys.insert(id, entry);
    }
    return keys;
}

} // namespace bindpeek
