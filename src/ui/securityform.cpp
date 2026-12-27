/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    securityform.cpp
 *  \brief   Fields of the page about the security, their settings in the engine, and check of
 *           the files.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "securityform.h"

#include "problemlist.h"
#include "vncclientcertificate.h"

#include <KConfigGroup>
#include <KLocalizedString>

#include <QCheckBox>
#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

#include <chrono>

using namespace std::chrono_literals;

// Values of "serverVerification", the same in the RDP and VNC settings
static constexpr int AskIfUnknown = 0;        /*!< Asks the user, the default of the page.                */
static constexpr int RefuseIfUnknown = 1;     /*!< Refuses the connection.                                */
static constexpr int ChosenAuthorityOnly = 2; /*!< Only accepts the certificates of the chosen authority. */


/**
 *  \brief Writes a setting, or removes it.
 *
 * @param group   settings of a machine
 * @param key     key of the setting
 * @param choice  value to write, invalid to remove the setting
 */
static void saveChoice(KConfigGroup &group, const char *key, const QVariant &choice)
{
    if (choice.isValid()) {
        group.writeEntry(key, choice);
    } else {
        group.deleteEntry(key);
    }
}


/**
 *  \brief Prepares the path of a file for saveChoice().
 *
 * @param used  whether the field has an effect
 * @param path  path of the file, can be empty
 * @return      the path, or an invalid value if there is nothing to write
 */
static QVariant pathToSave(bool used, const QString &path)
{
    return used && !path.isEmpty() ? QVariant(path) : QVariant();
}


/**
 *  \brief Checks a client certificate and its key.
 *
 *      Only opens regular files: reading a pipe could block.
 *
 * @param certificate  path of the certificate
 * @param key          path of the private key
 * @return             what is wrong, or VncClientCertificate::Problem::None
 */
static VncClientCertificate::Problem checkClientCertificate(const QString &certificate, const QString &key)
{
    if (!QFileInfo(certificate).isFile()) {
        return VncClientCertificate::Problem::CertificateUnreadable;
    }
    if (!QFileInfo(key).isFile()) {
        return VncClientCertificate::Problem::KeyUnreadable;
    }
    return VncClientCertificate::check(certificate, key);
}


QString SecurityForm::FileField::path() const
{
    return edit->text().trimmed();
}


SecurityForm::SecurityForm(QWidget *parent)
    : QWidget(parent)
{
    m_required = new QCheckBox(i18nc("@option:check", "Encrypted connection with certificates"), this);
    m_required->setObjectName(QStringLiteral("required"));
    auto *hint = new QLabel(i18nc("@info", "When this is off, the connection may not be encrypted."), this);
    hint->setWordWrap(true);

    m_certificates = new QWidget(this);
    m_verification = new QComboBox(m_certificates);
    m_verification->setObjectName(QStringLiteral("verification"));
    m_verification->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    const QString certificateFiles = i18nc("@item:inlistbox file type", "Certificates (*.pem *.crt *.cer);;All files (*)");
    m_authority = createFileField(QStringLiteral("authority"),
                                  i18nc("@info:placeholder", "Certificate file (PEM)"),
                                  i18nc("@title:window", "Choose a Certificate Authority"),
                                  certificateFiles);
    m_clientCertificate = createFileField(QStringLiteral("clientCertificate"),
                                          i18nc("@info:placeholder", "None, or a certificate file (PEM)"),
                                          i18nc("@title:window", "Choose a Client Certificate"),
                                          certificateFiles);
    m_clientKey = createFileField(QStringLiteral("clientKey"),
                                  i18nc("@info:placeholder", "In the file of the certificate"),
                                  i18nc("@title:window", "Choose a Private Key"),
                                  i18nc("@item:inlistbox file type", "Private keys (*.pem *.key);;All files (*)"));

    m_certificatesLayout = new QFormLayout(m_certificates);
    m_certificatesLayout->setContentsMargins({});
    m_certificatesLayout->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    m_certificatesLayout->addRow(i18nc("@label:listbox", "Unknown certificate:"), m_verification);
    m_certificatesLayout->addRow(i18nc("@label:textbox", "Authority:"), m_authority.row);
    m_certificatesLayout->addRow(i18nc("@label:textbox", "Client certificate:"), m_clientCertificate.row);
    m_certificatesLayout->addRow(i18nc("@label:textbox", "Client key:"), m_clientKey.row);

    m_problems = new ProblemList(QStringLiteral("securityProblems"), 7, this);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(m_required);
    layout->addWidget(hint);
    layout->addWidget(m_certificates);
    layout->addWidget(m_problems);
    layout->addStretch();

    // Not at each key: the path is wrong until its last letter
    m_typingTimer = new QTimer(this);
    m_typingTimer->setSingleShot(true);
    m_typingTimer->setInterval(500ms);
    connect(m_typingTimer, &QTimer::timeout, this, &SecurityForm::updateProblems);

    connect(m_required, &QCheckBox::toggled, this, [this](bool required) {
        m_requiredChoice = required;
        updateFields();
    });
    connect(m_verification, &QComboBox::currentIndexChanged, this, [this] {
        m_verificationChoice = m_verification->currentData().toInt();
        updateFields();
    });
    setProtocol(QStringLiteral("rdp"));
}


