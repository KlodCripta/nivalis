// SPDX-License-Identifier: GPL-3.0-only
#include "ChatSession.h"
#include <QDateTime>
#include <QSslError>
#include <QUuid>
#include <QXmppConfiguration.h>
#if __has_include(<QXmppAuthenticationError.h>)
#include <QXmppAuthenticationError.h>
#endif
#include <QXmppLogger.h>
#include <QXmppMessage.h>
#include <QXmppTask.h>
#include <QXmppPresence.h>
#include <utility>
#include <variant>

namespace {
struct Occupant {
    bool affiliated;
    QString bareJid;
};

Occupant occupant(const QXmppPresence &p)
{
#if QXMPP_VERSION >= QT_VERSION_CHECK(1, 16, 0)
    const auto item = p.mucParticipantItem();
    using A = QXmpp::Muc::Affiliation;
    const auto affiliation = item.affiliation();
    const bool allowed = affiliation == A::Member || affiliation == A::Admin || affiliation == A::Owner;
#else
    const auto item = p.mucItem();
    const auto affiliation = item.affiliation();
    const bool allowed = affiliation == QXmppMucItem::MemberAffiliation
                      || affiliation == QXmppMucItem::AdminAffiliation
                      || affiliation == QXmppMucItem::OwnerAffiliation;
#endif
    return {allowed, item.jid().section('/', 0, 0).toLower()};
}
}

ChatSession::ChatSession(LocalStore &s, QStringList names, QString server, QString endpoint)
    : store(s), users(std::move(names)), domain(std::move(server)), host(std::move(endpoint))
{
    if (client.logger()) client.logger()->setLoggingType(QXmppLogger::NoLogging);
    heartbeat.setInterval(60000);
    connect(&heartbeat, &QTimer::timeout, this, &ChatSession::publishPoint);
    expiry.setInterval(3000);
    connect(&expiry, &QTimer::timeout, this, &ChatSession::expirePoints);
    joinTimer.setSingleShot(true);
    connect(&joinTimer, &QTimer::timeout, this, [this] {
        familyState(false, "Tempo scaduto. Riconnettiti");
    });
    connect(&client, &QXmppClient::presenceReceived, this, &ChatSession::presence);
    retry.setSingleShot(true);
    connect(&retry, &QTimer::timeout, this, &ChatSession::attempt);
    timeout.setSingleShot(true);
    connect(&timeout, &QTimer::timeout, this, [this] {
        failed("Tempo scaduto");
        client.disconnectFromServer();
    });
    connect(&client, &QXmppClient::connected, this, [this] {
        if (!connecting) { client.disconnectFromServer(); return; }
        delay = 2;
        update(true, false, "Connesso");
        joinFamily();
    });
    connect(&client, &QXmppClient::disconnected, this, [this] {
        if (connected || connecting) failed("Disconnesso");
    });
    connect(&client, &QXmppClient::sslErrors, this, [this](const QList<QSslError> &) {
        failed("Certificato rifiutato", true);
    });
    connect(&client, &QXmppClient::errorOccurred, this, [this](const QXmppError &e) {
        if (!connected && !connecting) return;
        const auto info = e.description.toLower();
        bool auth = info.contains("auth") || info.contains("sasl") || info.contains("password");
#if __has_include(<QXmppAuthenticationError.h>)
        auth |= e.holdsType<QXmpp::AuthenticationError>();
#endif
        const bool conflict = info.contains("conflict");
        failed(auth ? "Accesso rifiutato" : conflict ? "Conflitto di sessione" :
               "Errore di connessione", auth || conflict);
        client.disconnectFromServer();
    });
    connect(&client, &QXmppClient::messageReceived, this, &ChatSession::receive);
}

ChatSession::~ChatSession()
{
    QObject::disconnect(&client, nullptr, this, nullptr);
    if (client.state() != QXmppClient::DisconnectedState) client.disconnectFromServer();
}

