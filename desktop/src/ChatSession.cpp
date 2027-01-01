// SPDX-License-Identifier: GPL-3.0-only
#include "ChatSession.h"
#include <QDateTime>
#include <QSslError>
#include <QUuid>
#include <QXmppConfiguration.h>
#include <QXmppLogger.h>
#include <QXmppMessage.h>
#include <QXmppTask.h>
#include <QXmppPresence.h>
#include <utility>
#include <variant>

ChatSession::ChatSession(LocalStore &s, QStringList names, QString server, QString endpoint)
    : store(s), users(std::move(names)), domain(std::move(server)), host(std::move(endpoint))
{
    if (client.logger()) client.logger()->setLoggingType(QXmppLogger::NoLogging);
    joinTimer.setSingleShot(true);
    connect(&joinTimer, &QTimer::timeout, this, [this] {
        familyState(false, "Tempo scaduto. Riconnettiti");
    });
    connect(&client, &QXmppClient::presenceReceived, this, &ChatSession::presence);
    timeout.setSingleShot(true);
    connect(&timeout, &QTimer::timeout, this, [this] {
        update(false, false, "Tempo scaduto");
        client.disconnectFromServer();
    });
    connect(&client, &QXmppClient::connected, this, [this] {
        if (!connecting) { client.disconnectFromServer(); return; }
        update(true, false, "Connesso");
        joinFamily();
    });
    connect(&client, &QXmppClient::disconnected, this, [this] {
        if (connected || connecting) update(false, false, "Disconnesso");
    });
    connect(&client, &QXmppClient::sslErrors, this, [this](const QList<QSslError> &) {
        update(false, false, "Certificato rifiutato");
    });
    connect(&client, &QXmppClient::errorOccurred, this, [this](const QXmppError &e) {
        if (!connected && !connecting) return;
        const auto info = e.description.toLower();
        const bool auth = info.contains("auth") || info.contains("sasl") || info.contains("password");
        update(false, false, auth ? "Accesso rifiutato" : "Errore di connessione");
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
    if (connecting || connected || password.isEmpty()) return;
    if (client.state() != QXmppClient::DisconnectedState) {
        client.disconnectFromServer();
        update(false, false, "Riprova tra poco");
        return;
    }
    QXmppConfiguration cfg;
    cfg.setJid(jid(0));
    cfg.setHost(host);
    cfg.setPort(5222);
    cfg.setResource("Nivalis-" + QUuid::createUuid().toString(QUuid::WithoutBraces));
    cfg.setPassword(password);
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
    // XEP-0045 status 110 identifies our own presence, even if other members arrive first.
    if (!p.mucStatusCodes().contains(110)) return;
    if (p.type() == QXmppPresence::Unavailable) {
        familyState(false, "Accesso terminato");
    } else if (p.type() == QXmppPresence::Available && nick == users.first()) {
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
    // Lab profiles use the four known nicknames. Prosody decides who may enter.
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
