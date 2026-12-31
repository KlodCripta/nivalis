// SPDX-License-Identifier: GPL-3.0-only
#include "LocalStore.h"
#include <QTemporaryDir>
#include <QQuickWindow>
#include <QQuickItem>
#include <QQmlApplicationEngine>
#include <QtTest/QTest>

class UiTest : public QObject
{
    Q_OBJECT
private slots:
    void sendAndReopen()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        for (int run = 0; run < 2; ++run) {
            LocalStore store;
            QVERIFY(store.open(dir.filePath("test.sqlite")));
            QQmlApplicationEngine engine;
            const QStringList people{"Io", "Irene", "Elia", "Marta"};
            engine.setInitialProperties({{"people", people}, {"testMode", true},
                                         {"store", QVariant::fromValue(&store)}});
            engine.load(QUrl("qrc:/ui/Main.qml"));
            QCOMPARE(engine.rootObjects().size(), 1);
            auto w = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            QVERIFY(w);
            auto input = w->findChild<QQuickItem *>("input");
            auto history = w->findChild<QQuickItem *>("history");
            auto map = w->findChild<QQuickItem *>("map");
            QVERIFY(input && history && map);
            QTRY_VERIFY(w->isVisible());
            QTRY_COMPARE(history->property("count").toInt(), 3 + run);
            if (run == 0) {
                input->forceActiveFocus();
                input->setProperty("text", "Prova di gruppo");
                QTest::keyClick(w, Qt::Key_Return);
                QTRY_COMPARE(history->property("count").toInt(), 4);
                QVERIFY(input->property("text").toString().isEmpty());
                input->setProperty("text", "Bozza famiglia");
            } else {
                QCOMPARE(input->property("text").toString(), QString("Bozza famiglia"));
            }
            const auto selectTab = [&](int i) {
                QTest::mouseClick(w, Qt::LeftButton, Qt::NoModifier,
                                  QPoint(w->width() * (2 * i + 1) / 8,
                                         qRound(map->y() + map->height()) + 50));
            };
            selectTab(1);
            QTRY_COMPARE(w->property("chat").toInt(), 1);
            QTRY_COMPARE(history->property("count").toInt(), 2 + run);
            if (run == 0) {
                input->setProperty("text", "Prova singola");
                QTest::mouseClick(w, Qt::LeftButton, Qt::NoModifier,
                                  QPoint(w->width()-50, w->height()-34));
                QTRY_COMPARE(history->property("count").toInt(), 3);
                input->setProperty("text", "Bozza diretta");
            } else {
                QCOMPARE(input->property("text").toString(), QString("Bozza diretta"));
            }
            QVERIFY(w->close());
        }
    }
};
QTEST_MAIN(UiTest)
#include "UiTest.moc"