void ChatSession::update(bool live, bool working, const QString &label)
{
    if (!working) timeout.stop();
    connected = live;
    if (!live) familyState(false, "Disconnesso");
    connecting = working;
    notice = label;
    emit changed();
}

void ChatSession::login(const QString &password)
{
    if (busy() || connected || password.isEmpty()) return;
    credential = password;
    delay = 2;
    attempt();
}

void ChatSession::setReconnect(bool enabled)
{
    reconnect = enabled;
    if (!enabled && retry.isActive()) logout();
}

void ChatSession::failed(const QString &label, bool permanent)
{
    if (permanent || !reconnect || credential.isEmpty()) {
        retry.stop();
        credential.clear();
        client.configuration().setPassword({});
        update(false, false, label);
        return;
    }
    retry.start(delay * 1000);
    delay = qMin(60, delay * 2);
    update(false, false, "Riconnessione…");
}

void ChatSession::attempt()
{
    if (credential.isEmpty()) return;
    if (client.state() != QXmppClient::DisconnectedState) {
        client.disconnectFromServer();
        failed("Riprova tra poco");
        return;
    }
    QXmppConfiguration cfg;
    cfg.setJid(jid(0));
    cfg.setHost(host);
    cfg.setPort(5222);
    cfg.setResource("Nivalis-" + QUuid::createUuid().toString(QUuid::WithoutBraces));
    cfg.setPassword(credential);
    cfg.setStreamSecurityMode(QXmppConfiguration::TLSRequired);
    cfg.setIgnoreSslErrors(false);
    cfg.setAutoReconnectionEnabled(false);
    cfg.setAutoAcceptSubscriptions(false);
    update(false, true, "Connessione…");
    timeout.start(20000);
    client.connectToServer(cfg);
}

void ChatSession::logout()
{
    credential.clear();
    retry.stop();
    update(false, false, "Disconnesso");
    client.disconnectFromServer();
    client.configuration().setPassword({});
}

bool ChatSession::submit(int thread, const QString &body)
{
    if (!connected || !client.isAuthenticated() || thread < 0 || thread >= users.size()
        || (thread == 0 && !inFamily())
        || body.trimmed().isEmpty() || body.size() > 3000) return false;
    const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const auto row = store.write(thread, body.trimmed(), 0, id, "In corso", QDateTime::currentMSecsSinceEpoch());
    if (row.isEmpty()) return false;
    emit appended(thread, row);
    QXmppMessage stanza;
    stanza.setType(thread == 0 ? QXmppMessage::GroupChat : QXmppMessage::Chat);
    // XEP-0184 only applies to direct chats here. A room echo has separate semantics.
    if (thread > 0) stanza.setReceiptRequested(true);
    stanza.setId(id);
    stanza.setTo(thread == 0 ? roomJid() : jid(thread));
    stanza.setBody(body.trimmed());
    client.send(std::move(stanza)).then(this, [this, thread, id](QXmpp::SendResult result) {
        const auto *ok = std::get_if<QXmpp::SendSuccess>(&result);
        // For group messages a reflected stanza is stronger than a stream acknowledgement.
        if (thread == 0 && ok) return;
        mark(thread, id, !ok ? "Invio incerto" : (ok->acknowledged ? "Ricevuto dal server" : "Inviato"));
    });
    return true;
}

void ChatSession::mark(int thread, const QString &id, const QString &state)
{
    if (!store.mark(thread, id, state)) return;
    emit progress(thread, id, state);
}

