/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "managerwindow.h"

#include "remoteviewfactory.h"
#include "savedpasswords.h"
#include "securityform.h"
#include "sessionwindow.h"
#include "settings.h"

#include <KActionCollection>
#include <KConfigGroup>
#include <KLocalizedString>
#include <KMessageBox>
#include <KPluginFactory>
#include <KPluginMetaData>
#include <KStandardAction>

#include <QAction>
#include <QApplication>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

ManagerWindow::ManagerWindow(QWidget *parent)
    : KXmlGuiWindow(parent)
{
    loadProtocols();
    setCentralWidget(createForm());
    // Also closes the session windows
    KStandardAction::quit(qApp, &QApplication::closeAllWindows, actionCollection());
    auto *forgetAction = new QAction(QIcon::fromTheme(QStringLiteral("edit-clear-history")), i18nc("@action:inmenu", "Forget Saved Passwords…"), this);
    connect(forgetAction, &QAction::triggered, this, &ManagerWindow::forgetPasswords);
    actionCollection()->addAction(QStringLiteral("forget_passwords"), forgetAction);
    setupGUI(QSize(900, 600), Keys | StatusBar | Save | Create, QStringLiteral("remoraui.rc"));
}

QUrl ManagerWindow::parseAddress(const QString &address)
{
    const QUrl url(address.trimmed());
    const bool hasPath = !url.path().isEmpty() && url.path() != QLatin1String("/");
    if (!url.isValid() || url.scheme().isEmpty() || url.host().isEmpty() || hasPath) {
        return {};
    }
    return url;
}

QWidget *ManagerWindow::createForm()
{
    auto *form = new QWidget(this);
    auto *layout = new QFormLayout(form);

    if (m_factories.isEmpty()) {
        layout->addRow(new QLabel(i18nc("@info", "The RDP and VNC plugins were not found. Check that Remora is correctly installed."), form));
        return form;
    }

    m_address = new QLineEdit(form);
    m_address->setPlaceholderText(i18nc("@info:placeholder", "protocol://[user@]server[:port]"));
    m_address->setClearButtonEnabled(true);
    auto *connectButton = new QPushButton(QIcon::fromTheme(QStringLiteral("network-connect")), i18nc("@action:button", "Connect"), form);

    layout->addRow(i18nc("@label:textbox", "Address:"), m_address);
    layout->addRow(new QLabel(i18nc("@info %1 is a list such as rdp, vnc", "Supported protocols: %1", supportedProtocols()), form));
    m_security = new SecurityForm(form);
    layout->addRow(m_security);
    layout->addRow(connectButton);

    connect(connectButton, &QPushButton::clicked, this, &ManagerWindow::openSession);
    connect(m_address, &QLineEdit::returnPressed, this, &ManagerWindow::openSession);
    m_address->setFocus();
    return form;
}

QString ManagerWindow::supportedProtocols() const
{
    QStringList schemes;
    for (const RemoteViewFactory *factory : m_factories) {
        schemes.append(factory->scheme());
    }
    return schemes.join(QLatin1String(", "));
}

void ManagerWindow::loadProtocols()
{
    const QList<KPluginMetaData> plugins = KPluginMetaData::findPlugins(QStringLiteral("remora"));
    for (const KPluginMetaData &plugin : plugins) {
        // Not owned by this window, which can close before the sessions
        const auto result = KPluginFactory::instantiatePlugin<RemoteViewFactory>(plugin, qApp);
        if (result) {
            m_factories.append(result.plugin);
        } else {
            qWarning("Cannot load %s: %s", qPrintable(plugin.fileName()), qPrintable(result.errorString));
        }
    }
}

void ManagerWindow::openSession()
{
    const QUrl url = parseAddress(m_address->text());
    if (!url.isValid()) {
        KMessageBox::error(this, i18nc("@info", "This address is not valid. Use the form protocol://[user@]server[:port], for example rdp://alice@192.168.1.10:3389."));
        return;
    }

    for (RemoteViewFactory *factory : std::as_const(m_factories)) {
        if (factory->supportsUrl(url)) {
            KConfigGroup settings = Settings::self()->config()->group(QStringLiteral("hostpreferences")).group(url.toDisplayString(QUrl::StripTrailingSlash));
            m_security->save(settings);
            auto *window = new SessionWindow(factory, url, settings);
            window->open();
            return;
        }
    }
    KMessageBox::error(this, i18nc("@info", "Remora does not support the “%1” protocol. Supported protocols: %2", url.scheme(), supportedProtocols()));
}

void ManagerWindow::forgetPasswords()
{
    const QStringList keys = SavedPasswords::keys();
    if (keys.isEmpty()) {
        KMessageBox::information(this, i18nc("@info", "Remora has no saved passwords."));
        return;
    }

    const auto answer = KMessageBox::warningContinueCancelList(this,
                                                               i18nc("@info", "Remora will forget the passwords of these connections:"),
                                                               keys,
                                                               i18nc("@title:window", "Forget Saved Passwords"),
                                                               KGuiItem(i18nc("@action:button", "Forget"), QStringLiteral("edit-delete")));
    if (answer != KMessageBox::Continue) {
        return;
    }

    SavedPasswords::forgetAll(this, [this](const SavedPasswords::Result &result) {
        if (!result.errors.isEmpty()) {
            KMessageBox::errorList(this, i18nc("@info", "Some passwords could not be deleted from the keychain:"), result.errors);
        }
    });
}
