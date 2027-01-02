// SPDX-License-Identifier: GPL-3.0-only
#include "LocalStore.h"
#include <QTemporaryDir>
#include <QSysInfo>
#include <QtTest/QTest>
#include <QSqlQuery>

class StoreTest : public QObject
{
    Q_OBJECT
private slots:
    void reorderAndUnread()
    {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("test.sqlite");
        {
            LocalStore s;
            QVERIFY(s.open(path));
            QVERIFY(s.bindContacts({"me","a","b","c","d","e"}));
            QVERIFY(s.write(5,"hello",5,"one","",500).contains("body"));
            QVERIFY(s.write(0,"family",5,"two","",500).contains("body"));
            QVERIFY(s.saveDraft(5,"private"));
            QCOMPARE(s.unread(5),1);
            QVERIFY(s.markRead(0));
        }
        LocalStore s;
        QVERIFY(s.open(path));
        QVERIFY(s.bindContacts({"me","b","e","a"}));
        QCOMPARE(s.messages(0).first().toMap()["sender"].toInt(),2);
        QCOMPARE(s.unread(0),0);
        QCOMPARE(s.unread(2),1);
        QCOMPARE(s.draft(2),"private");
        QVERIFY(s.draft(1).isEmpty());
        QVERIFY(s.messages(1).isEmpty());
        QVERIFY(s.markRead(2));
        QVERIFY(s.write(2,"late",2,"three","",100).contains("body"));
        QCOMPARE(s.unread(2),1);
        QVERIFY(!s.bindContacts({"me","a","a"}));
        QVERIFY(s.bindContacts({"me","b"}));
        QCOMPARE(s.messages(0).first().toMap()["sender"].toInt(),-1);
        QVERIFY(!s.markRead(2));
    }

