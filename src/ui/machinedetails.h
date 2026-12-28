/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    machinedetails.h
 *  \brief   Panel next to the list, with the settings of the selected server.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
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
class QToolButton;


/**
 *  \brief Shows all the settings of a machine, below its name and buttons to act on it, which
 *         never scroll.
 */
class MachineDetails : public QWidget
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the panel, empty.
     *
     *      Shows a button for each action, with a line between the groups. The last group is at
     *      the right edge. The icons have the size of those of the toolbars.
     *
     * @param actionGroups  actions on the machine, by group
     * @param parent        owner of this widget
     */
    explicit MachineDetails(const QList<QList<QAction *>> &actionGroups, QWidget *parent = nullptr);

    /**
     *  \brief Chooses what the buttons show.
     *
     * @param iconsOnly  whether to hide their texts, otherwise beside the icons
     */
    void setIconsOnly(bool iconsOnly);

    /**
     *  \brief Shows a machine.
     *
     * @param machine         machine to show
     * @param settings        settings of the engine for this machine
     * @param lastConnection  text about the last connection, not shown if it is empty
     */
    void showMachine(const Machine &machine, const KConfigGroup &settings, const QString &lastConnection = QString());

    /**
     *  \brief Shows the image of the session at a small size.
     *
     * @param screenshot  image of the remote desktop, or a null image to show a short text
     *                    instead
     */
    void setPreview(const QPixmap &screenshot);

    /**
     *  \brief Shows or hides the preview.
     *
     * @param visible  whether to show it
     */
    void setPreviewVisible(bool visible);

    /**
     *  \brief Gives the smallest size of the panel.
     *
     * @return  a size wide enough for all the buttons and settings
     */
    QSize minimumSizeHint() const override;

private:
    QList<QToolButton *> m_buttons;      /*!< Actions on the machine.                */
    QLabel *m_name = nullptr;            /*!< Name of the machine.                   */
    QScrollArea *m_scrollArea = nullptr; /*!< Everything below the buttons.          */
    // One for each page of the settings
    QGroupBox *m_general = nullptr;      /*!< Page "General".                        */
    QGroupBox *m_display = nullptr;      /*!< Page "Display".                        */
    QGroupBox *m_input = nullptr;        /*!< Page "Keyboard and Mouse".             */
    QGroupBox *m_shares = nullptr;       /*!< Page "Shares".                         */
    QGroupBox *m_advanced = nullptr;     /*!< Page "Connection".                     */
    QGroupBox *m_security = nullptr;     /*!< Page "Security".                       */
    QGroupBox *m_previewGroup = nullptr; /*!< Frame of the preview.                  */
    QLabel *m_preview = nullptr;         /*!< Image of the session, or a short text. */
};


#endif // REMORA_MACHINEDETAILS_H

