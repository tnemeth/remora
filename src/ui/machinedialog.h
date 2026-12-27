/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    machinedialog.h
 *  \brief   Window with the settings of a server, on several pages.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */


#ifndef REMORA_MACHINEDIALOG_H
#define REMORA_MACHINEDIALOG_H

#include "model/machine.h"

#include <KPageDialog>

#include <QMap>
#include <QTimer>

class AdvancedForm;
class DisplayForm;
class InputForm;
class KConfigGroup;
class ProblemList;
class QComboBox;
class QLineEdit;
class QPushButton;
class SecurityForm;
class SharesForm;


/**
 *  \brief Edits a machine.
 *
 *      The caller saves it once the dialog is accepted. A machine that already exists can also
 *      be saved, and connected, while the dialog stays open.
 */
class MachineDialog : public KPageDialog
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the dialog with the default settings.
     *
     * @param machine     machine to edit, without id if it is new
     * @param groups      groups to choose from, the user can also type a new one
     * @param takenNames  names of the other machines, which this one cannot have
     * @param parent      owner of this dialog
     */
    MachineDialog(const Machine &machine, const QStringList &groups, const QStringList &takenNames = {}, QWidget *parent = nullptr);

    /**
     *  \brief Gives the machine as edited.
     *
     * @return  the machine, with its original id
     */
    Machine machine() const;

    /**
     *  \brief Shows the engine's settings of the machine.
     *
     *      Without them, the dialog shows the defaults.
     *
     * @param settings  settings of the machine
     */
    void loadSettings(const KConfigGroup &settings);

    /**
     *  \brief Writes all the settings, as edited.
     *
     * @param settings  settings of the machine
     */
    void saveSettings(KConfigGroup &settings) const;

    /**
     *  \brief Writes the settings given to loadSettings(), which a session can have changed
     *         since.
     *
     *      What the user has not edited here is then kept. The dialog has nothing left to
     *      apply.
     *
     * @param settings  settings of the machine
     */
    void applySettings(KConfigGroup &settings);

    /**
     *  \brief Tells whether the machine has a session, which connecting would then replace.
     *
     * @param connected  whether there is a session
     */
    void setConnected(bool connected);

Q_SIGNALS:
    /**
     *  \brief Emitted when the user wants to save, but not to close the dialog.
     */
    void applyRequested();

    /**
     *  \brief Emitted when the user wants to save, then to connect with these settings.
     */
    void connectRequested();

private:
    /*! Settings of the engine, by key. */
    using Values = QMap<QString, QString>;

    /**
     *  \brief Creates the buttons, which depend on whether the machine is new.
     */
    void createButtons();

    /**
     *  \brief Updates the buttons after a change in any field of any page.
     */
    void watchFields();

    /**
     *  \brief Gives the settings as edited.
     *
     * @return  what saveSettings() would write
     */
    Values values() const;

    /**
     *  \brief Updates the texts of the buttons, and turns off those that cannot be used.
     */
    void updateButtons();

    /**
     *  \brief Changes the title of the window.
     *
     * @param name  name of the machine, empty if it is new
     */
    void updateTitle(const QString &name);

    /**
     *  \brief Creates the first page, with the name and the address.
     *
     * @param groups  groups to choose from
     * @return        the page
     */
    QWidget *createGeneralPage(const QStringList &groups);

    /**
     *  \brief Fills the fields from the address typed at the top of the first page.
     */
    void fillFromUri();

    /**
     *  \brief Shows what is wrong on the first page, and whether the machine can be saved.
     */
    void updateProblems();

    /**
     *  \brief Gives the protocol to all the pages.
     */
    void updateProtocol();

    const QString m_id;                 /*!< Id of the machine, empty if it is new.            */
    const QStringList m_takenNames;     /*!< Names of the other machines.                      */
    QLineEdit *m_uri = nullptr;         /*!< Address that fills the other fields.              */
    QLineEdit *m_name = nullptr;        /*!< Name of the machine.                              */
    QComboBox *m_group = nullptr;       /*!< Group, chosen or new.                             */
    QComboBox *m_protocol = nullptr;    /*!< Protocol.                                         */
    QLineEdit *m_address = nullptr;     /*!< Host name or IP address.                          */
    QLineEdit *m_port = nullptr;        /*!< Port, empty for the default one.                  */
    QLineEdit *m_account = nullptr;     /*!< Account, empty to ask for it.                     */
    ProblemList *m_problems = nullptr;  /*!< What the user must correct.                       */
    DisplayForm *m_display = nullptr;   /*!< Page "Display".                                   */
    InputForm *m_input = nullptr;       /*!< Page "Keyboard and Mouse".                        */
    SharesForm *m_shares = nullptr;     /*!< Page "Shares".                                    */
    AdvancedForm *m_advanced = nullptr; /*!< Page "Connection".                                */
    SecurityForm *m_security = nullptr; /*!< Page "Security".                                  */
    QPushButton *m_connect = nullptr;   /*!< Only for a machine that exists.                   */
    bool m_valid = false;               /*!< Whether the machine can be saved.                 */
    bool m_connected = false;           /*!< Whether the machine has a session.                */
    QTimer m_buttonsTimer;              /*!< The pages handle a change after its first signal. */
    // To know what has changed since the last time they were saved
    Machine m_appliedMachine;           /*!< Machine as last saved.                            */
    Values m_appliedValues;             /*!< Settings as last edited and saved.                */
    Values m_storedValues;              /*!< Settings in the file at that time.                */
};


#endif // REMORA_MACHINEDIALOG_H