    void deviceNameAcrossProfiles()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto config = dir.filePath("device.ini");
        {
            LocalStore store;
            QVERIFY(store.open(":memory:", config));
            QVERIFY(store.deviceName().isEmpty());
            const QString host = QSysInfo::machineHostName().section('.', 0, 0).trimmed();
            QVERIFY(!store.automaticName().isEmpty());
            if (!host.isEmpty() && host.compare("localhost", Qt::CaseInsensitive) != 0 && host != "(none)")
                QCOMPARE(store.automaticName(), host);
            QVERIFY(store.saveDeviceName("  Zenbook  "));
            QVERIFY(!store.saveDeviceName("A\nB"));
            QVERIFY(!store.saveDeviceName(QString(33, 'x')));
            QCOMPARE(store.deviceName(), "Zenbook");
        }
        {
            LocalStore second;
            QVERIFY(second.open(":memory:", config));
            QCOMPARE(second.deviceName(), "Zenbook");
            QVERIFY(second.saveDeviceName("  "));
            QVERIFY(second.deviceName().isEmpty());
        }
        LocalStore reset;
        QVERIFY(reset.open(":memory:", config));
        QVERIFY(reset.deviceName().isEmpty());
    }

    void manualPlaces()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto db = dir.filePath("local.sqlite");
        const QString home = "ace774ac-6c8c-4950-97cd-824c9998eac2";
        const QString away = "11b9f1f3-9142-4e1b-8e15-85d6439ba605";
        {
            LocalStore s;
            QVERIFY(s.open(db));
            QVERIFY(!s.hasPlaces());
            QVERIFY(!s.savePlace("", "Casa", {}, 45, 9));
            QVERIFY(!s.savePlace(home, "Casa", {}, 100, 9));
            QVERIFY(!s.savePlace(home, "Casa", {}, 45, 181));
            QVERIFY(!s.savePlace(home, "Casa", {}, qQNaN(), 10));
            QVERIFY(!s.savePlace(home, " ", {}, 45, 9));
            QVERIFY(s.savePlace(home, "Casa", "Via di prova", 45.5, 9.2));
            QVERIFY(s.savePlace(away, "Vacanze", {}, 44.1, 12.5));
            QVERIFY(s.hasPlaces());
            QVERIFY(s.messages(0).isEmpty());
        }
        LocalStore s, other;
        QVERIFY(s.open(db));
        QVERIFY(other.open(dir.filePath("other.sqlite")));
        QVERIFY(other.place(home).isEmpty());
        QCOMPARE(s.place(home).value("latitude").toDouble(), 45.5);
        QCOMPARE(s.place(home).value("address").toString(), "Via di prova");
        QVERIFY(s.savePlace(home, "Nuova casa", {}, 45, 10));
        QCOMPARE(s.place(home).value("label").toString(), "Nuova casa");
        QVERIFY(s.forgetPlace(home));
        QVERIFY(s.place(home).isEmpty());
        QCOMPARE(s.place(away).value("longitude").toDouble(), 12.5);
    }
    void receivedMessagesPreserveDrafts()
    {
        LocalStore s;
        QVERIFY(s.open(":memory:"));
        QVERIFY(s.saveDraft(1, "Bozza"));
        QVERIFY(s.write(1, "Prova", 1, "abc", "", 123).contains("body"));
        QVERIFY(s.write(1, "Prova", 1, "abc", "", 123).value("duplicate").toBool());
        QCOMPARE(s.messages(1).size(), 1);
        QCOMPARE(s.draft(1), QString("Bozza"));
        QVERIFY(s.write(2, "Errore", 1, "abc", "", 123).isEmpty());
        QVERIFY(s.write(1, "Invio", 0, "abc", "In corso", 124).contains("body"));
        QVERIFY(s.draft(1).isEmpty());
        QVERIFY(!s.mark(2, "abc", "Inviato"));
        QVERIFY(s.mark(1, "abc", "Rifiutato"));
        QVERIFY(!s.mark(1, "abc", "Inviato"));
        QCOMPARE(s.messages(1).last().toMap()["status"].toString(), QString("Rifiutato"));
    }
    void familyHistory()
    {
        LocalStore s;
        QVERIFY(s.open(":memory:"));
        QVERIFY(s.saveDraft(0, "Ancora da finire"));
        for (int sender = 1; sender <= 3; ++sender) {
            QVERIFY(s.write(0, "Ciao", sender, "same-id", "", 100).contains("body"));
            QVERIFY(s.write(0, "Ciao", sender, "same-id", "", 100).value("duplicate").toBool());
        }
        QCOMPARE(s.messages(0).size(), 3);
        QCOMPARE(s.draft(0), QString("Ancora da finire"));
        QVERIFY(s.messages(1).isEmpty());
        QVERIFY(s.write(0, "No", -1, "bad", "", 101).isEmpty());
        QVERIFY(s.write(0, "No", 4, "bad", "", 101).isEmpty());
        QVERIFY(s.write(0, "Risposta", 0, "same-id", "In corso", 102).contains("body"));
        QVERIFY(s.mark(0, "same-id", "Confermato dal gruppo"));
        QVERIFY(!s.mark(0, "same-id", "Invio incerto"));
        QVERIFY(s.draft(0).isEmpty());
        QCOMPARE(s.messages(0).size(), 4);
        QCOMPARE(s.messages(0).last().toMap()["status"].toString(), QString("Confermato dal gruppo"));
    }
    void deliveryState()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto db = dir.filePath("receipts.sqlite");
        {
            LocalStore s;
            QVERIFY(s.open(db));
            QVERIFY(s.write(1, "Primo", 0, "a", "In corso", 200).contains("body"));
            QVERIFY(s.write(1, "Prima", 1, "a", "", 100).contains("body"));
            QVERIFY(s.write(0, "Gruppo", 0, "a", "In corso", 100).contains("body"));
            QVERIFY(!s.mark(0, "a", "Consegnato"));
            QVERIFY(!s.mark(2, "a", "Consegnato"));
            QVERIFY(!s.mark(1, "altro", "Consegnato"));
            QVERIFY(s.mark(1, "a", "Consegnato"));
            QVERIFY(!s.mark(1, "a", "Ricevuto dal server"));
            QVERIFY(!s.mark(1, "a", "Invio incerto"));
            QVERIFY(!s.mark(1, "a", "Consegnato"));
        }
        LocalStore reopened;
        QVERIFY(reopened.open(db));
        const auto rows = reopened.messages(1);
        QCOMPARE(rows.size(), 2);
        QCOMPARE(rows.first().toMap()["body"].toString(), QString("Prima"));
        QCOMPARE(rows.first().toMap()["status"].toString(), QString(""));
        QCOMPARE(rows.last().toMap()["status"].toString(), QString("Consegnato"));
    }

    void reopen()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("local.sqlite");
        const QString text = QString::fromUtf8("Ciao! È l'ora di <uscire> 🌙");
        {
            LocalStore store;
            QVERIFY(store.open(path));
            QVERIFY(store.saveDraft(1, "ancora da scrivere"));
            QVERIFY(store.saveDraft(0, text));
            QVERIFY(!store.send(0, text).isEmpty());
            QVERIFY(!store.send(0, "Secondo").isEmpty());
            QVERIFY(!store.send(2, "Diretto").isEmpty());
        }
        LocalStore store;
        QVERIFY(store.open(path));
        const auto group = store.messages(0);
        QCOMPARE(group.size(), 2);
        QCOMPARE(group.at(0).toMap()["body"].toString(), text);
        QCOMPARE(group.at(1).toMap()["body"].toString(), QString("Secondo"));
        QVERIFY(store.draft(0).isEmpty());
        QCOMPARE(store.draft(1), QString("ancora da scrivere"));
        QVERIFY(store.messages(1).isEmpty());
        QCOMPARE(store.messages(2).size(), 1);
        QVERIFY(store.messages(3).isEmpty());
    }

    void rejectInvalidInput()
    {
        LocalStore store;
        QVERIFY(store.open(":memory:"));
        QVERIFY(store.send(4, "test").isEmpty());
        QVERIFY(store.send(-1, "test").isEmpty());
        QVERIFY(store.send(0, "  ").isEmpty());
        QVERIFY(!store.saveDraft(2, QString(3001, 'a')));
        QVERIFY(store.messages(0).isEmpty());
    }

    void rollbackOnFailure()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("test.sqlite");
        LocalStore store;
        QVERIFY(store.open(path));
        QVERIFY(store.saveDraft(3, "bozza"));
        {
            auto db = QSqlDatabase::addDatabase("QSQLITE", "inject");
            db.setDatabaseName(path);
            QVERIFY(db.open());
            QSqlQuery q(db);
            QVERIFY(q.exec("CREATE TRIGGER reject_delete BEFORE DELETE ON drafts "
                           "BEGIN SELECT RAISE(ABORT, 'test'); END"));
        }
        QSqlDatabase::removeDatabase("inject");
        QVERIFY(store.send(3, "bozza").isEmpty());
        QCOMPARE(store.draft(3), QString("bozza"));
        QVERIFY(store.messages(3).isEmpty());
    }
};
QTEST_GUILESS_MAIN(StoreTest)
#include "StoreTest.moc"
