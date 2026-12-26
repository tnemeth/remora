/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "formsummary.h"

#include <QWidget>

class KConfigGroup;
class ProblemList;
class QCheckBox;
class QComboBox;
class QGroupBox;
class QLineEdit;
class QSpinBox;

/** The route to the remote desktop, and settings that few machines need. The fields depend on the protocol. */
class AdvancedForm : public QWidget
{
    Q_OBJECT

public:
    explicit AdvancedForm(QWidget *parent = nullptr);

    void setProtocol(const QString &protocol);
    /** The compression settings only count with the custom quality, which the display settings choose. */
    void setCustomQuality(bool custom);

    /** Reads the settings of the engine. */
    void load(const KConfigGroup &group);
    /** Writes them. A setting at its default, unused, or of the other protocol, is removed. */
    void save(KConfigGroup &group) const;
    /** The settings that have an effect. */
    FormSummary::Lines summary() const;

Q_SIGNALS:
    void tunnelChanged(bool used);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QWidget *createSession();
    QGroupBox *createCompression();
    QGroupBox *createGateway();
    QGroupBox *createProxy();
    QGroupBox *createTunnel();
    bool isRdp() const;
    void updateProblems();

    QCheckBox *m_autoReconnect = nullptr;

    QString m_protocol;
    bool m_customQuality = false;

    // RDP only
    QWidget *m_session = nullptr;
    QCheckBox *m_console = nullptr;
    QCheckBox *m_preventLock = nullptr;
    QGroupBox *m_gateway = nullptr;
    QLineEdit *m_gatewayServer = nullptr;
    QLineEdit *m_gatewayAccount = nullptr;
    QLineEdit *m_gatewayDomain = nullptr;
    QComboBox *m_gatewayTransport = nullptr;
    QGroupBox *m_proxy = nullptr;
    QLineEdit *m_proxyServer = nullptr;
    QLineEdit *m_proxyAccount = nullptr;
    QComboBox *m_proxyType = nullptr;

    // VNC only
    QGroupBox *m_compression = nullptr;
    QWidget *m_compressionFields = nullptr;
    QSpinBox *m_compressionLevel = nullptr;
    QCheckBox *m_jpeg = nullptr;
    QSpinBox *m_jpegQuality = nullptr;

    QGroupBox *m_tunnel = nullptr;
    QLineEdit *m_tunnelAccount = nullptr;
    QSpinBox *m_tunnelPort = nullptr;
    QCheckBox *m_tunnelLoopback = nullptr;

    ProblemList *m_problems = nullptr;
};
