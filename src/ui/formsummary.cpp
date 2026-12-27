/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    formsummary.cpp
 *  \brief   Description of the fields of a form.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-24
 */

#include "formsummary.h"

#include <KLocalizedString>

#include <QCheckBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>


/**
 *  \brief Describes an option that is on or off.
 *
 * @param option   name of the option
 * @param checked  whether it is on
 * @param level    place of the line
 * @return         the line of the summary, with "Yes" or "No"
 */
static FormSummary::Line yesOrNo(const QString &option, bool checked, FormSummary::Level level)
{
    return {.label = i18nc("@label %1 is an option that is on or off", "%1:", option),
            .value = checked ? i18nc("@info the option is on", "Yes") : i18nc("@info the option is off", "No"),
            .level = level};
}


FormSummary::Line FormSummary::line(QWidget *field, const QString &value, Level level)
{
    const auto *layout = qobject_cast<QFormLayout *>(field->parentWidget()->layout());
    Q_ASSERT(layout);
    const auto *label = qobject_cast<QLabel *>(layout->labelForField(field));
    Q_ASSERT(label);
    return {.label = label->text(), .value = value, .level = level};
}


FormSummary::Line FormSummary::line(const QCheckBox *box, Level level)
{
    return yesOrNo(box->text(), box->isChecked(), level);
}


FormSummary::Line FormSummary::line(const QGroupBox *group)
{
    return yesOrNo(group->title(), group->isChecked(), Level::Setting);
}


QString FormSummary::text(const QLineEdit *edit, const QString &fallback)
{
    const QString text = edit->text().trimmed();
    return text.isEmpty() ? fallback : text;
}

