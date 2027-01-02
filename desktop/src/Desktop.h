// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "Profile.h"
#include <QMenu>
#include <QSystemTrayIcon>
#include <QWindow>

class ChatSession;
class Desktop final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap options READ options NOTIFY changed)
public:
    Desktop(QSettings &accounts, const QString &path, Profile profile, ChatSession *chat);
    void attach(QWindow *window);
    QVariantMap options() const;
    Q_INVOKABLE void settings();
    Q_INVOKABLE void login(const QString &password);
    Q_INVOKABLE bool hideToTray();
    Q_INVOKABLE void quit();
    Q_INVOKABLE bool closeRequested();
    Q_INVOKABLE void notify(int thread, const QString &name);
    bool switching = false;
signals:
    void changed();
private:
    QSettings &accounts;
    QSettings prefs;
    Profile profile;
    ChatSession *chat;
    QWindow *window = nullptr;
    QMenu menu;
    QSystemTrayIcon tray;
    QString pending, helper, previewTheme;
    bool quitting = false;
    bool writing = false, inSettings = false;
    bool flag(QString key, bool fallback = false) const;
    QString t(const QString &it,const QString &en) const;
    void secret(QString operation, const QString &password = {});
    void restore();
    void finishExit();
    void refresh();
};
