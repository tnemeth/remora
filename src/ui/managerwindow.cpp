/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "managerwindow.h"

#include <KActionCollection>
#include <KStandardAction>

#include <QWidget>

ManagerWindow::ManagerWindow(QWidget *parent)
    : KXmlGuiWindow(parent)
{
    setCentralWidget(new QWidget(this));
    KStandardAction::quit(this, &QWidget::close, actionCollection());
    setupGUI(QSize(900, 600), Keys | StatusBar | Save | Create, QStringLiteral("remoraui.rc"));
}
