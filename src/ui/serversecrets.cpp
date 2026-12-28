/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    serversecrets.cpp
 *  \brief   Reading of the keys of the saved passwords, and search of the useless entries.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-24
 */

#include "serversecrets.h"

#include "rememberedcertificates.h"

#include <KLocalizedString>

#include <QUrlQuery>


/**
 *  \brief Finds the account in an address.
 *
 * @param url  address, with the domain as a parameter if there is one
 * @return     the account with its domain, as DOMAIN\\user, or an empty text
 */
static QString accountOf(const QUrl &url)
{
    const QString domain = QUrlQuery(url).queryItemValue(QStringLiteral("domain"), QUrl::FullyDecoded);
    return domain.isEmpty() ? url.userName() : domain + QLatin1Char('\\') + url.userName();
}


ServerSecrets::Password ServerSecrets::readPassword(const QString &key)
{
    // As the engine writes them
    static constexpr QLatin1StringView gatewayPrefix("GATEWAY");
    static constexpr QLatin1StringView tunnelPrefix("SSHTUNNEL");
    static constexpr QLatin1StringView clientKeyPrefix("CLIENTKEY");
    static constexpr QLatin1StringView proxyPrefix("PROXY");

    if (key.startsWith(gatewayPrefix)) {
        // The gateway comes last, even after the domain
        const qsizetype separator = key.lastIndexOf(QLatin1Char('/'));
        const QUrl url(key.mid(gatewayPrefix.size(), separator - gatewayPrefix.size()));
        const QString gateway = key.mid(separator + 1);
        const QString account = accountOf(url);
        return {.server = Machine::serverOf(url),
                .account = account,
                .text = account.isEmpty() ? i18nc("@item:inlistbox %1 is a server", "Password of the gateway %1", gateway)
                                          : i18nc("@item:inlistbox %1 is a server, %2 an account", "Password of the gateway %1, for %2", gateway, account)};
    }
    if (key.startsWith(tunnelPrefix)) {
        const QUrl url(key.mid(tunnelPrefix.size()));
        const QString account = accountOf(url);
        return {.server = Machine::serverOf(url),
                .account = account,
                .text = account.isEmpty() ? i18nc("@item:inlistbox", "Password of the SSH tunnel")
                                          : i18nc("@item:inlistbox %1 is an account", "Password of the SSH tunnel, for %1", account)};
    }
    if (key.startsWith(clientKeyPrefix)) {
        return {.server = Machine::serverOf(QUrl(key.mid(clientKeyPrefix.size()))),
                .account = {},
                .text = i18nc("@item:inlistbox", "Passphrase of the client key"),
                .forAllAccounts = true};
    }
    if (key.startsWith(proxyPrefix)) {
        // The proxy comes last, as account@server
        const qsizetype separator = key.lastIndexOf(QLatin1Char('/'));
        const QString proxy = key.mid(separator + 1);
        const qsizetype accountEnd = proxy.indexOf(QLatin1Char('@'));
        return {.server = Machine::serverOf(QUrl(key.mid(proxyPrefix.size(), separator - proxyPrefix.size()))),
                .account = {},
                .text = i18nc("@item:inlistbox %1 is a server, %2 an account",
                              "Password of the proxy server %1, for %2",
                              proxy.mid(accountEnd + 1),
                              QUrl::fromPercentEncoding(proxy.left(accountEnd).toLatin1())),
                .forAllAccounts = true};
    }
    const QUrl url(key);
    const QString account = accountOf(url);
    return {.server = Machine::serverOf(url),
            .account = account,
            .text = account.isEmpty() ? i18nc("@item:inlistbox", "Password") : i18nc("@item:inlistbox %1 is an account", "Password of %1", account)};
}


ServerSecrets::Entries ServerSecrets::usedOnlyBy(const Machine &machine, const QList<Machine> &others, const Entries &all)
{
    const QUrl server = Machine::serverOf(machine.url());
    if (!server.isValid()) {
        return {};
    }
    const QString account = accountOf(machine.url());
    bool sharesServer = false;
    for (const Machine &other : others) {
        const QUrl url = other.url();
        if (Machine::serverOf(url) != server) {
            continue;
        }
        if (accountOf(url) == account) {
            return {};
        }
        sharesServer = true;
    }

    Entries result;
    for (const QString &key : all.passwords) {
        const Password password = readPassword(key);
        // Without another machine, this includes the accounts typed when connecting
        if (password.server == server && (!sharesServer || (!password.forAllAccounts && password.account == account))) {
            result.passwords.append(key);
        }
    }
    if (!sharesServer) {
        for (const QString &file : all.certificates) {
            if (RememberedCertificates::server(file) == server) {
                result.certificates.append(file);
            }
        }
    }
    return result;
}

