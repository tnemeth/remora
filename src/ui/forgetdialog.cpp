/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    forgetdialog.cpp
 *  \brief   Content of the dialog that lists the passwords and certificates by server.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-24
 */

#include "forgetdialog.h"

#include "rememberedcertificates.h"
#include "serversecrets.h"
#include "wrappedtext.h"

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
#include <QVBoxLayout>

#include <algorithm>


namespace
{
/*! Kinds of rows below a server. */
enum EntryType {
    PasswordEntry = QTreeWidgetItem::UserType, /*!< Saved password.         */
    CertificateEntry,                          /*!< Remembered certificate. */
};


/*! Role of the data of a row: the key of a password or the file of a certificate. */
constexpr int EntryRole = Qt::UserRole;


/**
 *  \brief Describes a server.
 *
 * @param server  protocol, host and port of the server
 * @return        a text such as "example.org:3389 (RDP)"
 */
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
    keepAllLines(explanation);
    m_all = new QCheckBox(i18nc("@option:check", "Select all"), this);
    m_tree = new QTreeWidget(this);
    m_tree->setHeaderHidden(true);
    m_tree->setMinimumSize(fontMetrics().averageCharWidth() * 60, fontMetrics().height() * 6);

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
        const ServerSecrets::Password password = ServerSecrets::readPassword(key);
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
    resize(sizeHint() + QSize(0, fontMetrics().height() * 6)); // To see more of the list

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

