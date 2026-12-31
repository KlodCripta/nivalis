// SPDX-License-Identifier: GPL-3.0-only
#include "LocalStore.h"
#include <QTemporaryDir>
#include <QtTest/QTest>
#include <QSqlQuery>

class StoreTest : public QObject
{
    Q_OBJECT
private slots:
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
