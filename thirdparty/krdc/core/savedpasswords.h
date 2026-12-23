/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef SAVEDPASSWORDS_H
#define SAVEDPASSWORDS_H

#include "krdccore_export.h"

#include <QStringList>

#include <functional>

class QObject;
class QUrl;

/**
 * Remora: remembers which keychain entries exist, because QtKeychain cannot list them.
 * Only the names of the entries are kept in the settings, never the passwords.
 */
namespace SavedPasswords
{
/** Service name of all the entries. */
inline constexpr QLatin1StringView serviceName{"Remora"};

KRDCCORE_EXPORT QStringList keys();
/** The entries of all the accounts of a server, with those of its gateway and SSH tunnel. */
KRDCCORE_EXPORT QStringList keysForServer(const QUrl &url, int defaultPort);
KRDCCORE_EXPORT void add(const QString &key);
KRDCCORE_EXPORT void remove(const QString &key);

struct Result {
    int forgotten = 0;
    /** One message for each entry that could not be deleted. These entries stay listed. */
    QStringList errors;
};
/** Deletes these entries, then calls @p onFinished unless @p context was deleted. */
KRDCCORE_EXPORT void forget(const QStringList &keys, QObject *context, std::function<void(const Result &)> onFinished);
/** Deletes every listed entry, then calls @p onFinished unless @p context was deleted. */
KRDCCORE_EXPORT void forgetAll(QObject *context, std::function<void(const Result &)> onFinished);
}

#endif
