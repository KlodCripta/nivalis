// SPDX-License-Identifier: GPL-3.0-only
#include "ChatSession.h"
#include "NetworkProfile.h"
#include "PlaceSearch.h"
#include <QNetworkAccessManager>
#include <memory>
#include <QHostAddress>
#include <QRegularExpression>
#include <QCommandLineParser>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLockFile>
#include <QQmlApplicationEngine>
#include <QStandardPaths>
#include <sys/stat.h>

int main(int argc, char **argv)
{
    ::umask(0077);
    QGuiApplication app(argc, argv);
    app.setApplicationName("NivalisLab");
    app.setApplicationDisplayName("Nivalis");
    app.setApplicationVersion(NIVALIS_VERSION);
    app.setWindowIcon(QIcon(":/assets/nivalis.png"));

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({"profile", "Four local demo names in a JSON array, self first.", "file"});
    parser.addOption({"account", "Local name of the test account (test1 to test4)", "name"});
    parser.addOption({"domain", "XMPP domain name for authentication and TLS", "domain"});
    parser.addOption({"host", "LAN address of the server", "address"});
    parser.process(app);
    const bool live = parser.isSet("account");
    const auto domain = parser.value("domain").toLower();
    const auto host = parser.value("host");
    if (live && (parser.isSet("profile") || QHostAddress(host).isNull()
        || !QRegularExpression("^[a-z0-9][a-z0-9.-]*[a-z0-9]$").match(domain).hasMatch())) {
        qCritical("Specificare il dominio XMPP e l'indirizzo LAN del server.");
        return 1;
    }
    QStringList people{"Io", "Irene", "Elia", "Marta"};
    if (parser.isSet("profile")) {
        QFile f(parser.value("profile"));
        if (!f.open(QIODevice::ReadOnly) || f.size() > 4096) {
            qCritical("Impossibile leggere il profilo locale.");
            return 1;
        }
        const auto array = QJsonDocument::fromJson(f.readAll()).array();
        people.clear();
        for (const auto &value : array) {
            const auto name = value.toString().trimmed();
            if (name.isEmpty() || name.size() > 12 || name.contains('<') || name.contains('\n')) {
                qCritical("Controlla i nomi nel profilo locale.");
                return 1;
            }
            people.append(name);
        }
        if (people.size() != 4) {
            qCritical("Il profilo di prova richiede quattro nomi.");
            return 1;
        }
    }

    if (live) {
        people = QStringList{"test1", "test2", "test3", "test4"};
        const auto account = parser.value("account");
        if (!people.removeOne(account)) {
            qCritical("Usa uno degli account di prova da test1 a test4.");
            return 1;
        }
        people.prepend(account);
    }
    // Avoid reassigning demo conversations when labels or their order change.
    const auto key = QCryptographicHash::hash(
        QJsonDocument(QJsonArray::fromStringList(people)).toJson(QJsonDocument::Compact) + domain.toUtf8(),
        QCryptographicHash::Sha256).toHex();
    const auto base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    const QDir dir(base + (live ? "/xmpp-lab05/" : "/demo-lab05/") + QString::fromLatin1(key));
    if (base.isEmpty() || !QDir().mkpath(dir.path())) {
        qCritical("Impossibile creare la cartella del profilo.");
        return 2;
    }
    QLockFile lock(dir.filePath("session.lock"));
    lock.setStaleLockTime(0);
    if (!lock.tryLock()) {
        qCritical("Profilo già aperto o cartella non scrivibile.");
        return 2;
    }
    LocalStore store;
    if (!store.open(dir.filePath("history.sqlite"), QDir(base).filePath("device-lab05.ini"))) {
        qCritical("Archivio non disponibile. Controlla la cartella del profilo e il driver Qt QSQLITE.");
        return 2;
    }
    QVariantMap initial{{"people", people}, {"store", QVariant::fromValue(&store)}};
    std::unique_ptr<ChatSession> session;
    if (live) {
        session = std::make_unique<ChatSession>(store, people, domain, host);
        initial.insert("session", QVariant::fromValue(session.get()));
    }
    QNetworkAccessManager http;
    PlaceSearch search(http);
    initial.insert("placeSearch", QVariant::fromValue(&search));
    NetworkProfile network;
    initial.insert("network", QVariant::fromValue(&network));
    QQmlApplicationEngine engine;
    engine.setInitialProperties(initial);
    engine.load(QUrl("qrc:/ui/Main.qml"));
    if (engine.rootObjects().isEmpty() || !store.ready()) {
        qCritical("Verifica i moduli QML installati e la lettura della cronologia.");
        return 3;
    }
    return app.exec();
}
