// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "LocalStore.h"
#include "RoomPoint.h"
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QXmppClient.h>

class ChatSession final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList present READ present NOTIFY familyChanged)
    Q_PROPERTY(bool sharing READ sharing NOTIFY sharingChanged)
    Q_PROPERTY(QVariantMap points READ points NOTIFY pointsChanged)
    Q_PROPERTY(QString shareError READ shareError NOTIFY sharingChanged)
    Q_PROPERTY(bool online READ online NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(bool inFamily READ inFamily NOTIFY familyChanged)
    Q_PROPERTY(QString familyStatus READ familyStatus NOTIFY familyChanged)
    Q_PROPERTY(QString address READ address CONSTANT)
public:
    ChatSession(LocalStore &store, QStringList users, QString domain, QString host);
    ~ChatSession() override;
    bool sharing() const { return localPoint.has_value(); }
    QString shareError() const { return pointError; }
    QVariantMap points() const { return inFamily() ? remote : QVariantMap{}; }
    Q_INVOKABLE bool sharePoint(double latitude, double longitude);
    Q_INVOKABLE void stopSharing();
    bool online() const { return connected; }
    bool inFamily() const { return connected && joined; }
    QString familyStatus() const { return roomNotice; }
    QStringList present() const { return inFamily() ? occupants : QStringList{}; }
    bool busy() const { return connecting || retry.isActive(); }
    void setReconnect(bool enabled);
    QString status() const { return notice; }
    QString address() const { return jid(0); }
    Q_INVOKABLE void login(const QString &password);
    Q_INVOKABLE void logout();
    Q_INVOKABLE bool submit(int thread, const QString &body);

signals:
    void sharingChanged();
    void pointsChanged();
    void changed();
    void familyChanged();
    void appended(int thread, const QVariantMap &record);
    void progress(int thread, const QString &id, const QString &state);

private:
    LocalStore &store;
    const QStringList users;
    const QString domain, host;
    QXmppClient client;
    QTimer timeout, joinTimer, heartbeat, expiry, retry;
    QStringList occupants;
    QString credential;
    bool reconnect = true;
    int delay = 2;
    void attempt();
    void failed(const QString &label, bool permanent = false);
    std::optional<RoomPoint> localPoint;
    QString pointError;
    QVariantMap remote;
    quint64 generation = 0;
    bool member = false;
    void publishPoint();
    void readPoint(const QXmppPresence &p, const QString &nick);
    void expirePoints();
    void failPoint();
    bool joined = false;
    QString roomNotice = "Disconnesso";
    QString roomJid() const { return "famiglia@conference." + domain; }
    void joinFamily();
    void familyState(bool ready, const QString &label);
    void presence(const QXmppPresence &stanza);
    void receiveFamily(const QXmppMessage &msg);
    bool connected = false, connecting = false;
    QString notice = "Disconnesso";
    QString jid(int i) const { return users.at(i) + "@" + domain; }
    void update(bool live, bool working, const QString &label);
    void receive(const QXmppMessage &msg);
    void mark(int thread, const QString &id, const QString &state);
};
