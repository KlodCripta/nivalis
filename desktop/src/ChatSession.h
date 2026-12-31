// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "LocalStore.h"
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QXmppClient.h>

class ChatSession final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool online READ online NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString address READ address CONSTANT)
public:
    ChatSession(LocalStore &store, QStringList users, QString domain, QString host);
    ~ChatSession() override;
    bool online() const { return connected; }
    bool busy() const { return connecting; }
    QString status() const { return notice; }
    QString address() const { return jid(0); }
    Q_INVOKABLE void login(const QString &password);
    Q_INVOKABLE void logout();
    Q_INVOKABLE bool submit(int thread, const QString &body);

signals:
    void changed();
    void appended(int thread, const QVariantMap &record);
    void progress(int thread, const QString &id, const QString &state);

private:
    LocalStore &store;
    const QStringList users;
    const QString domain, host;
    QXmppClient client;
    QTimer timeout;
    bool connected = false, connecting = false;
    QString notice = "Disconnesso";
    QString jid(int i) const { return users.at(i) + "@" + domain; }
    void update(bool live, bool working, const QString &label);
    void receive(const QXmppMessage &msg);
    void mark(int thread, const QString &id, const QString &state);
};