SecurityForm::FileField SecurityForm::createFileField(const QString &name, const QString &placeholder, const QString &title, const QString &filter)
{
    auto *row = new QWidget(m_certificates);
    auto *edit = new QLineEdit(row);
    edit->setObjectName(name);
    edit->setPlaceholderText(placeholder);
    edit->setClearButtonEnabled(true);
    // Placeholders do not count in the width of a field
    edit->setMinimumWidth(edit->fontMetrics().horizontalAdvance(placeholder) + 15 * edit->fontMetrics().averageCharWidth());
    auto *browseButton = new QPushButton(QIcon::fromTheme(QStringLiteral("document-open")), i18nc("@action:button", "Choose…"), row);
    // Otherwise the Enter key opens the file dialog instead of accepting the window
    browseButton->setAutoDefault(false);

    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins({});
    layout->addWidget(edit);
    layout->addWidget(browseButton);

    connect(edit, &QLineEdit::textChanged, this, [this] {
        m_typingTimer->start();
    });
    connect(browseButton, &QPushButton::clicked, this, [this, edit, title, filter] {
        const QString file = QFileDialog::getOpenFileName(this, title, edit->text(), filter);
        if (!file.isEmpty()) {
            edit->setText(file);
            updateProblems();
        }
    });
    return {.row = row, .edit = edit};
}


void SecurityForm::setProtocol(const QString &protocol)
{
    m_protocol = protocol;
    updateChoices();
}


void SecurityForm::load(const KConfigGroup &group)
{
    m_requiredChoice = group.hasKey("requireEncryption") ? std::optional(group.readEntry("requireEncryption", true)) : std::nullopt;
    m_verificationChoice = group.hasKey("serverVerification") ? std::optional(group.readEntry("serverVerification", RefuseIfUnknown)) : std::nullopt;
    m_authority.edit->setText(group.readEntry("certificateAuthority", QString()));
    m_clientCertificate.edit->setText(group.readEntry("clientCertificate", QString()));
    m_clientKey.edit->setText(group.readEntry("clientKey", QString()));
    updateChoices();
}


void SecurityForm::save(KConfigGroup &group) const
{
    // The engine reads the certificate settings even when encryption is optional: no hidden effect of a greyed field
    const bool required = m_required->isChecked();
    const bool client = required && hasClientCertificate();
    saveChoice(group, "requireEncryption", m_requiredChoice ? QVariant(*m_requiredChoice) : QVariant());
    saveChoice(group, "serverVerification", required && m_verificationChoice ? QVariant(*m_verificationChoice) : QVariant());
    saveChoice(group, "certificateAuthority", pathToSave(required && usesChosenAuthority(), m_authority.path()));
    saveChoice(group, "clientCertificate", pathToSave(client, m_clientCertificate.path()));
    saveChoice(group, "clientKey", pathToSave(client, m_clientKey.path()));
}


