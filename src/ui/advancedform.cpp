/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "advancedform.h"

#include "disconnectedpage.h"
#include "problemlist.h"

#include <KConfigGroup>
#include <KLocalizedString>

#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

// Values that the engine reads. Its RDP and VNC plugins define them, which the window cannot link to.

// "gatewayTransportType"
static constexpr int AnyTransport = 0; // Default
static constexpr int HttpTransport = 1;
static constexpr int RpcTransport = 2;

// "proxyProtocol"
static constexpr int HttpProxy = 0; // Default
static constexpr int SocksProxy = 1;

static constexpr int DefaultCompressionLevel = 5;
static constexpr int DefaultJpegQuality = 7;
static constexpr int DefaultSshPort = 22;

static QLineEdit *createText(const QString &name, const QString &placeholder, QWidget *parent)
{
    auto *edit = new QLineEdit(parent);
    edit->setObjectName(name);
    edit->setPlaceholderText(placeholder);
    // Placeholders do not count in the width of a field
    edit->setMinimumWidth(edit->fontMetrics().horizontalAdvance(placeholder) + 5 * edit->fontMetrics().averageCharWidth());
    return edit;
}

static QSpinBox *createNumber(const QString &name, int minimum, int maximum, int value, QWidget *parent)
{
    auto *number = new QSpinBox(parent);
    number->setObjectName(name);
    number->setRange(minimum, maximum);
    number->setValue(value);
    return number;
}

static QFormLayout *createLayout(QWidget *parent)
{
    auto *layout = new QFormLayout(parent);
    layout->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    return layout;
}

static QGroupBox *createRoute(const QString &name, const QString &title, QWidget *parent)
{
    auto *group = new QGroupBox(title, parent);
    group->setObjectName(name);
    group->setCheckable(true);
    group->setChecked(false);
    return group;
}

static void select(QComboBox *choice, int value)
{
    choice->setCurrentIndex(std::max(0, choice->findData(value)));
}

static void saveUnlessDefault(KConfigGroup &group, const char *key, int value, int defaultValue)
{
    if (value != defaultValue) {
        group.writeEntry(key, value);
    }
}

static void saveUnlessEmpty(KConfigGroup &group, const char *key, const QLineEdit *edit)
{
    if (const QString text = edit->text().trimmed(); !text.isEmpty()) {
        group.writeEntry(key, text);
    }
}

/** Reads the address as the engine does, which refuses to connect if it cannot use it. */
static bool isServer(const QString &text)
{
    const QUrl url = QUrl::fromUserInput(text.trimmed());
    return !url.host().isEmpty() && url.port() != 0;
}

AdvancedForm::AdvancedForm(QWidget *parent)
    : QWidget(parent)
{
    m_autoReconnect = new QCheckBox(i18nc("@option:check", "Reconnect automatically"), this);
    m_autoReconnect->setObjectName(QStringLiteral("autoReconnect"));
    m_session = createSession();
    m_compression = createCompression();
    m_gateway = createGateway();
    m_proxy = createProxy();
    m_tunnel = createTunnel();

    // All of this does not fit on a small screen
    auto *content = new QWidget(this);
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins({});
    for (QWidget *part : {static_cast<QWidget *>(m_autoReconnect), m_session, static_cast<QWidget *>(m_compression), static_cast<QWidget *>(m_gateway), static_cast<QWidget *>(m_proxy), static_cast<QWidget *>(m_tunnel)}) {
        contentLayout->addWidget(part);
    }
    contentLayout->addStretch();
    auto *scrollArea = new QScrollArea(this);
    scrollArea->setFrameStyle(QFrame::NoFrame);
    scrollArea->setWidgetResizable(true);
    scrollArea->setWidget(content);
    scrollArea->setMinimumWidth(content->minimumSizeHint().width() + scrollArea->verticalScrollBar()->sizeHint().width());

    // Turning the wheel over a field scrolls the page, unless the user is in this field
    for (QWidget *field : {static_cast<QWidget *>(m_gatewayTransport), static_cast<QWidget *>(m_proxyType), static_cast<QWidget *>(m_tunnelPort)}) {
        field->setFocusPolicy(Qt::StrongFocus);
        field->installEventFilter(this);
    }

    m_problems = new ProblemList(QStringLiteral("advancedProblems"), 5, this);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins({});
    layout->addWidget(scrollArea);
    layout->addWidget(m_problems);

    for (const QGroupBox *route : {m_gateway, m_proxy, m_tunnel}) {
        connect(route, &QGroupBox::toggled, this, &AdvancedForm::updateProblems);
    }
    connect(m_tunnel, &QGroupBox::toggled, this, &AdvancedForm::tunnelChanged);
    connect(m_gatewayServer, &QLineEdit::textChanged, this, &AdvancedForm::updateProblems);
    connect(m_proxyServer, &QLineEdit::textChanged, this, &AdvancedForm::updateProblems);
    setCustomQuality(false);
    setProtocol(QStringLiteral("rdp"));
}

