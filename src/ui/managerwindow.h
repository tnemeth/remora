/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <KXmlGuiWindow>

#include <QUrl>

class QComboBox;
class QLineEdit;
class RemoteViewFactory;

/**
 * Main window. For now it only connects to a typed address; the list of machines
 * will replace this form.
 */
class ManagerWindow : public KXmlGuiWindow
{
    Q_OBJECT

public:
    explicit ManagerWindow(QWidget *parent = nullptr);

    /** Reads "[user@]host[:port]", with or without "protocol://". Returns an invalid URL on error. */
    static QUrl parseAddress(const QString &protocol, const QString &address);

private:
    QWidget *createForm();
    void loadProtocols();
    void openSession();
    void forgetPasswords();

    QComboBox *m_protocol = nullptr;
    QLineEdit *m_address = nullptr;
    QList<RemoteViewFactory *> m_factories;
};
