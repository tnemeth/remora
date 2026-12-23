/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "model/machine.h"

#include <KPageDialog>

class AdvancedForm;
class DisplayForm;
class InputForm;
class KConfigGroup;
class ProblemList;
class QComboBox;
class QLineEdit;
class SecurityForm;
class SharesForm;

/** Edits a machine. The caller saves it once the dialog is accepted. */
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

private:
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
};
