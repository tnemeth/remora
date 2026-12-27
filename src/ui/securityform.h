/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_SECURITYFORM_H
#define REMORA_SECURITYFORM_H

#include "formsummary.h"

#include <QWidget>

#include <optional>

class KConfigGroup;
class ProblemList;
class QCheckBox;
class QComboBox;
class QFormLayout;
class QLineEdit;
class QTimer;


/** Encryption and certificates of a connection. The defaults and the fields depend on the protocol. */
class SecurityForm : public QWidget
{
    Q_OBJECT

public:
    explicit SecurityForm(QWidget *parent = nullptr);

    /** Keeps what the user chose, and changes the rest to the defaults of @p protocol. */
    void setProtocol(const QString &protocol);

    /** Reads the settings of the engine. */
    void load(const KConfigGroup &group);
    /** Writes them. A setting without effect, or that the user left at its default, is removed. */
    void save(KConfigGroup &group) const;
    /** The settings that have an effect. */
    FormSummary::Lines summary() const;

private:
    /** A line to type or choose a file. */
    struct FileField {
        QWidget *row = nullptr;
        QLineEdit *edit = nullptr;

        QString path() const;
    };

    FileField createFileField(const QString &name, const QString &placeholder, const QString &title, const QString &filter);
    bool hasClientCertificate() const;
    bool usesChosenAuthority() const;
    void updateChoices();
    void updateFields();
    void updateProblems();

    QString m_protocol;
    // Empty until the user chooses: then the default of the protocol applies
    std::optional<bool> m_requiredChoice;
    std::optional<int> m_verificationChoice;

    QCheckBox *m_required = nullptr;
    QWidget *m_certificates = nullptr;
    QFormLayout *m_certificatesLayout = nullptr;
    QComboBox *m_verification = nullptr;
    FileField m_authority;
    FileField m_clientCertificate;
    FileField m_clientKey;
    ProblemList *m_problems = nullptr;
    QTimer *m_typingTimer = nullptr;
};


#endif // REMORA_SECURITYFORM_H