FormSummary::Lines SecurityForm::summary() const
{
    using FormSummary::line;
    using FormSummary::text;
    FormSummary::Lines lines{line(m_required)};
    if (!m_required->isChecked()) {
        return lines;
    }
    lines.append(line(m_verification, m_verification->currentText()));
    if (usesChosenAuthority()) {
        const QString authority = text(m_authority.edit, i18nc("@info a file that the user did not choose", "Not given"));
        lines.append(line(m_authority.row, authority, FormSummary::Level::Detail));
    }
    if (hasClientCertificate()) {
        lines.append(line(m_clientCertificate.row, text(m_clientCertificate.edit, i18nc("@info client certificate", "None"))));
        if (!m_clientCertificate.path().isEmpty() || !m_clientKey.path().isEmpty()) {
            lines.append(line(m_clientKey.row, text(m_clientKey.edit, m_clientKey.edit->placeholderText()), FormSummary::Level::Detail));
        }
    }
    return lines;
}


bool SecurityForm::hasClientCertificate() const
{
    return m_protocol == QLatin1String("vnc");
}


bool SecurityForm::usesChosenAuthority() const
{
    return m_verification->currentData().toInt() == ChosenAuthorityOnly;
}


void SecurityForm::updateChoices()
{
    const bool rdp = m_protocol == QLatin1String("rdp");
    {
        // What the program selects is not a choice of the user
        const QSignalBlocker requiredBlocker(m_required);
        const QSignalBlocker verificationBlocker(m_verification);
        m_required->setChecked(m_requiredChoice.value_or(rdp));
        m_verification->clear();
        m_verification->addItem(i18nc("@item:inlistbox unknown certificate", "Ask"), AskIfUnknown);
        m_verification->addItem(i18nc("@item:inlistbox unknown certificate", "Refuse"), RefuseIfUnknown);
        m_verification->addItem(i18nc("@item:inlistbox", "Only accept the authority below"), ChosenAuthorityOnly);
        const int index = m_verification->findData(m_verificationChoice.value_or(AskIfUnknown));
        // As the engine does with a value it does not know
        m_verification->setCurrentIndex(index >= 0 ? index : m_verification->findData(RefuseIfUnknown));
    }
    m_certificatesLayout->setRowVisible(m_clientCertificate.row, hasClientCertificate());
    m_certificatesLayout->setRowVisible(m_clientKey.row, hasClientCertificate());
    updateFields();
}


void SecurityForm::updateFields()
{
    m_certificates->setEnabled(m_required->isChecked());
    m_authority.row->setEnabled(usesChosenAuthority());
    updateProblems();
}


void SecurityForm::updateProblems()
{
    m_typingTimer->stop();
    QStringList errors;
    QStringList warnings;
    if (m_required->isChecked() && usesChosenAuthority()) {
        const QString authority = m_authority.path();
        if (authority.isEmpty()) {
            errors.append(i18nc("@info", "Choose the file of the certificate authority."));
        } else if (!QFileInfo(authority).isFile() || !VncClientCertificate::hasCertificate(authority)) {
            errors.append(i18nc("@info", "The file of the authority cannot be read, or has no certificate in PEM format."));
        }
    }

    const QString certificate = m_clientCertificate.path();
    const QString key = m_clientKey.path().isEmpty() ? certificate : m_clientKey.path();
    if (m_required->isChecked() && hasClientCertificate() && !key.isEmpty()) {
        using Problem = VncClientCertificate::Problem;
        const Problem problem = certificate.isEmpty() ? Problem::None : checkClientCertificate(certificate, key);
        switch (problem) {
        case Problem::None:
            if (certificate.isEmpty()) {
                errors.append(i18nc("@info", "Choose the client certificate that goes with the key."));
            }
            break;
        case Problem::CertificateUnreadable:
            errors.append(i18nc("@info", "The file of the client certificate cannot be read, or has no certificate in PEM format."));
            break;
        case Problem::KeyUnreadable:
            errors.append(i18nc("@info", "The file of the client key cannot be read, or has no private key in PEM format."));
            break;
        case Problem::KeyEncrypted:
            errors.append(i18nc("@info", "The client key is protected by a passphrase, which Remora does not support. Use a copy without a passphrase, that only you can read."));
            break;
        case Problem::KeyMismatch:
            errors.append(i18nc("@info", "The client key does not belong to the client certificate."));
            break;
        }
        const bool keyFound = problem == Problem::None || problem == Problem::KeyMismatch;
        if (keyFound && (QFileInfo(key).permissions() & (QFileDevice::ReadGroup | QFileDevice::ReadOther))) {
            warnings.append(i18nc("@info", "Other users of this computer can read the client key. Change the permissions of its file so that only you can."));
        }
    }
    m_problems->setProblems(errors, warnings);
}