QWidget *AdvancedForm::createSession()
{
    auto *session = new QWidget(this);
    m_console = new QCheckBox(i18nc("@option:check", "Connect to the console (administration) session"), session);
    m_console->setObjectName(QStringLiteral("console"));
    m_console->setToolTip(i18nc("@info:tooltip", "The session used to manage a Windows server, instead of a new user session."));
    m_preventLock = new QCheckBox(i18nc("@option:check", "Keep the remote session from locking"), session);
    m_preventLock->setObjectName(QStringLiteral("preventLock"));
    m_preventLock->setToolTip(i18nc("@info:tooltip", "Moves the remote pointer every few minutes, so that the session does not look idle."));

    auto *layout = new QVBoxLayout(session);
    layout->setContentsMargins({});
    layout->addWidget(m_console);
    layout->addWidget(m_preventLock);
    return session;
}

QGroupBox *AdvancedForm::createCompression()
{
    auto *group = new QGroupBox(i18nc("@title:group", "Custom quality"), this);
    auto *hint = new QLabel(i18nc("@info", "Used when the quality is \"Custom\" on the Display page."), group);
    hint->setWordWrap(true);

    m_compressionFields = new QWidget(group);
    m_compressionLevel = createNumber(QStringLiteral("compressionLevel"), 0, 9, DefaultCompressionLevel, m_compressionFields);
    m_compressionLevel->setToolTip(i18nc("@info:tooltip", "From 0 (none) to 9 (smallest data, but more work for both computers)."));
    m_jpeg = new QCheckBox(i18nc("@option:check", "Allow JPEG compression, which loses details"), m_compressionFields);
    m_jpeg->setObjectName(QStringLiteral("jpeg"));
    m_jpeg->setChecked(true);
    m_jpegQuality = createNumber(QStringLiteral("jpegQuality"), 0, 9, DefaultJpegQuality, m_compressionFields);
    m_jpegQuality->setToolTip(i18nc("@info:tooltip", "From 0 (worst image) to 9 (best image)."));
    connect(m_jpeg, &QCheckBox::toggled, m_jpegQuality, &QWidget::setEnabled);

    QFormLayout *fields = createLayout(m_compressionFields);
    fields->setContentsMargins({});
    fields->addRow(i18nc("@label:spinbox", "Compression level:"), m_compressionLevel);
    fields->addRow(QString(), m_jpeg);
    fields->addRow(i18nc("@label:spinbox", "JPEG quality:"), m_jpegQuality);

    auto *layout = new QVBoxLayout(group);
    layout->addWidget(hint);
    layout->addWidget(m_compressionFields);
    return group;
}

