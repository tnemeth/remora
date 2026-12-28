/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    machinedetails.cpp
 *  \brief   Layout of the panel with the settings of a server, and texts of its fields.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "machinedetails.h"

#include "advancedform.h"
#include "displayform.h"
#include "formsummary.h"
#include "inputform.h"
#include "model/machine.h"
#include "securityform.h"
#include "sharesform.h"

#include <KConfigGroup>
#include <KLocalizedString>

#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QPalette>
#include <QPixmap>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

static constexpr QSize PreviewSize(240, 135); /*!< Size of the preview, in pixels. */


/**
 *  \brief Creates the label of a setting.
 *
 * @param line    setting to show
 * @param parent  owner of the label
 * @return        the label, moved to the right for a detail
 */
static QLabel *createLabel(const FormSummary::Line &line, QWidget *parent)
{
    auto *label = new QLabel(line.label, parent);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    if (line.level == FormSummary::Level::Detail) {
        label->setIndent(3 * label->fontMetrics().averageCharWidth());
    }
    // The length of the text must not change the width of the column, only that of the longest word
    label->setMinimumWidth(label->minimumSizeHint().width());
    QSizePolicy policy = label->sizePolicy();
    policy.setHorizontalPolicy(QSizePolicy::Ignored);
    label->setSizePolicy(policy);
    return label;
}


/**
 *  \brief Creates the value of a setting: a grey field, whose text can be copied but not
 *         changed.
 *
 * @param line    setting to show
 * @param parent  owner of the field
 * @return        the field
 */
static QLineEdit *createValue(const FormSummary::Line &line, QWidget *parent)
{
    auto *value = new QLineEdit(line.value, parent);
    value->setReadOnly(true);
    value->setFocusPolicy(Qt::ClickFocus); // Too many fields for the Tab key
    value->setAccessibleName(line.label);
    value->setCursorPosition(0); // Shows the start of a long text
    QPalette palette = value->palette();
    palette.setBrush(QPalette::Base, palette.window());
    value->setPalette(palette);

    // Only long texts, such as paths, may be cut
    const int textWidth = value->fontMetrics().horizontalAdvance(line.value);
    const int maximum = 25 * value->fontMetrics().averageCharWidth();
    value->setMinimumWidth(value->minimumSizeHint().width() + qMin(textWidth, maximum));
    if (textWidth > maximum) {
        value->setToolTip(QLatin1String("<qt>") + line.value.toHtmlEscaped() + QLatin1String("</qt>"));
    }
    return value;
}


/**
 *  \brief Replaces the content of a group of settings.
 *
 *      The two numbers share the width of the group between the labels and the values.
 *
 * @param group         group to fill
 * @param lines         settings to show
 * @param labelStretch  part of the width for the labels
 * @param valueStretch  part of the width for the values
 */
static void fill(QGroupBox *group, const FormSummary::Lines &lines, int labelStretch, int valueStretch)
{
    delete group->layout();
    qDeleteAll(group->findChildren<QWidget *>(Qt::FindDirectChildrenOnly));

    auto *layout = new QGridLayout(group);
    layout->setColumnStretch(0, labelStretch);
    layout->setColumnStretch(1, valueStretch);
    int row = 0;
    for (const FormSummary::Line &line : lines) {
        QLabel *label = createLabel(line, group);
        QLineEdit *value = createValue(line, group);
        layout->addWidget(label, row, 0);
        layout->addWidget(value, row, 1);
        // Otherwise the layout only counts them later
        label->show();
        value->show();
        ++row;
    }
    layout->setRowStretch(row, 1);
}


