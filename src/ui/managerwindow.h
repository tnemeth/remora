/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <KXmlGuiWindow>

#include <QUrl>

class QLineEdit;
class RemoteViewFactory;
class SecurityForm;

/**
 * Main window. For now it only connects to a typed address; the list of machines
 * will replace this form.
 */
class ManagerWindow : public KXmlGuiWindow
{
    Q_OBJECT

public:
    explicit ManagerWindow(QWidget *parent = nullptr);

    /** Reads "protocol://[user@]server[:port]". Returns an invalid URL on error. */
    static QUrl parseAddress(const QString &address);

private:
    QWidget *createForm();
    void loadProtocols();
    QString supportedProtocols() const;
    void openSession();
    void forgetPasswords();

    QLineEdit *m_address = nullptr;
    SecurityForm *m_security = nullptr;
    QList<RemoteViewFactory *> m_factories;
};