void ChatSession::receive(const QXmppMessage &msg)
{
    const auto from = msg.from().section('/', 0, 0).toLower();
    if (from == roomJid()) {
        receiveFamily(msg);
        return;
    }
    int thread = 1;
    while (thread < users.size() && jid(thread) != from) ++thread;
    if (thread >= users.size()) return;
    if (msg.type() == QXmppMessage::Error) {
        if (!msg.id().isEmpty()) mark(thread, msg.id(), "Rifiutato");
        return;
    }
    if (msg.type() != QXmppMessage::Chat && msg.type() != QXmppMessage::Normal) return;
    if (!msg.receiptId().isEmpty()) {
        // Match both the sender's bare JID (thread) and our outgoing message ID.
        mark(thread, msg.receiptId(), "Consegnato");
        return;
    }
    if (msg.body().trimmed().isEmpty() || msg.body().size() > 3000) return;
    const auto stamp = msg.stamp().isValid() ? msg.stamp().toMSecsSinceEpoch()
                                             : QDateTime::currentMSecsSinceEpoch();
    const auto id = msg.id().isEmpty() ? QUuid::createUuid().toString() : msg.id();
    const auto row = store.write(thread, msg.body(), thread, id, "", stamp);
    if (row.isEmpty()) {
        update(connected, connecting, "Errore archivio");
        return;
    }
    if (row.contains("body")) emit appended(thread, row);
    // Acknowledge only stored messages (including redeliveries) from known peers.
    if (msg.isReceiptRequested() && !msg.id().isEmpty()) {
        QXmppMessage receipt;
        receipt.setType(msg.type());
        receipt.setTo(msg.from());
        receipt.setReceiptId(msg.id());
        client.send(std::move(receipt));
    }
}

void ChatSession::familyState(bool ready, const QString &label)
{
    joinTimer.stop();
    joined = ready;
    if (!ready) {
        occupants.clear();
        member = false;
        heartbeat.stop();
        expiry.stop();
        ++generation;
        localPoint.reset();
        pointError.clear();
        remote.clear();
        emit sharingChanged();
    }
    emit pointsChanged();
    roomNotice = label;
    emit familyChanged();
}

void ChatSession::joinFamily()
{
    familyState(false, "Accesso in corso…");
    QXmppPresence request;
    request.setTo(roomJid() + "/" + users.first());
    request.setMucSupported(true);
    joinTimer.start(15000);
    client.send(std::move(request)).then(this, [this](QXmpp::SendResult result) {
        if (joinTimer.isActive() && !std::holds_alternative<QXmpp::SendSuccess>(result))
            familyState(false, "Stanza non raggiungibile");
    });
}

void ChatSession::presence(const QXmppPresence &p)
{
    if (!connected || p.from().section('/', 0, 0).toLower() != roomJid()) return;
    const auto nick = p.from().section('/', 1);
    if (p.type() == QXmppPresence::Error && joinTimer.isActive()
        && (nick.isEmpty() || nick == users.first())) {
        using Error = QXmppStanza::Error;
        switch (p.error().condition()) {
        case Error::RegistrationRequired:
        case Error::Forbidden:
            familyState(false, "Accesso negato · solo membri");
            break;
        case Error::Conflict:
            familyState(false, "Nome già in uso");
            break;
        default:
            familyState(false, "Stanza non disponibile");
        }
        return;
    }
    if (!inFamily() && !joinTimer.isActive()) return;
    if (!p.mucStatusCodes().contains(110)) {
        // Existing occupants arrive before our own join confirmation.
        if (users.indexOf(nick) > 0) readPoint(p, nick);
        if (p.type() == QXmppPresence::Error && sharing()
            && (nick.isEmpty() || nick == users.first())) failPoint();
        return;
    }
    if (p.type() == QXmppPresence::Unavailable) {
        familyState(false, "Accesso terminato");
    } else if (p.type() == QXmppPresence::Available && nick == users.first()) {
        member = occupant(p).affiliated;
        if (!member) {
            stopSharing();
            familyState(false, "Appartenenza al gruppo non confermata");
            return;
        }
        familyState(true, "Nel gruppo");
    }
}

