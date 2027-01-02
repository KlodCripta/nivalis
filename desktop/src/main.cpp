// SPDX-License-Identifier: GPL-3.0-only
#include "ChatSession.h"
#include "NetworkProfile.h"
#include "PlaceSearch.h"
#include <QNetworkAccessManager>
#include <memory>
#include <QRegularExpression>
#include <QCommandLineParser>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QApplication>
#include "Desktop.h"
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
    QApplication app(argc, argv);
    app.setApplicationName("NivalisAlpha");
    app.setApplicationDisplayName("Nivalis");
    app.setDesktopFileName("nivalis-alpha");
    app.setApplicationVersion(NIVALIS_VERSION);
    app.setWindowIcon(QIcon(":/assets/nivalis.png"));

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({"demo","Open local demo"});
    parser.addOption({"setup","Choose or configure an account"});
    parser.addOption({"contacts","Comma-separated local names of other users","names"});
    parser.addOption({"profile", "Four local demo names in a JSON array, self first.", "file"});
    parser.addOption({"account", "Local username", "name"});
    parser.addOption({"domain", "XMPP domain name for authentication and TLS", "domain"});
    parser.addOption({"host", "Optional IP address override", "address"});
    parser.process(app);
    QSettings accounts(QSettings::IniFormat, QSettings::UserScope, "NivalisAlpha", "accounts");
    Profile profile;
    const bool demo = parser.isSet("demo") || parser.isSet("profile");
    if (!parser.positionalArguments().isEmpty() ||
        (!parser.isSet("account") && (parser.isSet("contacts") || parser.isSet("domain") || parser.isSet("host")))) {
        parser.showHelp(1);
    }
    if (demo && (parser.isSet("account") || parser.isSet("setup"))) return 1;
    if (parser.isSet("account")) {
        profile.user = parser.value("account").toLower();
        profile.domain = parser.value("domain").toLower();
        profile.host = parser.value("host");
        profile.people = {profile.user};
        if (parser.isSet("contacts"))
            profile.people += parser.value("contacts").toLower().split(',', Qt::SkipEmptyParts);
        else if (QRegularExpression("^test[1-4]$").match(profile.user).hasMatch()) {
            for (int i=1;i<=4;++i) {
                auto peer = "test"+QString::number(i);
                if (peer != profile.user) profile.people << peer;
            }
        }
        if (profile.domain.isEmpty()) {
            const auto saved = accounts.value("accounts").toStringList();
            QStringList matches;
            for (const auto &jid : saved)
                if (jid.section('@',0,0) == profile.user) matches << jid;
            if (matches.size() == 1) profile = Profile::read(accounts,matches.first());
            else {
                const auto previous = Profile::read(accounts,matches.isEmpty() ? saved.value(0) : matches.first());
                profile.domain = previous.domain;
                profile.host = previous.host;
            }
            if ((matches.size()!=1 || parser.isSet("setup")) &&
                !Profile::choose(accounts,profile,accounts.value("english").toBool(),false)) return 0;
        }
        if (!profile.save(accounts)) {
            qCritical("Verifica --account, --domain, --host e --contacts.");
            return 1;
        }
    } else if (!demo) {
        profile = Profile::read(accounts, accounts.value("accounts").toStringList().value(0));
        if ((!profile.valid() || parser.isSet("setup")) &&
            !Profile::choose(accounts,profile,accounts.value("english").toBool(),true)) return 0;
    }
    const bool live = profile.valid();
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

    if (live) people = profile.people;
    else profile.people = people;
    const auto identity = live ? profile.jid().toUtf8()
        : QJsonDocument(QJsonArray::fromStringList(people)).toJson(QJsonDocument::Compact);
    const auto key = QCryptographicHash::hash(identity, QCryptographicHash::Sha256).toHex();
    const auto base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    const QDir dir(base + (live ? "/xmpp/" : "/demo/") + QString::fromLatin1(key));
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
    if (!store.open(dir.filePath("history.sqlite"), QDir(base).filePath("device.ini"))
        || (live && !store.bindContacts(people))) {
        qCritical("Archivio non disponibile. Controlla la cartella del profilo e il driver Qt QSQLITE.");
        return 2;
    }
    QVariantMap initial{{"people", people}, {"store", QVariant::fromValue(&store)}};
    std::unique_ptr<ChatSession> session;
    if (live) {
        session = std::make_unique<ChatSession>(store, people, profile.domain, profile.host);
        initial.insert("session", QVariant::fromValue(session.get()));
    }
    QNetworkAccessManager http;
    PlaceSearch search(http);
    initial.insert("placeSearch", QVariant::fromValue(&search));
    NetworkProfile network;
    initial.insert("network", QVariant::fromValue(&network));
    Desktop desktop(accounts, dir.filePath("preferences.ini"), profile, session.get());
    initial.insert("desktop", QVariant::fromValue(&desktop));
    QQmlApplicationEngine engine;
    engine.setInitialProperties(initial);
    engine.load(QUrl("qrc:/ui/Main.qml"));
    if (engine.rootObjects().isEmpty() || !store.ready()) {
        qCritical("Verifica i moduli QML installati e la lettura della cronologia.");
        return 3;
    }
    desktop.attach(qobject_cast<QWindow *>(engine.rootObjects().first()));
    const int result = app.exec();
    if (session) session->logout();
    if (desktop.switching) {
        lock.unlock();
        if (!QProcess::startDetached(app.applicationFilePath(),QStringList{})) return 4;
    }
    return result;
}
