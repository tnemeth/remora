/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    securityform.h
 *  \brief   Page of the server settings about the encryption and the certificates.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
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


/**
 *  \brief Encryption and certificates of a connection.
 *
 *      The defaults and the fields depend on the protocol.
 */
class SecurityForm : public QWidget
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the page, with the fields and defaults of RDP.
     *
     * @param parent  owner of this widget
     */
    explicit SecurityForm(QWidget *parent = nullptr);

    /**
     *  \brief Keeps what the user chose, and changes the rest to the defaults of a protocol.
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
     *      A setting without effect, or that the user left at its default, is removed.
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

private:
    /**
     *  \brief A line to type or choose a file.
     */
    struct FileField {
        QWidget *row = nullptr;    /*!< The whole line.   */
        QLineEdit *edit = nullptr; /*!< Path of the file. */

        /**
         *  \brief Gives the file that the user entered.
         *
         * @return  the path, empty if there is none
         */
        QString path() const;
    };

    /**
     *  \brief Creates a line to type or choose a file.
     *
     * @param name         name of the text field, for the tests
     * @param placeholder  text shown while the field is empty
     * @param title        title of the window to choose a file
     * @param filter       kinds of files shown in this window
     * @return             the line
     */
    FileField createFileField(const QString &name, const QString &placeholder, const QString &title, const QString &filter);

    /**
     *  \brief Tells whether the protocol supports a client certificate.
     *
     * @return  true only with VNC
     */
    bool hasClientCertificate() const;

    /**
     *  \brief Tells whether only one authority is accepted.
     *
     * @return  whether the field of the authority is used
     */
    bool usesChosenAuthority() const;

    /**
     *  \brief Shows the choices of the user, or else the defaults of the protocol.
     */
    void updateChoices();

    /**
     *  \brief Turns off the fields that have no effect with the other choices.
     */
    void updateFields();

    /**
     *  \brief Checks the files, and shows what is wrong.
     */
    void updateProblems();

    QString m_protocol;                      /*!< URL scheme of the current protocol.     */
    // Empty until the user chooses: then the default of the protocol applies
    std::optional<bool> m_requiredChoice;    /*!< Whether encryption is required.         */
    std::optional<int> m_verificationChoice; /*!< What to do with an unknown certificate. */

    QCheckBox *m_required = nullptr;             /*!< Whether encryption is required.                   */
    QWidget *m_certificates = nullptr;           /*!< Part of the page about the certificates.          */
    QFormLayout *m_certificatesLayout = nullptr; /*!< Rows of this part.                                */
    QComboBox *m_verification = nullptr;         /*!< What to do with an unknown certificate.           */
    FileField m_authority;                       /*!< Certificate of the only authority to accept.      */
    FileField m_clientCertificate;               /*!< Certificate of the user, VNC only.                */
    FileField m_clientKey;                       /*!< Private key of this certificate, VNC only.        */
    ProblemList *m_problems = nullptr;           /*!< What the user must correct.                       */
    QTimer *m_typingTimer = nullptr;             /*!< Waits for the end of the typing before the check. */
};


#endif // REMORA_SECURITYFORM_H

