/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "forgetdialog.h"

#include "rememberedcertificates.h"

#include <KGuiItem>
#include <KLocalizedString>

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QLabel>
#include <QMap>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QUrlQuery>
#include <QVBoxLayout>

#include <algorithm>

namespace
{
enum EntryType {
    PasswordEntry = QTreeWidgetItem::UserType,
    CertificateEntry,
};

/** The key of a password or the file of a certificate. */
constexpr int EntryRole = Qt::UserRole;

struct Password {
    QUrl server; ///< Invalid if the key is not understood
    QString text;
};

QString accountOf(const QUrl &url)
{
    const QString domain = QUrlQuery(url).queryItemValue(QStringLiteral("domain"), QUrl::FullyDecoded);
    return domain.isEmpty() ? url.userName() : domain + QLatin1Char('\\') + url.userName();
}

/** Reads a key as the engine writes it. */
Password readPassword(const QString &key)
{
    static constexpr QLatin1StringView gatewayPrefix("GATEWAY");
    static constexpr QLatin1StringView tunnelPrefix("SSHTUNNEL");

    if (key.startsWith(gatewayPrefix)) {
        // The gateway comes last, even after the domain
        const qsizetype separator = key.lastIndexOf(QLatin1Char('/'));
        const QUrl url(key.mid(gatewayPrefix.size(), separator - gatewayPrefix.size()));
        const QString gateway = key.mid(separator + 1);
        const QString account = accountOf(url);
        return {.server = Machine::serverOf(url),
                .text = account.isEmpty() ? i18nc("@item:inlistbox %1 is a server", "Password of the gateway %1", gateway)
                                          : i18nc("@item:inlistbox %1 is a server, %2 an account", "Password of the gateway %1, for %2", gateway, account)};
    }
    if (key.startsWith(tunnelPrefix)) {
        const QUrl url(key.mid(tunnelPrefix.size()));
        const QString account = accountOf(url);
        return {.server = Machine::serverOf(url),
                .text = account.isEmpty() ? i18nc("@item:inlistbox", "Password of the SSH tunnel")
                                          : i18nc("@item:inlistbox %1 is an account", "Password of the SSH tunnel, for %1", account)};
    }
    const QUrl url(key);
    const QString account = accountOf(url);
    return {.server = Machine::serverOf(url),
            .text = account.isEmpty() ? i18nc("@item:inlistbox", "Password") : i18nc("@item:inlistbox %1 is an account", "Password of %1", account)};
}

QString serverText(const QUrl &server)
{
    return i18nc("@item:inlistbox %1 is a server and its port, %2 a protocol such as RDP", "%1 (%2)", server.authority(), server.scheme().toUpper());
}
}

ForgetDialog::ForgetDialog(const QStringList &passwords, const QStringList &certificates, const QList<Machine> &machines, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(i18nc("@title:window", "Forget Passwords and Certificates"));

    auto *explanation = new QLabel(i18nc("@info",
                                         "Remora will ask again for what it forgets, at the next connection. "
                                         "All the accounts of a server share its certificate."),
                                   this);
    explanation->setWordWrap(true);
    m_all = new QCheckBox(i18nc("@option:check", "Select All"), this);
    m_tree = new QTreeWidget(this);
    m_tree->setHeaderHidden(true);
    m_tree->setMinimumSize(fontMetrics().averageCharWidth() * 60, fontMetrics().height() * 16);

    // Sorted by server
    QMap<QString, QList<QTreeWidgetItem *>> servers;
    const auto addEntry = [&servers](const QUrl &server, const QString &fallback, const QString &text, const QString &entry, int type) {
        auto *item = new QTreeWidgetItem(type);
        item->setText(0, text);
        item->setToolTip(0, entry);
        item->setData(0, EntryRole, entry);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
        item->setCheckState(0, Qt::Unchecked);
        servers[server.isValid() ? serverText(server) : fallback].append(item);
    };
    for (const QString &key : passwords) {
        const Password password = readPassword(key);
        addEntry(password.server, key, password.text, key, PasswordEntry);
    }
    for (const QString &file : certificates) {
        addEntry(RememberedCertificates::server(file), QFileInfo(file).fileName(), i18nc("@item:inlistbox", "Certificate"), file, CertificateEntry);
    }

    QMap<QString, QStringList> names;
    for (const Machine &machine : machines) {
        const QUrl server = Machine::serverOf(machine.url());
        if (server.isValid()) {
            names[serverText(server)].append(machine.name);
        }
    }

    for (auto it = servers.cbegin(); it != servers.cend(); ++it) {
        auto *item = new QTreeWidgetItem(m_tree);
        const QStringList known = names.value(it.key());
        item->setText(0,
                      known.isEmpty() ? it.key()
                                      : i18nc("@item:inlistbox %1 is a server, %2 the names that the user gave to it",
                                              "%1: %2",
                                              it.key(),
                                              known.join(i18nc("@item:intext separator of a list of names", ", "))));
        item->setToolTip(0, item->text(0));
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable | Qt::ItemIsAutoTristate);
        item->addChildren(it.value());
    }
    m_tree->expandAll();

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_forget = buttons->addButton(QString(), QDialogButtonBox::AcceptRole);
    KGuiItem::assign(m_forget, KGuiItem(i18nc("@action:button", "Forget"), QStringLiteral("edit-delete")));

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(explanation);
    layout->addWidget(m_all);
    layout->addWidget(m_tree);
    layout->addWidget(buttons);

    connect(m_tree, &QTreeWidget::itemChanged, this, &ForgetDialog::updateState);
    connect(m_all, &QCheckBox::clicked, this, [this] {
        const QList<QTreeWidgetItem *> all = entries();
        const bool allChecked = std::all_of(all.begin(), all.end(), [](const QTreeWidgetItem *item) {
            return item->checkState(0) == Qt::Checked;
        });
        for (QTreeWidgetItem *item : all) {
            item->setCheckState(0, allChecked ? Qt::Unchecked : Qt::Checked);
        }
        updateState();
    });
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    updateState();
    m_tree->setFocus();
}

QStringList ForgetDialog::passwords() const
{
    return checkedEntries(PasswordEntry);
}

QStringList ForgetDialog::certificates() const
{
    return checkedEntries(CertificateEntry);
}

QList<QTreeWidgetItem *> ForgetDialog::entries() const
{
    QList<QTreeWidgetItem *> result;
    for (int row = 0; row < m_tree->topLevelItemCount(); ++row) {
        const QTreeWidgetItem *server = m_tree->topLevelItem(row);
        for (int child = 0; child < server->childCount(); ++child) {
            result.append(server->child(child));
        }
    }
    return result;
}

QStringList ForgetDialog::checkedEntries(int type) const
{
    QStringList result;
    const QList<QTreeWidgetItem *> all = entries();
    for (const QTreeWidgetItem *item : all) {
        if (item->type() == type && item->checkState(0) == Qt::Checked) {
            result.append(item->data(0, EntryRole).toString());
        }
    }
    return result;
}

void ForgetDialog::updateState()
{
    const QList<QTreeWidgetItem *> all = entries();
    const auto checked = std::count_if(all.begin(), all.end(), [](const QTreeWidgetItem *item) {
        return item->checkState(0) == Qt::Checked;
    });
    m_forget->setEnabled(checked > 0);

    const QSignalBlocker blocker(m_all);
    const bool partial = checked > 0 && checked < all.size();
    m_all->setTristate(partial); // The user cannot choose the middle state
    m_all->setCheckState(partial ? Qt::PartiallyChecked : checked > 0 ? Qt::Checked : Qt::Unchecked);
}
