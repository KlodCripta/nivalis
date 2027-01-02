// SPDX-License-Identifier: GPL-3.0-only
#include "ChatSession.h"
#include "Desktop.h"
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QPushButton>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QQuickItem>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QtTest/QTest>

class AlphaTest : public QObject
{
    Q_OBJECT
private slots:
    void profiles()
    {
        QTemporaryDir tmp;
        QSettings cfg(tmp.filePath("accounts.ini"),QSettings::IniFormat);
        Profile a{"alex","xmpp.example.org","",{"alex","kim","sam","nick","rob","eva"}};
        QVERIFY(a.save(cfg));
        QCOMPARE(Profile::read(cfg,a.jid()).people,a.people);
        a.people.append("alex");
        QVERIFY(!a.valid());
        a.people.removeLast();
        a.host = "not an IP";
        QVERIFY(!a.valid());
        a.host = "127.0.0.1";
        a.domain = "a..b";
        QVERIFY(!a.valid());
        a.domain = "example.org";
        a.people.append("foo@elsewhere.org");
        QVERIFY(!a.valid());
        Profile next;
        QTimer::singleShot(20, [] {
            auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!d) return;
            auto entries = d->findChildren<QLineEdit *>();
            if (entries.size()!=4) { d->reject(); return; }
            entries[0]->setText("Sara");
            entries[1]->setText("EXAMPLE.ORG");
            entries[3]->setText("Marco, teo; Rita");
            d->findChild<QDialogButtonBox *>()->buttons().first()->click();
        });
        QVERIFY(Profile::choose(cfg,next,false,false));
        QCOMPARE(next.jid(),"sara@example.org");
        QCOMPARE(next.people,QStringList({"sara","marco","teo","rita"}));
        QCOMPARE(cfg.value("accounts").toStringList().size(),2);
    }

    void preferencesAndContacts()
    {
        QTemporaryDir tmp;
        qputenv("XDG_CONFIG_HOME",tmp.path().toUtf8());
        QFile file(tmp.filePath("accounts.ini"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("[General]\nenglish=false\n");
        file.close();
        QSettings cfg(file.fileName(),QSettings::IniFormat);
        Profile p{"alex","xmpp.example.org","",{"alex","kim","sam","nick","rob","eva"}};
        LocalStore store;
        QVERIFY(store.open(":memory:"));
        QVERIFY(store.bindContacts(p.people));
        QVERIFY(store.write(5,"Hello",5,"id","",200).contains("body"));
        ChatSession chat(store,p.people,p.domain,p.host);
        const auto path = tmp.filePath("settings.ini");
        Desktop desktop(cfg,path,p,&chat);
        QQmlApplicationEngine engine;
        engine.setInitialProperties({{"people",p.people},{"testMode",true},
            {"store",QVariant::fromValue(&store)},{"session",QVariant::fromValue(&chat)},
            {"desktop",QVariant::fromValue(&desktop)}});
        engine.load(QUrl("qrc:/ui/Main.qml"));
        QCOMPARE(engine.rootObjects().size(),1);
        auto w = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(w);
        desktop.attach(w);
        QCOMPARE(w->findChild<QQuickItem *>("positionButton")->property("label").toString(),"Posizione PC");
        QCOMPARE(desktop.options()["english"].metaType().id(),int(QMetaType::Bool));
        w->resize(510,600);
        w->requestActivate();
        QTRY_VERIFY(w->isActive());
        QVERIFY(w->findChild<QQuickItem *>("pin-eva"));
        auto gear = w->findChild<QQuickItem *>("settingsButton");
        QVERIFY(gear && gear->isVisible());
        QCOMPARE(store.unread(5),1);
        QVERIFY(!desktop.hideToTray());
        auto credit = w->findChild<QQuickItem *>("mapAttribution");
        QVERIFY(credit && credit->isVisible());
        const auto center = credit->mapToScene(credit->boundingRect().center()).toPoint();
        auto linkColor = [credit] { return credit->property("color").value<QColor>(); };
        QTest::mouseMove(w,QPoint(16,16));
        QTRY_COMPARE(linkColor(),QColor("#c9e6ff"));
        QTest::mouseMove(w,center);
        QTRY_COMPARE(linkColor(),QColor("#71d9ff"));
        QTest::mousePress(w,Qt::LeftButton,Qt::NoModifier,center);
        QTRY_COMPARE(linkColor(),QColor("#ffcb78"));
        // Release outside the link so the test never opens a browser.
        QTest::mouseMove(w,QPoint(16,16));
        QTest::mouseRelease(w,Qt::LeftButton,Qt::NoModifier,QPoint(16,16));
        QTRY_COMPARE(linkColor(),QColor("#c9e6ff"));
        QList<QColor> preview;
        QTimer::singleShot(30,[&]{
            auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!d) return;
            for (auto list : d->findChildren<QComboBox *>()) {
                if (list->findText("Frozen Forest") < 0) continue;
                list->setCurrentText("Nordic");
                preview << w->color();
                list->setCurrentText("Frozen Forest");
                preview << w->color();
            }
            d->reject();
        });
        desktop.settings();
        QCOMPARE(preview,QList<QColor>({QColor("#07111d"),QColor("#0b1740")}));
        QCOMPARE(w->color(),QColor("#0f192a"));
        QCOMPARE(desktop.options()["theme"].toString(),"Midnight");
        w->requestActivate();
        QTRY_VERIFY(w->isActive());
        int pageCount = 0;
        QTimer::singleShot(50,[&]{
            auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!d) return;
            auto pages = d->findChild<QTabWidget *>();
            if (!pages) { d->reject(); return; }
            pageCount = pages->count();
            for (auto list : d->findChildren<QComboBox *>()) {
                if (list->findText("Snow")>=0) list->setCurrentText("Snow");
                if (list->findText("English")>=0) list->setCurrentText("English");
            }
            d->accept();
        });
        QTest::mouseClick(w,Qt::LeftButton,Qt::NoModifier,gear->mapToScene(gear->boundingRect().center()).toPoint());
        QCOMPARE(pageCount,6);
        QCOMPARE(w->property("theme").toString(),"Snow");
        QCOMPARE(w->color(),QColor("#f5faff"));
        QCOMPARE(w->findChild<QQuickItem *>("positionButton")->property("label").toString(),"PC location");
        Desktop reopened(cfg,path,p,&chat);
        QCOMPARE(reopened.options()["theme"].toString(),"Snow");
        w->requestActivate();
        QTRY_VERIFY(w->isActive());
        QTest::keyClick(w,Qt::Key_Tab,Qt::ControlModifier|Qt::ShiftModifier);
        QTRY_COMPARE(w->property("chat").toInt(),5);
        QCOMPARE(store.unread(5),0);
        QCOMPARE(w->findChild<QQuickItem *>("history")->property("count").toInt(),1);
        w->findChild<QQuickItem *>("input")->setProperty("text","Draft");
        // Hiding the window alone must never pass an explicit quit test.
        const bool previous = qApp->quitOnLastWindowClosed();
        qApp->setQuitOnLastWindowClosed(false);
        QTimer deadline;
        deadline.setSingleShot(true);
        connect(&deadline,&QTimer::timeout,[]{ QCoreApplication::exit(1); });
        deadline.start(2500);
        QTimer::singleShot(0,w,[w]{
            QTest::keyClick(w,Qt::Key_Q,Qt::ControlModifier);
        });
        const int result = QApplication::exec();
        qApp->setQuitOnLastWindowClosed(previous);
        QCOMPARE(result,0);
        QVERIFY(deadline.isActive());
        QVERIFY(!w->isVisible());
        QCOMPARE(store.draft(5),QString("Draft"));
    }
};
QTEST_MAIN(AlphaTest)
#include "AlphaTest.moc"
