/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    advancedform.h
 *  \brief   Page of the server settings about the connection: gateway, proxy, SSH tunnel and
 *           session.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */


#ifndef REMORA_ADVANCEDFORM_H
#define REMORA_ADVANCEDFORM_H

#include "formsummary.h"

#include <QWidget>

class KConfigGroup;
class ProblemList;
class QCheckBox;
class QComboBox;
class QGroupBox;
class QLineEdit;
class QSpinBox;


/**
 *  \brief The route to the remote desktop, and settings that few machines need.
 *
 *      The fields depend on the protocol.
 */
class AdvancedForm : public QWidget
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the page, with the fields of RDP.
     *
     * @param parent  owner of this widget
     */
    explicit AdvancedForm(QWidget *parent = nullptr);

    /**
     *  \brief Shows the fields of a protocol and hides the others.
     *
     * @param protocol  URL scheme of the protocol, see Machine::protocols()
     */
    void setProtocol(const QString &protocol);

    /**
     *  \brief Reads the settings of the engine.
     *
     * @param group  settings of a machine
     */
    void load(const KConfigGroup &group);

    /**
     *  \brief Writes the settings of the engine.
     *
     *      A setting at its default, unused, or of the other protocol, is removed.
     *
     * @param group  settings of a machine
     */
    void save(KConfigGroup &group) const;

    /**
     *  \brief Describes the settings that have an effect.
     *
     * @return  the labels and values, in the order of the page
     */
    FormSummary::Lines summary() const;

Q_SIGNALS:
    /**
     *  \brief Emitted when the user turns the SSH tunnel on or off.
     *
     * @param used  whether the tunnel is on
     */
    void tunnelChanged(bool used);

protected:
    /**
     *  \brief Keeps the mouse wheel from changing a field that the user is not in.
     *
     * @param watched  field that receives the event
     * @param event    event to check
     * @return         whether the event stops here, in which case the page scrolls instead
     */
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    /**
     *  \brief Creates the options of the RDP session.
     *
     * @return  the part of the page with these options
     */
    QWidget *createSession();

    /**
     *  \brief Creates the fields of the Remote Desktop Gateway.
     *
     * @return  the part of the page with these fields
     */
    QGroupBox *createGateway();

    /**
     *  \brief Creates the fields of the proxy server.
     *
     * @return  the part of the page with these fields
     */
    QGroupBox *createProxy();

    /**
     *  \brief Creates the fields of the SSH tunnel.
     *
     * @return  the part of the page with these fields
     */
    QGroupBox *createTunnel();

    /**
     *  \brief Tells which protocol the page is for.
     *
     * @return  whether it is RDP, otherwise it is VNC
     */
    bool isRdp() const;

    /**
     *  \brief Shows what is missing or cannot be used together.
     */
    void updateProblems();

    QCheckBox *m_autoReconnect = nullptr; /*!< Whether to reconnect after a lost session. */
    QCheckBox *m_recordHistory = nullptr; /*!< Whether to record the connections.         */

    QString m_protocol; /*!< URL scheme of the current protocol. */

    // RDP only
    QWidget *m_session = nullptr;            /*!< Part with the options of the session.            */
    QCheckBox *m_console = nullptr;          /*!< Whether to use the console session.              */
    QCheckBox *m_preventLock = nullptr;      /*!< Whether to keep the session from locking.        */
    QGroupBox *m_gateway = nullptr;          /*!< Part of the gateway, checked if it is used.      */
    QLineEdit *m_gatewayServer = nullptr;    /*!< Address of the gateway.                          */
    QLineEdit *m_gatewayAccount = nullptr;   /*!< Account on the gateway.                          */
    QLineEdit *m_gatewayDomain = nullptr;    /*!< Domain of this account.                          */
    QComboBox *m_gatewayTransport = nullptr; /*!< How to talk to the gateway.                      */
    QGroupBox *m_proxy = nullptr;            /*!< Part of the proxy server, checked if it is used. */
    QLineEdit *m_proxyServer = nullptr;      /*!< Address of the proxy server.                     */
    QLineEdit *m_proxyAccount = nullptr;     /*!< Account on the proxy server.                     */
    QComboBox *m_proxyType = nullptr;        /*!< HTTP or SOCKS.                                   */

    // Both protocols
    QGroupBox *m_tunnel = nullptr;         /*!< Part of the SSH tunnel, checked if it is used.            */
    QLineEdit *m_tunnelAccount = nullptr;  /*!< Account on the SSH server.                                */
    QSpinBox *m_tunnelPort = nullptr;      /*!< Port of the SSH server.                                   */
    QCheckBox *m_tunnelLoopback = nullptr; /*!< Whether to connect to 127.0.0.1 at the end of the tunnel. */

    ProblemList *m_problems = nullptr; /*!< What the user must correct. */
};


#endif // REMORA_ADVANCEDFORM_H