QGroupBox *AdvancedForm::createGateway()
{
    QGroupBox *group = createRoute(QStringLiteral("gateway"), i18nc("@title:group", "Connect through a Remote Desktop Gateway"), this);
    m_gatewayServer = createText(QStringLiteral("gatewayServer"), i18nc("@info:placeholder", "server[:port]"), group);
    m_gatewayAccount = createText(QStringLiteral("gatewayAccount"), i18nc("@info:placeholder", "Same as for the remote desktop"), group);
    m_gatewayDomain = createText(QStringLiteral("gatewayDomain"), QString(), group);
    m_gatewayTransport = new QComboBox(group);
    m_gatewayTransport->setObjectName(QStringLiteral("gatewayTransport"));
    m_gatewayTransport->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_gatewayTransport->addItem(i18nc("@item:inlistbox gateway transport", "Automatic"), AnyTransport);
    m_gatewayTransport->addItem(i18nc("@item:inlistbox gateway transport", "HTTP"), HttpTransport);
    m_gatewayTransport->addItem(i18nc("@item:inlistbox gateway transport", "RPC"), RpcTransport);

    QFormLayout *layout = createLayout(group);
    layout->addRow(i18nc("@label:textbox", "Server:"), m_gatewayServer);
    layout->addRow(i18nc("@label:textbox", "Account:"), m_gatewayAccount);
    layout->addRow(i18nc("@label:textbox", "Domain:"), m_gatewayDomain);
    layout->addRow(i18nc("@label:listbox", "Transport:"), m_gatewayTransport);
    return group;
}

QGroupBox *AdvancedForm::createProxy()
{
    QGroupBox *group = createRoute(QStringLiteral("proxy"), i18nc("@title:group", "Connect through a proxy server"), this);
    m_proxyServer = createText(QStringLiteral("proxyServer"), i18nc("@info:placeholder", "server[:port]"), group);
    m_proxyAccount = createText(QStringLiteral("proxyAccount"), i18nc("@info:placeholder", "None"), group);
    m_proxyAccount->setToolTip(i18nc("@info:tooltip", "Remora does not support the proxy servers that ask for a password."));
    m_proxyType = new QComboBox(group);
    m_proxyType->setObjectName(QStringLiteral("proxyType"));
    m_proxyType->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_proxyType->addItem(i18nc("@item:inlistbox proxy type", "HTTP"), HttpProxy);
    m_proxyType->addItem(i18nc("@item:inlistbox proxy type", "SOCKS"), SocksProxy);

    QFormLayout *layout = createLayout(group);
    layout->addRow(i18nc("@label:listbox", "Type:"), m_proxyType);
    layout->addRow(i18nc("@label:textbox", "Server:"), m_proxyServer);
    layout->addRow(i18nc("@label:textbox", "Account:"), m_proxyAccount);
    return group;
}

QGroupBox *AdvancedForm::createTunnel()
{
    QGroupBox *group = createRoute(QStringLiteral("tunnel"), i18nc("@title:group", "Connect through an SSH tunnel"), this);
    group->setToolTip(i18nc("@info:tooltip", "Encrypts the connection with the SSH server of the remote computer. The SSH server uses the host given on the General page."));
    m_tunnelAccount = createText(QStringLiteral("tunnelAccount"), i18nc("@info:placeholder", "Same name as on this computer"), group);
    m_tunnelPort = createNumber(QStringLiteral("tunnelPort"), 1, 65535, DefaultSshPort, group);
    m_tunnelPort->setToolTip(i18nc("@info:tooltip", "The port of the SSH server, usually 22. The port of the remote desktop is on the General page."));
    m_tunnelLoopback = new QCheckBox(i18nc("@option:check", "The remote desktop only accepts local connections"), group);
    m_tunnelLoopback->setObjectName(QStringLiteral("tunnelLoopback"));
    m_tunnelLoopback->setToolTip(i18nc("@info:tooltip", "At the end of the tunnel, connects to 127.0.0.1 instead of the host given on the General page."));

    QFormLayout *layout = createLayout(group);
    layout->addRow(i18nc("@label:textbox", "SSH account:"), m_tunnelAccount);
    layout->addRow(i18nc("@label:spinbox", "SSH port:"), m_tunnelPort);
    layout->addRow(QString(), m_tunnelLoopback);
    return group;
}

