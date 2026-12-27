/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    formsummary.h
 *  \brief   Text version of the settings of a server, for the panel next to the list.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-24
 */


#ifndef REMORA_FORMSUMMARY_H
#define REMORA_FORMSUMMARY_H

#include <QList>
#include <QString>

class QCheckBox;
class QGroupBox;
class QLineEdit;
class QWidget;


/**
 *  \brief Describes the settings of a form in words, with the labels of its fields.
 */
namespace FormSummary
{
/*! Place of a line in the summary. */
enum class Level {
    Setting, /*!< Setting of its own.             */
    Detail,  /*!< Completes the setting above it. */
};


/**
 *  \brief A setting in words.
 */
struct Line {
    QString label;                /*!< Name of the setting, as in the form. */
    QString value;                /*!< Value of the setting.                */
    Level level = Level::Setting; /*!< Place of the line.                   */
};
/*! Settings of a form, in order. */
using Lines = QList<Line>;

/**
 *  \brief Describes a field of a form.
 *
 * @param field  row of a QFormLayout, which has its label
 * @param value  value to show
 * @param level  place of the line
 * @return       the line of the summary
 */
Line line(QWidget *field, const QString &value, Level level = Level::Setting);

/**
 *  \brief Describes an option of a form.
 *
 * @param box    check box of the option
 * @param level  place of the line
 * @return       the line of the summary, with "Yes" or "No"
 */
Line line(const QCheckBox *box, Level level = Level::Setting);

/**
 *  \brief Describes a part of a form that can be turned on.
 *
 * @param group  part of the form, with its check box
 * @return       the line of the summary, with "Yes" or "No"
 */
Line line(const QGroupBox *group);

/**
 *  \brief Reads a text field.
 *
 * @param edit      field to read
 * @param fallback  text to use if the field is empty
 * @return          the text of the field, or the fallback
 */
QString text(const QLineEdit *edit, const QString &fallback);
}


#endif // REMORA_FORMSUMMARY_H

