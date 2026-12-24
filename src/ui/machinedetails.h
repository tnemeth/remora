/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QList>
#include <QScrollArea>

struct Machine;
class QAction;
class QGroupBox;
class QLabel;
class QPixmap;

/** Shows the main settings of a machine, and buttons to act on it. */
class MachineDetails : public QScrollArea
{
    Q_OBJECT

public:
    /** Shows a button for each action, with a line between the groups. */
    explicit MachineDetails(const QList<QList<QAction *>> &actionGroups, QWidget *parent = nullptr);

    void showMachine(const Machine &machine);
    /** Shows @p screenshot at a small size, or a short text if it is null. */
    void setPreview(const QPixmap &screenshot);
    void setPreviewVisible(bool visible);

    /** Wide enough for all the buttons. */
    QSize minimumSizeHint() const override;

private:
    QLabel *m_name = nullptr;
    QLabel *m_protocol = nullptr;
    QLabel *m_address = nullptr;
    QLabel *m_port = nullptr;
    QLabel *m_account = nullptr;
    QGroupBox *m_previewGroup = nullptr;
    QLabel *m_preview = nullptr;
};