void ChatSession::receiveFamily(const QXmppMessage &msg)
{
    if (!inFamily()) return;
    if (msg.type() == QXmppMessage::Error) {
        if (!msg.id().isEmpty()) mark(0, msg.id(), "Rifiutato");
        return;
    }
    if (msg.type() != QXmppMessage::GroupChat || msg.body().trimmed().isEmpty()
        || msg.body().size() > 3000) return;
    // The local contact list filters displayed nicknames. Prosody enforces membership.
    const int sender = users.indexOf(msg.from().section('/', 1));
    if (sender < 0) return;
    if (sender == 0) {
        if (!msg.id().isEmpty()) mark(0, msg.id(), "Confermato dal gruppo");
        return;
    }
    const auto stamp = msg.stamp().isValid() ? msg.stamp().toMSecsSinceEpoch()
                                            : QDateTime::currentMSecsSinceEpoch();
    const auto id = msg.id().isEmpty() ? QUuid::createUuid().toString() : msg.id();
    const auto row = store.write(0, msg.body(), sender, id, "", stamp);
    if (row.contains("body")) emit appended(0, row);
    else if (row.isEmpty()) update(connected, connecting, "Errore archivio");
}

bool ChatSession::sharePoint(double latitude, double longitude)
{
    RoomPoint point{latitude, longitude, QDateTime::currentMSecsSinceEpoch()};
    if (!member || !inFamily() || !client.isAuthenticated() || !point.valid(point.time)) return false;
    localPoint = point;
    pointError.clear();
    heartbeat.start();
    emit sharingChanged();
    publishPoint();
    return sharing();
}

void ChatSession::stopSharing()
{
    if (!sharing()) return;
    heartbeat.stop();
    localPoint.reset();
    emit sharingChanged();
    publishPoint(); // Replace the room presence with one without a point.
}

void ChatSession::failPoint()
{
    ++generation;
    heartbeat.stop();
    localPoint.reset();
    pointError = "Aggiornamento non confermato";
    emit sharingChanged();
}

void ChatSession::publishPoint()
{
    const auto revision = ++generation;
    if (!inFamily() || !client.isAuthenticated() || (sharing() && !member)) {
        failPoint();
        return;
    }
    // Always directed to our occupant JID. Never set global presence or a message body.
    QXmppPresence presence;
    presence.setTo(roomJid() + "/" + users.first());
    if (localPoint) {
        localPoint->time = QDateTime::currentMSecsSinceEpoch();
        localPoint->attachTo(presence);
    }
    client.send(std::move(presence)).then(this, [this, revision](QXmpp::SendResult result) {
        if (revision == generation && !std::holds_alternative<QXmpp::SendSuccess>(result))
            failPoint();
    });
}

void ChatSession::readPoint(const QXmppPresence &p, const QString &nick)
{
    const auto sender = occupant(p);
    const bool allowed = sender.affiliated
                      && (sender.bareJid.isEmpty() || sender.bareJid == nick + "@" + domain);
    const auto now = QDateTime::currentMSecsSinceEpoch();
    const bool presentNow = allowed && p.type() == QXmppPresence::Available;
    if (occupants.contains(nick) != presentNow) {
        if (presentNow) occupants.append(nick);
        else occupants.removeAll(nick);
        if (inFamily()) emit familyChanged();
    }
    const auto point = allowed && p.type() == QXmppPresence::Available
                     ? RoomPoint::fromPresence(p, now) : std::nullopt;
    if (point) {
        if (remote.value(nick).toMap().value("time").toLongLong() > point->time) return;
        remote.insert(nick, QVariantMap{{"lat", point->latitude}, {"lon", point->longitude},
                                        {"time", point->time}});
        if (!expiry.isActive()) expiry.start();
    } else if (!remote.remove(nick)) return;
    if (inFamily()) emit pointsChanged();
}

void ChatSession::expirePoints()
{
    const auto now = QDateTime::currentMSecsSinceEpoch();
    const auto before = remote.size();
    for (auto it = remote.begin(); it != remote.end();) {
        const auto time = it.value().toMap().value("time").toLongLong();
        if (time <= now - RoomPoint::lifetime || time > now + 30000) it = remote.erase(it);
        else ++it;
    }
    if (remote.isEmpty()) expiry.stop();
    if (before != remote.size() && inFamily()) emit pointsChanged();
}
