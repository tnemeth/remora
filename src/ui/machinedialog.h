/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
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
 * Edits a machine. The caller saves it once the dialog is accepted. A machine that already exists
 * can also be saved, and connected, while the dialog stays open.
 */
class MachineDialog : public KPageDialog
{
    Q_OBJECT

public:
    /**
     * @p groups are those to choose from. The user can also type a new one.
     * @p takenNames are the names of the other machines, which this one cannot have.
     */
    MachineDialog(const Machine &machine, const QStringList &groups, const QStringList &takenNames = {}, QWidget *parent = nullptr);

    /** The machine as edited, with its original id. */
    Machine machine() const;

    /** The engine's settings for this machine. Without them, the dialog shows the defaults. */
    void loadSettings(const KConfigGroup &settings);
    void saveSettings(KConfigGroup &settings) const;

    /**
     * The same, for the settings given to loadSettings(), which a session can have changed since.
     * What the user has not edited here is then kept. The dialog has nothing left to apply.
     */
    void applySettings(KConfigGroup &settings);

    /** Whether the machine has a session, which would then be replaced. */
    void setConnected(bool connected);

Q_SIGNALS:
    /** The user wants to save, but not to close the dialog. */
    void applyRequested();
    /** The same, then to connect with these settings. */
    void connectRequested();

private:
    using Values = QMap<QString, QString>;

    void createButtons();
    void watchFields();
    /** The settings as edited. */
    Values values() const;
    void updateButtons();
    void updateTitle(const QString &name);
    QWidget *createGeneralPage(const QStringList &groups);
    void fillFromUri();
    void updateProblems();
    void updateProtocol();

    const QString m_id;
    const QStringList m_takenNames;
    QLineEdit *m_uri = nullptr;
    QLineEdit *m_name = nullptr;
    QComboBox *m_group = nullptr;
    QComboBox *m_protocol = nullptr;
    QLineEdit *m_address = nullptr;
    QLineEdit *m_port = nullptr;
    QLineEdit *m_account = nullptr;
    ProblemList *m_problems = nullptr;
    DisplayForm *m_display = nullptr;
    InputForm *m_input = nullptr;
    SharesForm *m_shares = nullptr;
    AdvancedForm *m_advanced = nullptr;
    SecurityForm *m_security = nullptr;
    QPushButton *m_connect = nullptr; ///< Only for a machine that exists
    bool m_valid = false;
    bool m_connected = false;
    QTimer m_buttonsTimer; ///< The pages handle a change after its first signal
    // To know what has changed since the last time they were saved
    Machine m_appliedMachine;
    Values m_appliedValues;
    Values m_storedValues; ///< In the file
};


#endif // REMORA_MACHINEDIALOG_H

