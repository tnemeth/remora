/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QGroupBox>

class KConfigGroup;
class QComboBox;
class QLineEdit;

/** Security settings of the next connection, until machines have their own settings. */
class SecurityForm : public QGroupBox
{
    Q_OBJECT

public:
    explicit SecurityForm(QWidget *parent = nullptr);

    /** Writes the choices where the engine reads them. A default choice removes the saved one. */
    void save(KConfigGroup &group) const;

private:
    void chooseAuthority();

    QComboBox *m_encryption = nullptr;
    QComboBox *m_verification = nullptr;
    QLineEdit *m_authority = nullptr;
};
