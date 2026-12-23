/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "model/machinestore.h"

#include <KXmlGuiWindow>

#include <QHash>
#include <QUrl>

class MachineDetails;
class MachineList;
class MachineModel;
class QLabel;
class QSplitter;
class QStackedWidget;
class RemoteViewFactory;
class SessionWindow;

/** Main window: the list of machines, and the details of the selected one. */
class ManagerWindow : public KXmlGuiWindow
{
    Q_OBJECT

public:
    explicit ManagerWindow(KSharedConfig::Ptr machines = MachineStore::defaultConfig(), QWidget *parent = nullptr);
    ~ManagerWindow() override;

private:
    void loadProtocols();
    void createActions();
    QAction *createAction(const QString &name, const QString &icon, const QString &text, void (ManagerWindow::*slot)());
    QWidget *createContent();
    void updateCurrent();
    void updateActions();
    void updateSummary();
    void showMenu(const QPoint &globalPosition);

    void newMachine();
    void configureMachine();
    void duplicateMachine();
    void removeMachine();
    void moveUp();
    void moveDown();
    void moveBy(int rows);
    void renameGroup();
    void connectMachine();
    void disconnectMachine();
    void quickConnect();
    void forgetPasswords();

    /** The names of all the machines but one. */
    QStringList otherNames(const QString &id) const;
    RemoteViewFactory *factoryFor(const QUrl &url) const;
    /** Null if no plugin supports the address. */
    SessionWindow *createSession(const QUrl &url, const KConfigGroup &settings) const;
    /** Whether a machine has a session that is not over. */
    bool isActive(const QString &id) const;
    void showForgetErrors(const QStringList &errors);

    MachineStore *const m_store;
    MachineModel *const m_model;
    QList<RemoteViewFactory *> m_factories;
    /** By machine. A session that failed keeps its window, to explain why. */
    QHash<QString, SessionWindow *> m_sessions;

    QStackedWidget *m_pages = nullptr;
    QSplitter *m_splitter = nullptr;
    MachineList *m_list = nullptr;
    QStackedWidget *m_detailPages = nullptr;
    MachineDetails *m_details = nullptr;
    QLabel *m_summary = nullptr;
};
