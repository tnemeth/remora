/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_FORMSUMMARY_H
#define REMORA_FORMSUMMARY_H

#include <QList>
#include <QString>

class QCheckBox;
class QGroupBox;
class QLineEdit;
class QWidget;


/** Describes the settings of a form in words, with the labels of its fields. */
namespace FormSummary
{
enum class Level {
    Setting,
    Detail, ///< Completes the setting above it
};


struct Line {
    QString label;
    QString value;
    Level level = Level::Setting;
};
using Lines = QList<Line>;

/** @p field is a row of a QFormLayout, which has its label. */
Line line(QWidget *field, const QString &value, Level level = Level::Setting);
/** "Yes" or "No". */
Line line(const QCheckBox *box, Level level = Level::Setting);
/** "Yes" or "No", for a group that can be checked. */
Line line(const QGroupBox *group);

/** The text of @p edit, or @p fallback if it is empty. */
QString text(const QLineEdit *edit, const QString &fallback);
}


#endif // REMORA_FORMSUMMARY_H