void AdvancedForm::setProtocol(const QString &protocol)
{
    m_protocol = protocol;
    for (QWidget *part : {m_session, static_cast<QWidget *>(m_gateway), static_cast<QWidget *>(m_proxy)}) {
        part->setVisible(isRdp());
    }
    m_compression->setVisible(!isRdp());
    m_autoReconnect->setToolTip(DisconnectedPage::autoReconnectToolTip(protocol));
    updateProblems();
}

void AdvancedForm::setCustomQuality(bool custom)
{
    m_customQuality = custom;
    m_compressionFields->setEnabled(custom);
}

void AdvancedForm::load(const KConfigGroup &group)
{
    m_autoReconnect->setChecked(group.readEntry("autoReconnect", false));
    m_console->setChecked(group.readEntry("consoleMode", false));
    m_preventLock->setChecked(group.readEntry("PreventSessionLock", false));

    m_gateway->setChecked(group.readEntry("useGateway", false));
    m_gatewayServer->setText(group.readEntry("gatewayServer", QString()));
    m_gatewayAccount->setText(group.readEntry("gatewayUsername", QString()));
    m_gatewayDomain->setText(group.readEntry("gatewayDomain", QString()));
    select(m_gatewayTransport, group.readEntry("gatewayTransportType", AnyTransport));

    m_proxy->setChecked(group.readEntry("useProxy", false));
    m_proxyServer->setText(group.readEntry("proxyHost", QString()));
    m_proxyAccount->setText(group.readEntry("proxyUsername", QString()));
    select(m_proxyType, group.readEntry("proxyProtocol", HttpProxy));

    m_compressionLevel->setValue(group.readEntry("compressLevel", DefaultCompressionLevel));
    m_jpeg->setChecked(group.readEntry("enableJpeg", true));
    m_jpegQuality->setValue(group.readEntry("jpegQuality", DefaultJpegQuality));

    m_tunnel->setChecked(group.readEntry("use_ssh_tunnel", false));
    m_tunnelAccount->setText(group.readEntry("ssh_tunnel_user_name", QString()));
    m_tunnelPort->setValue(group.readEntry("ssh_tunnel_port", DefaultSshPort));
    m_tunnelLoopback->setChecked(group.readEntry("use_ssh_tunnel_loopback", false));
}

void AdvancedForm::save(KConfigGroup &group) const
{
    for (const char *key : {"autoReconnect",
                            "consoleMode",
                            "PreventSessionLock",
                            "useGateway",
                            "gatewayServer",
                            "gatewayUsername",
                            "gatewayDomain",
                            "gatewayTransportType",
                            "useProxy",
                            "proxyHost",
                            "proxyUsername",
                            "proxyProtocol",
                            "compressLevel",
                            "enableJpeg",
                            "jpegQuality",
                            "use_ssh_tunnel",
                            "ssh_tunnel_user_name",
                            "ssh_tunnel_port",
                            "use_ssh_tunnel_loopback"}) {
        group.deleteEntry(key);
    }

    if (m_autoReconnect->isChecked()) {
        group.writeEntry("autoReconnect", true);
    }
    if (m_tunnel->isChecked()) {
        group.writeEntry("use_ssh_tunnel", true);
        saveUnlessEmpty(group, "ssh_tunnel_user_name", m_tunnelAccount);
        saveUnlessDefault(group, "ssh_tunnel_port", m_tunnelPort->value(), DefaultSshPort);
        if (m_tunnelLoopback->isChecked()) {
            group.writeEntry("use_ssh_tunnel_loopback", true);
        }
    }

    if (!isRdp()) {
        if (m_customQuality) {
            saveUnlessDefault(group, "compressLevel", m_compressionLevel->value(), DefaultCompressionLevel);
            if (m_jpeg->isChecked()) {
                saveUnlessDefault(group, "jpegQuality", m_jpegQuality->value(), DefaultJpegQuality);
            } else {
                group.writeEntry("enableJpeg", false);
            }
        }
        return;
    }

    if (m_console->isChecked()) {
        group.writeEntry("consoleMode", true);
    }
    if (m_preventLock->isChecked()) {
        group.writeEntry("PreventSessionLock", true);
    }
    // The engine names the gateway in its error messages even when it is not used
    if (m_gateway->isChecked()) {
        group.writeEntry("useGateway", true);
        saveUnlessEmpty(group, "gatewayServer", m_gatewayServer);
        saveUnlessEmpty(group, "gatewayUsername", m_gatewayAccount);
        saveUnlessEmpty(group, "gatewayDomain", m_gatewayDomain);
        saveUnlessDefault(group, "gatewayTransportType", m_gatewayTransport->currentData().toInt(), AnyTransport);
    }
    if (m_proxy->isChecked()) {
        group.writeEntry("useProxy", true);
        saveUnlessEmpty(group, "proxyHost", m_proxyServer);
        saveUnlessEmpty(group, "proxyUsername", m_proxyAccount);
        saveUnlessDefault(group, "proxyProtocol", m_proxyType->currentData().toInt(), HttpProxy);
    }
}

