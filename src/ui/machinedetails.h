/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_MACHINEDETAILS_H
#define REMORA_MACHINEDETAILS_H

#include <QList>
#include <QWidget>

struct Machine;
class KConfigGroup;
class QAction;
class QGroupBox;
class QLabel;
class QPixmap;
class QScrollArea;


/** Shows all the settings of a machine, below its name and buttons to act on it, which never scroll. */
class MachineDetails : public QWidget
{
    Q_OBJECT

public:
    /** Shows a button for each action, with a line between the groups. The last group is at the right edge. */
    explicit MachineDetails(const QList<QList<QAction *>> &actionGroups, QWidget *parent = nullptr);

    /** @p settings are those of the engine. @p lastConnection is a text to show, unless it is empty. */
    void showMachine(const Machine &machine, const KConfigGroup &settings, const QString &lastConnection = QString());
    /** Shows @p screenshot at a small size, or a short text if it is null. */
    void setPreview(const QPixmap &screenshot);
    void setPreviewVisible(bool visible);

    /** Wide enough for all the buttons and settings. */
    QSize minimumSizeHint() const override;

private:
    QLabel *m_name = nullptr;
    QScrollArea *m_scrollArea = nullptr;
    // One for each page of the settings
    QGroupBox *m_general = nullptr;
    QGroupBox *m_display = nullptr;
    QGroupBox *m_input = nullptr;
    QGroupBox *m_shares = nullptr;
    QGroupBox *m_advanced = nullptr;
    QGroupBox *m_security = nullptr;
    QGroupBox *m_previewGroup = nullptr;
    QLabel *m_preview = nullptr;
};


#endif // REMORA_MACHINEDETAILS_H

