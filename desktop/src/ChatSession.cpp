// SPDX-License-Identifier: GPL-3.0-only
#include "ChatSession.h"
#include <QDateTime>
#include <QSslError>
#include <QUuid>
#include <QXmppConfiguration.h>
#include <QXmppLogger.h>
#include <QXmppMessage.h>
#include <QXmppTask.h>
#include <utility>
#include <variant>

ChatSession::ChatSession(LocalStore &s, QStringList names, QString server, QString endpoint)
    : store(s), users(std::move(names)), domain(std::move(server)), host(std::move(endpoint))
{
    if (client.logger()) client.logger()->setLoggingType(QXmppLogger::NoLogging);
    timeout.setSingleShot(true);
    connect(&timeout, &QTimer::timeout, this, [this] {
        update(false, false, "Tempo scaduto");
        client.disconnectFromServer();
    });
    connect(&client, &QXmppClient::connected, this, [this] {
        if (!connecting) { client.disconnectFromServer(); return; }
        update(true, false, "Connesso");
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
    if (!connected || !client.isAuthenticated() || thread < 1 || thread >= users.size()
        || body.trimmed().isEmpty() || body.size() > 3000) return false;
    const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const auto row = store.write(thread, body.trimmed(), 0, id, "In corso", QDateTime::currentMSecsSinceEpoch());
    if (row.isEmpty()) return false;
    emit appended(thread, row);
    QXmppMessage stanza;
    stanza.setType(QXmppMessage::Chat);
    stanza.setId(id);
    stanza.setTo(jid(thread));
    stanza.setBody(body.trimmed());
    client.send(std::move(stanza)).then(this, [this, thread, id](QXmpp::SendResult result) {
        const auto *ok = std::get_if<QXmpp::SendSuccess>(&result);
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
    int thread = 1;
    while (thread < users.size() && jid(thread) != from) ++thread;
    if (thread >= users.size()) return;
    if (msg.type() == QXmppMessage::Error) {
        if (!msg.id().isEmpty()) mark(thread, msg.id(), "Rifiutato");
        return;
    }
    if ((msg.type() != QXmppMessage::Chat && msg.type() != QXmppMessage::Normal)
        || msg.body().trimmed().isEmpty() || msg.body().size() > 3000) return;
    const auto stamp = msg.stamp().isValid() ? msg.stamp().toMSecsSinceEpoch()
                                             : QDateTime::currentMSecsSinceEpoch();
    const auto id = msg.id().isEmpty() ? QUuid::createUuid().toString() : msg.id();
    const auto row = store.write(thread, msg.body(), thread, id, "", stamp);
    if (row.contains("body")) emit appended(thread, row);
    else if (row.isEmpty()) update(connected, connecting, "Errore archivio");
}