FormSummary::Lines AdvancedForm::summary() const
{
    using FormSummary::line;
    using FormSummary::text;
    constexpr auto Detail = FormSummary::Level::Detail;
    const QString missing = i18nc("@info a server that the user did not enter", "Not given");

    FormSummary::Lines lines{line(m_autoReconnect)};
    if (isRdp()) {
        lines.append(line(m_console));
        lines.append(line(m_preventLock));
        lines.append(line(m_gateway));
        if (m_gateway->isChecked()) {
            lines.append(line(m_gatewayServer, text(m_gatewayServer, missing), Detail));
            lines.append(line(m_gatewayAccount, text(m_gatewayAccount, m_gatewayAccount->placeholderText()), Detail));
            if (const QString domain = text(m_gatewayDomain, QString()); !domain.isEmpty()) {
                lines.append(line(m_gatewayDomain, domain, Detail));
            }
            lines.append(line(m_gatewayTransport, m_gatewayTransport->currentText(), Detail));
        }
        lines.append(line(m_proxy));
        if (m_proxy->isChecked()) {
            lines.append(line(m_proxyType, m_proxyType->currentText(), Detail));
            lines.append(line(m_proxyServer, text(m_proxyServer, missing), Detail));
            lines.append(line(m_proxyAccount, text(m_proxyAccount, m_proxyAccount->placeholderText()), Detail));
        }
    } else if (m_customQuality) {
        lines.append(line(m_compressionLevel, m_compressionLevel->text()));
        lines.append(line(m_jpeg));
        if (m_jpeg->isChecked()) {
            lines.append(line(m_jpegQuality, m_jpegQuality->text(), Detail));
        }
    }

    lines.append(line(m_tunnel));
    if (m_tunnel->isChecked()) {
        lines.append(line(m_tunnelAccount, text(m_tunnelAccount, m_tunnelAccount->placeholderText()), Detail));
        lines.append(line(m_tunnelPort, m_tunnelPort->text(), Detail));
        lines.append(line(m_tunnelLoopback, Detail));
    }
    return lines;
}

bool AdvancedForm::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Wheel && watched->isWidgetType() && !static_cast<QWidget *>(watched)->hasFocus()) {
        event->ignore(); // Goes to the page
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

bool AdvancedForm::isRdp() const
{
    return m_protocol == QLatin1String("rdp");
}

void AdvancedForm::updateProblems()
{
    const bool gateway = isRdp() && m_gateway->isChecked();
    const bool proxy = isRdp() && m_proxy->isChecked();
    QStringList errors;
    if (gateway && !isServer(m_gatewayServer->text())) {
        errors.append(i18nc("@info", "Enter the address of the gateway, such as gateway.example.org or gateway.example.org:443."));
    }
    if (proxy && !isServer(m_proxyServer->text())) {
        errors.append(i18nc("@info", "Enter the address of the proxy server, such as proxy.example.org or proxy.example.org:8080."));
    }
    // They would look for the end of the tunnel, 127.0.0.1, on their own side
    if (m_tunnel->isChecked() && (gateway || proxy)) {
        errors.append(i18nc("@info", "The SSH tunnel cannot be used together with a gateway or a proxy server."));
    }
    m_problems->setProblems(errors);
}
