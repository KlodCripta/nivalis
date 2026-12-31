// SPDX-License-Identifier: GPL-3.0-only
#include "LocalStore.h"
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
    parser.process(app);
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

    // Avoid reassigning demo conversations when labels or their order change.
    const auto key = QCryptographicHash::hash(
        QJsonDocument(QJsonArray::fromStringList(people)).toJson(QJsonDocument::Compact),
        QCryptographicHash::Sha256).toHex();
    const auto base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    const QDir dir(base + "/demo-v1/" + QString::fromLatin1(key));
    if (base.isEmpty() || !QDir().mkpath(dir.path())) {
        qCritical("Impossibile creare la cartella della demo.");
        return 2;
    }
    QLockFile lock(dir.filePath("session.lock"));
    lock.setStaleLockTime(0);
    if (!lock.tryLock()) {
        qCritical("Profilo già aperto o cartella non scrivibile.");
        return 2;
    }
    LocalStore store;
    if (!store.open(dir.filePath("history.sqlite"))) {
        qCritical("Archivio non disponibile. Controlla la cartella della demo e il driver Qt QSQLITE.");
        return 2;
    }
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{"people", people}, {"store", QVariant::fromValue(&store)}});
    engine.load(QUrl("qrc:/ui/Main.qml"));
    if (engine.rootObjects().isEmpty() || !store.ready()) {
        qCritical("Verifica i moduli QML installati e la lettura della cronologia.");
        return 3;
    }
    return app.exec();
}