MachineDetails::MachineDetails(const QList<QList<QAction *>> &actionGroups, QWidget *parent)
    : QWidget(parent)
{
    m_name = new QLabel(this);
    m_name->setTextFormat(Qt::PlainText);
    m_name->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    m_name->setWordWrap(true);
    QFont font = m_name->font();
    font.setPointSizeF(font.pointSizeF() * 1.4);
    font.setBold(true);
    m_name->setFont(font);

    auto *buttons = new QHBoxLayout;
    for (qsizetype i = 0; i < actionGroups.size(); ++i) {
        if (i == actionGroups.size() - 1) {
            buttons->addStretch(); // Moves the last group to the right edge
        } else if (i > 0) {
            auto *line = new QFrame(this);
            line->setFrameStyle(QFrame::VLine | QFrame::Sunken);
            buttons->addWidget(line);
        }
        for (QAction *action : actionGroups.at(i)) {
            auto *button = new QToolButton(this);
            button->setDefaultAction(action);
            const int iconSize = style()->pixelMetric(QStyle::PM_ToolBarIconSize, nullptr, this);
            button->setIconSize({iconSize, iconSize}); // Otherwise smaller, outside a toolbar
            button->setAutoRaise(true);
            buttons->addWidget(button);
            m_buttons.append(button);
        }
    }
    setIconsOnly(false);

    m_scrollArea = new QScrollArea(this);
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setFrameStyle(QFrame::NoFrame);
    auto *content = new QWidget(m_scrollArea);

    const auto createGroup = [content](const char *name, const QString &title) {
        auto *group = new QGroupBox(title, content);
        group->setObjectName(QLatin1String(name));
        return group;
    };
    m_general = createGroup("general", i18nc("@title:group", "General"));
    m_display = createGroup("display", i18nc("@title:group", "Display"));
    m_input = createGroup("input", i18nc("@title:group", "Keyboard and Mouse"));
    m_shares = createGroup("shares", i18nc("@title:group", "Shares"));
    m_advanced = createGroup("advanced", i18nc("@title:group", "Connection"));
    m_security = createGroup("security", i18nc("@title:group", "Security"));

    m_previewGroup = new QGroupBox(i18nc("@title:group", "Preview"), content);
    m_preview = new QLabel(m_previewGroup);
    m_preview->setObjectName(QStringLiteral("preview"));
    m_preview->setAlignment(Qt::AlignCenter);
    m_preview->setWordWrap(true);
    m_preview->setFixedSize(PreviewSize);
    auto *previewLayout = new QVBoxLayout(m_previewGroup);
    previewLayout->addWidget(m_preview);
    setPreview({});

    auto *top = new QHBoxLayout;
    top->addWidget(m_general, 1);
    top->addWidget(m_previewGroup);

    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->addLayout(top);
    for (QGroupBox *group : {m_display, m_input, m_shares, m_advanced, m_security}) {
        contentLayout->addWidget(group);
    }
    contentLayout->addStretch();
    m_scrollArea->setWidget(content);

    // The margins are around the header and inside the scroll area, whose bar stays at the edge
    auto *header = new QVBoxLayout;
    QMargins margins = contentLayout->contentsMargins();
    margins.setBottom(0);
    header->setContentsMargins(margins);
    header->addWidget(m_name);
    header->addLayout(buttons);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins({});
    layout->setSpacing(0);
    layout->addLayout(header);
    layout->addWidget(m_scrollArea, 1);
}


QSize MachineDetails::minimumSizeHint() const
{
    const QSize size = QWidget::minimumSizeHint();
    const int width = m_scrollArea->widget()->minimumSizeHint().width() + m_scrollArea->verticalScrollBar()->sizeHint().width();
    return {qMax(size.width(), width), size.height()};
}


void MachineDetails::setIconsOnly(bool iconsOnly)
{
    for (QToolButton *button : std::as_const(m_buttons)) {
        button->setToolButtonStyle(iconsOnly ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
    }
}


void MachineDetails::showMachine(const Machine &machine, const KConfigGroup &settings, const QString &lastConnection)
{
    m_name->setText(machine.name);
    const int port = machine.port > 0 ? machine.port : Machine::defaultPort(machine.protocol);
    FormSummary::Lines general{
        {.label = i18nc("@label", "Group:"), .value = machine.group.isEmpty() ? i18nc("@info group of a server", "None") : machine.group},
        {.label = i18nc("@label", "Protocol:"), .value = machine.protocol.toUpper()},
        {.label = i18nc("@label", "Host:"), .value = machine.address},
        {.label = i18nc("@label", "Port:"), .value = QString::number(port)},
        {.label = i18nc("@label", "Account:"),
         .value = machine.account.isEmpty() ? i18nc("@info account of a server", "Asked when connecting") : machine.account},
    };
    if (!lastConnection.isEmpty()) {
        general.append({.label = i18nc("@label", "Last connection:"), .value = lastConnection});
    }
    fill(m_general, general, 2, 3); // Short labels, next to the preview

    // The forms know the meaning and the default of each setting. They are never shown here.
    DisplayForm display;
    InputForm input;
    SharesForm shares;
    AdvancedForm advanced;
    SecurityForm security;
    const auto showForm = [&machine, &settings](auto &form, QGroupBox *group) {
        form.setProtocol(machine.protocol);
        form.load(settings);
        fill(group, form.summary(), 3, 2); // The same in all these groups, to align their values
    };
    showForm(display, m_display);
    showForm(input, m_input);
    showForm(shares, m_shares);
    showForm(advanced, m_advanced);
    showForm(security, m_security);
    updateGeometry();
}


void MachineDetails::setPreview(const QPixmap &screenshot)
{
    if (screenshot.isNull()) {
        m_preview->setText(i18nc("@info", "Shown while connected")); // Also removes the image
        return;
    }
    // VNC servers leave the unused byte of each pixel at zero, which would make it transparent
    QImage image = screenshot.toImage();
    if (image.depth() == 32) {
        image.reinterpretAsFormat(QImage::Format_RGB32);
        image.convertTo(QImage::Format_ARGB32_Premultiplied); // Sets the byte
    }
    const qreal ratio = devicePixelRatioF();
    image = image.scaled(PreviewSize * ratio, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    image.setDevicePixelRatio(ratio);
    m_preview->setPixmap(QPixmap::fromImage(image));
}


void MachineDetails::setPreviewVisible(bool visible)
{
    m_previewGroup->setVisible(visible);
}

