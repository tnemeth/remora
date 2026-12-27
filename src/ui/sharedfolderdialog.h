/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_SHAREDFOLDERDIALOG_H
#define REMORA_SHAREDFOLDERDIALOG_H

#include <QDialog>

class QCheckBox;
class SharedFolderField;


/** Chooses the folder that a connected session shares, or none. */
class SharedFolderDialog : public QDialog
{
    Q_OBJECT

public:
    /**
     * @p folder is the one shared now, and @p rememberedFolder the one that the next sessions
     * of this server share. Both have the form of the engine's settings.
     */
    SharedFolderDialog(const QString &folder, const QString &rememberedFolder, QWidget *parent = nullptr);

    /** What the remote desktop can do with @p folder, in the form of the engine's settings. */
    static QString accessTo(const QString &folder);

    /** Empty to share nothing. */
    QString folder() const;

    /** Whether the next sessions of this server must also share it. */
    bool isRemembered() const;

private:
    SharedFolderField *m_folder = nullptr;
    QCheckBox *m_remember = nullptr;
};


#endif // REMORA_SHAREDFOLDERDIALOG_H

