/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "restoredialog.h"

#include <KGuiItem>
#include <KLocalizedString>

#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

using Questions::HiddenWarning;
using Questions::Question;

namespace
{
QString questionText(Question question)
{
    switch (question) {
    case Question::CloseSession:
        return i18nc("@item:inlistbox a question", "Confirm before closing a session");
    case Question::Quit:
        return i18nc("@item:inlistbox a question", "Confirm before quitting");
    }
    Q_UNREACHABLE_RETURN({});
}

QString placeText(const HiddenWarning &warning, const QList<Machine> &machines)
{
    const QString protocol = warning.url.scheme().toUpper();
    if (warning.scope == Questions::Scope::Protocol) {
        return i18nc("@item:intext %1 is VNC or RDP", "all %1 servers", protocol);
    }
    QStringList names;
    for (const Machine &machine : machines) {
        if (Machine::serverOf(machine.url()) == warning.url) {
            names.append(machine.name);
        }
    }
    if (names.isEmpty()) {
        return i18nc("@item:inlistbox %1 is a server and its port, %2 a protocol such as RDP", "%1 (%2)", warning.url.authority(), protocol);
    }
    return names.join(i18nc("@item:intext separator of a list of names", ", "));
}

QString warningText(const HiddenWarning &warning, const QList<Machine> &machines)
{
    const QString place = placeText(warning, machines);
    switch (warning.warning) {
    case Questions::Warning::NotSecure:
        return i18nc("@item:inlistbox a warning, %1 is one or more servers", "Session not secure: %1", place);
    case Questions::Warning::ServerNotVerified:
        return i18nc("@item:inlistbox a warning, %1 is one or more servers", "Server not verified: %1", place);
    }
    Q_UNREACHABLE_RETURN({});
}
}

RestoreDialog::RestoreDialog(const QList<Question> &questions, const QList<HiddenWarning> &warnings, const QList<Machine> &machines, QWidget *parent)
    : QDialog(parent)
    , m_questions(questions)
    , m_warnings(warnings)
{
    setWindowTitle(i18nc("@title:window", "Restore Hidden Questions and Warnings"));

    auto *explanation = new QLabel(i18nc("@info", "Remora will show again what is checked. The rest stays hidden."), this);
    explanation->setWordWrap(true);
    m_list = new QListWidget(this);
    m_list->setMinimumSize(fontMetrics().averageCharWidth() * 60, fontMetrics().height() * 10);
    // By default, a label with several lines only reserves one, and the buttons cover the list
    explanation->ensurePolished();
    explanation->setMinimumHeight(explanation->heightForWidth(m_list->minimumWidth()));
    const auto addRow = [this](const QString &text) {
        auto *item = new QListWidgetItem(text, m_list);
        item->setToolTip(text);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Checked);
    };
    for (const Question question : m_questions) {
        addRow(questionText(question));
    }
    for (const HiddenWarning &warning : m_warnings) {
        addRow(warningText(warning, machines));
    }
    m_list->setCurrentRow(0);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_restore = buttons->addButton(QString(), QDialogButtonBox::AcceptRole);
    KGuiItem::assign(m_restore, KGuiItem(i18nc("@action:button", "Restore"), QStringLiteral("edit-undo")));
    m_restore->setObjectName(QStringLiteral("restore"));
    m_restore->setDefault(true);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(explanation);
    layout->addWidget(m_list);
    layout->addWidget(buttons);

    connect(m_list, &QListWidget::itemChanged, this, &RestoreDialog::updateState);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    updateState();
    m_list->setFocus();
}

QList<Question> RestoreDialog::questions() const
{
    QList<Question> checked;
    for (qsizetype i = 0; i < m_questions.size(); ++i) {
        if (isChecked(i)) {
            checked.append(m_questions.at(i));
        }
    }
    return checked;
}

QList<HiddenWarning> RestoreDialog::warnings() const
{
    QList<HiddenWarning> checked;
    for (qsizetype i = 0; i < m_warnings.size(); ++i) {
        if (isChecked(m_questions.size() + i)) {
            checked.append(m_warnings.at(i));
        }
    }
    return checked;
}

bool RestoreDialog::isChecked(qsizetype row) const
{
    return m_list->item(int(row))->checkState() == Qt::Checked;
}

void RestoreDialog::updateState()
{
    m_restore->setEnabled(!questions().isEmpty() || !warnings().isEmpty());
}
