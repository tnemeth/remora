/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "savedpasswords.h"

#include "settings.h"

#include <KConfigGroup>

#include <QCoreApplication>
#include <QTimer>
#include <QUrl>

#include <qt6keychain/keychain.h>

#include <memory>
#include <utility>

static KConfigGroup savedPasswordsGroup()
{
    KSharedConfig::Ptr config = Settings::self()->sharedConfig();
    // Another Remora process may have changed the list
    config->reparseConfiguration();
    return config->group(QStringLiteral("SavedPasswords"));
}

static QStringList readKeys(const KConfigGroup &group)
{
    return group.readEntry("Keys", QStringList());
}

QStringList SavedPasswords::keys()
{
    return readKeys(savedPasswordsGroup());
}

QStringList SavedPasswords::keysForServer(const QUrl &url, int defaultPort)
{
    // Prefixes of the engine, which become a part of the scheme
    const QString scheme = url.scheme();
    const QStringList schemes{scheme, QLatin1String("gateway") + scheme, QLatin1String("sshtunnel") + scheme};
    QStringList found = keys();
    found.removeIf([&](const QString &key) {
        const QUrl other(key);
        return !schemes.contains(other.scheme()) || other.host() != url.host() || other.port(defaultPort) != url.port(defaultPort);
    });
    return found;
}

void SavedPasswords::add(const QString &key)
{
    KConfigGroup group = savedPasswordsGroup();
    QStringList keys = readKeys(group);
    if (keys.contains(key)) {
        return;
    }
    keys.append(key);
    group.writeEntry("Keys", keys);
    group.sync();
}

void SavedPasswords::remove(const QString &key)
{
    KConfigGroup group = savedPasswordsGroup();
    QStringList keys = readKeys(group);
    if (keys.removeAll(key) == 0) {
        return;
    }
    if (keys.isEmpty()) {
        group.deleteEntry("Keys");
    } else {
        group.writeEntry("Keys", keys);
    }
    group.sync();
}

namespace
{
struct Progress {
    QStringList remaining;
    SavedPasswords::Result result;
    std::function<void(const SavedPasswords::Result &)> onFinished;
};

// One at a time, so that a locked wallet asks only once
void forgetNext(QObject *context, const std::shared_ptr<Progress> &progress)
{
    if (progress->remaining.isEmpty()) {
        progress->onFinished(progress->result);
        return;
    }

    const QString key = progress->remaining.takeFirst();
    // Not a child of the context: QtKeychain backends may not support deleting a running job
    auto *job = new QKeychain::DeletePasswordJob(SavedPasswords::serviceName, qApp);
    job->setKey(key);
    QObject::connect(job, &QKeychain::Job::finished, context, [context, progress, job, key] {
        switch (job->error()) {
        case QKeychain::NoError:
            ++progress->result.forgotten;
            SavedPasswords::remove(key);
            break;
        case QKeychain::EntryNotFound:
            SavedPasswords::remove(key);
            break;
        default:
            progress->result.errors.append(key + QLatin1String(": ") + job->errorString());
            break;
        }
        forgetNext(context, progress);
    });
    job->start();
}
}

void SavedPasswords::forgetAll(QObject *context, std::function<void(const Result &)> onFinished)
{
    forget(keys(), context, std::move(onFinished));
}

void SavedPasswords::forget(const QStringList &keys, QObject *context, std::function<void(const Result &)> onFinished)
{
    auto progress = std::make_shared<Progress>();
    progress->remaining = keys;
    progress->onFinished = std::move(onFinished);
    // Never calls back before returning, even with nothing to delete
    QTimer::singleShot(0, context, [context, progress] {
        forgetNext(context, progress);
    });
}
