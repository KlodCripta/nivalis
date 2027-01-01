// SPDX-License-Identifier: GPL-3.0-only
#include "ChatSession.h"
#include <QDomDocument>
#include <QXmlStreamWriter>
#include <QXmppPresence.h>
#include "LocalStore.h"
#include <QDateTime>
#include <QLocale>
#include <QTemporaryDir>
#include <QQuickWindow>
#include <QQuickItem>
#include <QQmlApplicationEngine>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>

#include "PlaceSearch.h"
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QUrlQuery>
#include <QTimer>
#include <QGeoCoordinate>
#include <cstring>

class OfflineReply final : public QNetworkReply
{
public:
    OfflineReply(const QNetworkRequest &request, const QByteArray &data, int status, QObject *parent)
        : QNetworkReply(parent), payload(data)
    {
        setRequest(request);
        setUrl(request.url());
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, status);
        open(QIODevice::ReadOnly);
        QTimer::singleShot(0, this, [this] {
            setFinished(true);
            emit readyRead();
            emit finished();
        });
    }
    void abort() override { setFinished(true); }
    qint64 bytesAvailable() const override
    {
        return payload.size() + QNetworkReply::bytesAvailable();
    }
protected:
    qint64 readData(char *data, qint64 size) override
    {
        if (payload.isEmpty()) return -1;
        const auto count = qMin<qint64>(size, payload.size());
        std::memcpy(data, payload.constData(), count);
        payload.remove(0, count);
        return count;
    }
private:
    QByteArray payload;
};

class OfflineNetwork final : public QNetworkAccessManager
{
public:
    QList<QUrl> requests;
    int status = 200;
    QByteArray response = R"({"features":[
        {"geometry":{"type":"Point","coordinates":[222,98]},"properties":{"name":"Invalid"}},
        {"geometry":{"type":"Point","coordinates":[12.23,44.72]},
         "properties":{"name":"Piazza di prova","city":"Comune di prova"}}]})";
protected:
    QNetworkReply *createRequest(Operation, const QNetworkRequest &request, QIODevice *) override
    {
        requests.append(request.url());
        return new OfflineReply(request, response, status, this);
    }
};

class TestNetwork : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap profile MEMBER profile NOTIFY changed)
public:
    QVariantMap profile;
    void select(const QString &key)
    {
        profile = {{"key", key}, {"name", QStringLiteral("Profilo di prova")}};
        emit changed();
    }
signals:
    void changed();
};

class UiTest : public QObject
{
    Q_OBJECT
private slots:
    void roomPresenceRoundTrip()
    {
        constexpr qint64 now = 1800000000000;
        const RoomPoint point{45.47, 9.18, now};
        QXmppPresence outgoing;
        QVERIFY(!RoomPoint::fromPresence(outgoing, now));
        point.attachTo(outgoing);
        QByteArray xml;
        QXmlStreamWriter writer(&xml);
        outgoing.toXml(&writer);
        QVERIFY(!writer.hasError());
        QDomDocument doc;
        QVERIFY(doc.setContent(xml, QDomDocument::ParseOption::UseNamespaceProcessing));
        QCOMPARE(doc.elementsByTagNameNS("urn:nivalis:room-point:1", "point").count(), 1);
        QXmppPresence incoming;
        incoming.parse(doc.documentElement());
        const auto decoded = RoomPoint::fromPresence(incoming, now);
        QVERIFY(decoded.has_value());
        QCOMPARE(decoded->latitude, point.latitude);
        QCOMPARE(decoded->longitude, point.longitude);
        QCOMPARE(decoded->time, now);
        QVERIFY(!RoomPoint::fromPresence(incoming, now + RoomPoint::lifetime));
    }

    void roomPoints()
    {
        constexpr qint64 now = 1800000000000;
        const RoomPoint point{45.47, 9.18, now};
        const auto e = point.element();
        auto fields = e.attributeNames();
        fields.sort();
        QCOMPARE(fields, QStringList({"lat", "lon", "ms", "xmlns"}));
        const auto decoded = RoomPoint::parse({e}, now);
        QVERIFY(decoded.has_value());
        QCOMPARE(decoded->latitude, point.latitude);
        QCOMPARE(decoded->longitude, point.longitude);
        QCOMPARE(decoded->time, now);
        QVERIFY(!RoomPoint::parse({}, now));
        QVERIFY(!RoomPoint::parse({e, e}, now));
        QVERIFY(!RoomPoint::parse({e}, now + RoomPoint::lifetime));
        QVERIFY(!RoomPoint::parse({e}, now - 31000));
        for (const auto &bad : {"abc", "nan", "inf", "91", "-180"}) {
            auto invalid = point.element();
            invalid.setAttribute("lat", bad);
            QVERIFY(!RoomPoint::parse({invalid}, now));
        }
        auto invalid = point.element();
        invalid.setAttribute("lon", "181");
        QVERIFY(!RoomPoint::parse({invalid}, now));
        invalid = point.element();
        invalid.setAttribute("xmlns", "urn:other");
        QVERIFY(!RoomPoint::parse({invalid}, now));
    }

    void markerOverlap()
    {
        LocalStore store;
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QVERIFY(store.open(":memory:", directory.filePath("device.ini")));
        QVERIFY(store.saveDeviceName("Computer di prova"));
        const QStringList people{"Io", "Irene", "Elia", "Marta"};
        QQmlApplicationEngine engine;
        engine.setInitialProperties({{"people",people},{"testMode",true},
                                     {"store",QVariant::fromValue(&store)}});
        engine.load(QUrl("qrc:/ui/Main.qml"));
        QCOMPARE(engine.rootObjects().size(), 1);
        auto w = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(w);
        w->resize(510, 560);
        auto map = w->findChild<QQuickItem *>("map");
        QVERIFY(map);
        QTRY_VERIFY(map->property("mapReady").toBool());
        const auto center = map->property("center").value<QGeoCoordinate>();
        QVERIFY(w->setProperty("pcPoint", QVariant::fromValue(center)));
        QList<QQuickItem *> pins, cards;
        for (const auto &name : people) {
            auto pin = w->findChild<QQuickItem *>("pin-" + name);
            QVERIFY(pin);
            if (!pins.isEmpty()) QVERIFY(pin->setProperty("sample", QVariant::fromValue(center)));
            auto card = pin->property("sourceItem").value<QQuickItem *>();
            QVERIFY(card);
            pins << pin;
            cards << card;
        }
        auto box = [&](int i) {
            return cards[i]->mapRectToItem(map, cards[i]->boundingRect());
        };
        auto separated = [&]() {
            for (int i = 0; i < cards.size(); ++i) {
                if (!map->boundingRect().contains(box(i))) return false;
                for (int j = 0; j < i; ++j)
                    if (box(i).intersects(box(j))) return false;
            }
            return true;
        };
        QTRY_VERIFY(separated());
        for (auto pin : pins) QCOMPARE(pin->property("coordinate").value<QGeoCoordinate>(), center);
        // Remove the local point, then separate two contacts by zooming in.
        QVERIFY(w->setProperty("pcPoint", QVariant::fromValue(nullptr)));
        pins[3]->setProperty("sample", QVariant::fromValue(QGeoCoordinate(10, 10)));
        auto nearby = center;
        nearby.setLongitude(center.longitude() + 0.0005);
        pins[2]->setProperty("sample", QVariant::fromValue(nearby));
        QTRY_VERIFY(!box(1).intersects(box(2)));
        QTRY_VERIFY(pins[1]->property("anchorPoint").toPointF().y() != 21);
        map->setProperty("zoomLevel", 19.);
        QTRY_COMPARE(pins[1]->property("anchorPoint").toPointF().y(), 21.);
        QTRY_COMPARE(pins[2]->property("anchorPoint").toPointF().y(), 21.);
        map->setProperty("zoomLevel", 14.);
        QTRY_VERIFY(pins[1]->property("anchorPoint").toPointF().y() != 21);
        pins[2]->setProperty("sample", QVariant::fromValue(QGeoCoordinate(10, 11)));
        QTRY_COMPARE(pins[1]->property("anchorPoint").toPointF().y(), 21.);
    }

    void searchFailures()
    {
        OfflineNetwork http;
        PlaceSearch search(http);
        QSignalSpy finished(&search, &PlaceSearch::finished);
        search.search("  ");
        QCOMPARE(http.requests.size(), 0);
        QCOMPARE(finished.size(), 1);
        finished.clear();
        search.search("Cancelled");
        search.cancel();
        http.response = R"({"features":[]})";
        search.search("No results");
        QTRY_COMPARE(finished.size(), 1);
        QVERIFY(finished.first().first().toList().isEmpty());
        QVERIFY(!finished.takeFirst().last().toString().isEmpty());
        http.status = 400;
        http.response = R"({"lang":[{"message":"Language is not supported."}]})";
        search.search("Bad request");
        QTRY_COMPARE(finished.size(), 1);
        QVERIFY(finished.takeFirst().last().toString().contains("HTTP 400"));
        http.status = 200;
        http.response = "not json";
        search.search("Malformed");
        QTRY_COMPARE(finished.size(), 1);
        QVERIFY(!finished.takeFirst().last().toString().isEmpty());
    }

    void networkPlaces()
    {
        const QString home = "ace774ac-6c8c-4950-97cd-824c9998eac2";
        const QString travel = "11b9f1f3-9142-4e1b-8e15-85d6439ba605";
        TestNetwork network;
        network.select(home);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        LocalStore store;
        QVERIFY(store.open(":memory:", dir.filePath("device.ini")));
        OfflineNetwork http;
        PlaceSearch search(http);
        QQmlApplicationEngine engine;
        const QStringList people{"Io", "Irene", "Elia", "Marta"};
        engine.setInitialProperties({{"people",people},{"testMode",true},
                                     {"placeSearch",QVariant::fromValue(&search)},
                                     {"network",QVariant::fromValue(&network)},
                                     {"store",QVariant::fromValue(&store)}});
        engine.load(QUrl("qrc:/ui/Main.qml"));
        QCOMPARE(engine.rootObjects().size(), 1);
        auto w = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(w);
        w->resize(510,470);
        w->requestActivate();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        auto dialog = w->findChild<QObject *>("positionDialog");
        QVERIFY(dialog);
        const auto press = [w, dialog](const char *name) {
            auto item = w->findChild<QQuickItem *>(name);
            QVERIFY2(item, name);
            QTRY_VERIFY2(item->window() == w && item->isVisible() && item->isEnabled(), name);
            if (dialog->property("visible").toBool())
                QTRY_VERIFY2(dialog->property("opened").toBool(), name);

            // The rename button is in a Row inside a Column inside a centered
            // popup. Wait for the whole window to lay out, including the overlay.
            QSignalSpy frame(w, &QQuickWindow::afterAnimating);
            w->update();
            QVERIFY2(frame.wait(2000), name);
            const auto center = [item] {
                return item->mapToScene(item->boundingRect().center()).toPoint();
            };
            const auto click = center();
            w->update();
            QVERIFY2(frame.wait(2000), name);
            QCOMPARE(center(), click);
            QVERIFY2(item->isVisible() && item->isEnabled(), name);
            QVERIFY2(QRect(0,0,w->width(),w->height()).contains(click), name);
            QTest::mouseClick(w, Qt::LeftButton, Qt::NoModifier, click);
        };
        auto label = w->findChild<QQuickItem *>("placeName");
        auto street = w->findChild<QQuickItem *>("placeAddress");
        QVERIFY(label && street);
        QTRY_VERIFY(dialog->property("visible").toBool());
        press("pickPoint");
        QTRY_VERIFY(w->property("picking").toBool());
        press("pickCenter");
        QTRY_VERIFY(label->isVisible());
        QCOMPARE(label->property("text").toString(), "Casa");
        street->setProperty("text", "Piazza di prova");
        press("savePoint");
        QTRY_COMPARE(store.place(home).value("label").toString(), "Casa");
        QCOMPARE(store.place(home).value("address").toString(), "Piazza di prova");
        const auto homeBefore = store.place(home);
        QVERIFY(!store.automaticName().isEmpty());
        QCOMPARE(w->property("pcCaption").toString(), store.automaticName());
        auto field = w->findChild<QQuickItem *>("deviceNameField");
        QVERIFY(field);
        press("positionButton");
        QTRY_VERIFY(dialog->property("opened").toBool());
        press("renameDevice");
        QTRY_VERIFY2(dialog->property("renaming").toBool(), "Rinomina PC did not enter edit mode");
        QTRY_VERIFY(field->isVisible());
        field->setProperty("text", "Zenbook");
        press("saveDevice");
        QTRY_COMPARE(store.deviceName(), "Zenbook");
        QTRY_COMPARE(w->property("pcCaption").toString(), "Zenbook");
        QCOMPARE(store.place(home), homeBefore);
        press("positionButton");
        QTRY_VERIFY(dialog->property("opened").toBool());
        press("renameDevice");
        QTRY_VERIFY2(dialog->property("renaming").toBool(), "Rinomina PC did not enter edit mode");
        QTRY_COMPARE(field->property("text").toString(), "Zenbook");
        field->setProperty("text", "Annullato");
        QTest::keyClick(w, Qt::Key_Escape);
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QCOMPARE(store.deviceName(), "Zenbook");
        // A search previews the place. Only the user's confirmation moves the pin.
        press("positionButton");
        press("startSearch");
        auto query = w->findChild<QQuickItem *>("addressQuery");
        auto matches = w->findChild<QQuickItem *>("addressResults");
        auto map = w->findChild<QQuickItem *>("map");
        QVERIFY(query && matches && map);
        QTRY_VERIFY(query->isVisible());
        QVERIFY(query->property("text").toString().isEmpty());
        const auto before = w->property("pcPoint").value<QGeoCoordinate>();
        QVERIFY(before.isValid());
        const QString words = "Piazza A & B + 1, Città";
        query->setProperty("text", words);
        QCOMPARE(http.requests.size(), 0);
        press("submitSearch");
        QTRY_COMPARE(matches->property("count").toInt(), 1);
        QCOMPARE(http.requests.size(), 1);
        const auto url = http.requests.first();
        QCOMPARE(url.scheme(), "https");
        QCOMPARE(url.host(), "photon.komoot.io");
        const QUrlQuery parameters(url);
        QCOMPARE(parameters.queryItemValue("q", QUrl::FullyDecoded), words);
        QCOMPARE(parameters.queryItemValue("limit"), "5");
        QVERIFY(!parameters.hasQueryItem("lang"));
        QCOMPARE(parameters.queryItems().size(), 2);
        QTRY_VERIFY(matches->isVisible());
        // Wait for the centered dialog to reflow around the result list.
        press("addressResults");
        QTRY_VERIFY(w->property("picking").toBool());
        const QGeoCoordinate selected(44.72, 12.23);
        QTRY_VERIFY(map->property("center").value<QGeoCoordinate>().distanceTo(selected) < 1);
        QCOMPARE(w->property("pcPoint").value<QGeoCoordinate>(), before);
        press("pickCenter");
        QTRY_COMPARE(label->property("text").toString(), "Piazza di prova");
        QVERIFY(street->property("text").toString().isEmpty());
        press("useOnce");
        QTRY_VERIFY(w->property("pcPoint").value<QGeoCoordinate>().distanceTo(selected) < 1);
        QCOMPARE(store.place(home), homeBefore);
        press("positionButton");
        press("startSearch");
        query->setProperty("text", "Altra località");
        press("closePosition");
        QCOMPARE(http.requests.size(), 1);
        QTRY_VERIFY(!query->isVisible());
        press("closePosition");
        QTRY_VERIFY(!dialog->property("visible").toBool());
        // The old Wi-Fi disconnects before the hotspot becomes usable.
        network.select("");
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QCOMPARE(w->property("pointInfo").toString(), "");
        QVERIFY(!w->property("pcPoint").isValid() || w->property("pcPoint").isNull());
        network.select(travel);
        QTRY_VERIFY(dialog->property("opened").toBool());
        QCOMPARE(dialog->property("editingKey").toString(), travel);
        QCOMPARE(w->property("pointInfo").toString(), "");
        press("pickPoint");
        press("pickCenter");
        QTRY_VERIFY(label->isVisible());
        QVERIFY(label->property("text").toString().isEmpty());
        label->setProperty("text", "Vacanze");
        press("useOnce");
        QTRY_VERIFY(w->property("pointInfo").toString().startsWith("Vacanze"));
        QVERIFY(store.place(travel).isEmpty());
        network.select(travel);
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(w->property("pointInfo").toString().startsWith("Vacanze"));
        network.select(home);
        QTRY_COMPARE(w->property("pointInfo").toString(), "Casa · Wi-Fi");
        QVERIFY(!dialog->property("visible").toBool());
        press("positionButton");
        press("forgetNetwork");
        press("forgetNetwork");
        QTRY_VERIFY(!store.hasPlaces());
        QCOMPARE(w->property("pcCaption").toString(), "Zenbook");
        press("positionButton");
        QTRY_VERIFY(dialog->property("opened").toBool());
        press("renameDevice");
        QTRY_VERIFY2(dialog->property("renaming").toBool(), "Rinomina PC did not enter edit mode");
        field->setProperty("text", "");
        press("saveDevice");
        QTRY_COMPARE(w->property("pcCaption").toString(), store.automaticName());
        network.select("");
        press("positionButton");
        press("pickPoint");
        press("pickCenter");
        QTRY_VERIFY(label->isVisible());
        QVERIFY(!street->isVisible());
        press("useOnce");
        QTRY_VERIFY(w->property("pointInfo").toString().startsWith("Manuale"));
        QVERIFY(store.messages(0).isEmpty());
        QVERIFY(w->close());
    }
    void contextMenus()
    {
        LocalStore store;
        QVERIFY(store.open(":memory:"));
        QQmlApplicationEngine engine;
        const QStringList people{"Io", "Irene", "Elia", "Marta"};
        engine.setInitialProperties({{"people",people},{"testMode",true},
                                     {"store",QVariant::fromValue(&store)}});
        engine.load(QUrl("qrc:/ui/Main.qml"));
        QCOMPARE(engine.rootObjects().size(), 1);
        auto w = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(w);
        w->requestActivate();
        QTRY_VERIFY(w->isVisible());
        auto input = w->findChild<QQuickItem *>("input");
        auto map = w->findChild<QQuickItem *>("map");
        QVERIFY(input && map);
        const auto openMenu = [w](QQuickItem *item, const char *name) {
            auto menu = w->findChild<QObject *>(name);
            QVERIFY(menu);
            const auto click = item->mapToScene(QPointF(15, 14)).toPoint();
            QTest::mouseClick(w, Qt::RightButton, Qt::NoModifier, click);
            QTRY_VERIFY(menu->property("visible").toBool());
            QTest::keyClick(w, Qt::Key_Escape);
            QTRY_VERIFY(!menu->property("visible").toBool());
        };
        input->setProperty("text", "Prova");
        openMenu(input, "draftMenu");
        QCOMPARE(input->property("text").toString(), QString("Prova"));
        openMenu(map, "mapMenu");
        QVERIFY(store.messages(0).isEmpty());
        QVERIFY(w->close());
    }
    void disconnectedProfile()
    {
        LocalStore store;
        QVERIFY(store.open(":memory:"));
        const QStringList people{"test1", "test2", "test3", "test4"};
        ChatSession session(store, people, "example.invalid", "127.0.0.1");
        QQmlApplicationEngine engine;
        engine.setInitialProperties({{"people",people},{"testMode",true},
                                     {"store",QVariant::fromValue(&store)},
                                     {"session",QVariant::fromValue(&session)}});
        engine.load(QUrl("qrc:/ui/Main.qml"));
        QCOMPARE(engine.rootObjects().size(), 1);
        auto w = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(w);
        auto history = w->findChild<QQuickItem *>("history");
        auto input = w->findChild<QQuickItem *>("input");
        auto password = w->findChild<QQuickItem *>("passwordInput");
        QVERIFY(history && input && password && password->isVisible());
        QCOMPARE(w->property("chat").toInt(), 0);
        QCOMPARE(history->property("count").toInt(), 0);
        QVERIFY(!session.inFamily());
        QVERIFY(!session.sharePoint(45.47, 9.18));
        QVERIFY(!session.sharing());
        QVERIFY(session.points().isEmpty());
        auto share = w->findChild<QQuickItem *>("shareButton");
        QVERIFY(share && !share->isVisible());
        QVERIFY(!w->property("canSend").toBool());
        QVERIFY(!session.submit(0, "Offline"));
        input->forceActiveFocus();
        input->setProperty("text", "Gruppo offline");
        QTest::keyClick(w, Qt::Key_Return);
        QVERIFY(store.messages(0).isEmpty());
        auto map = w->findChild<QQuickItem *>("map");
        QVERIFY(map);
        QTest::mouseClick(w, Qt::LeftButton, Qt::NoModifier,
                          QPoint(w->width() * 3 / 8, qRound(map->y() + map->height()) + 50));
        QTRY_COMPARE(w->property("chat").toInt(), 1);
        QCOMPARE(store.draft(0), QString("Gruppo offline"));
        QVERIFY(input->property("text").toString().isEmpty());
        QVERIFY(!session.submit(1,"Offline"));
        input->forceActiveFocus();
        input->setProperty("text", "Solo bozza");
        QTest::keyClick(w, Qt::Key_Return);
        QVERIFY(store.messages(1).isEmpty());
        QVERIFY(w->close());
        QCOMPARE(store.draft(1), QString("Solo bozza"));
    }
    void datesAndReceipts()
    {
        LocalStore store;
        QVERIFY(store.open(":memory:"));
        const QStringList people{"test1", "test2", "test3", "test4"};
        ChatSession session(store, people, "example.invalid", "127.0.0.1");
        const auto day = QDate::currentDate();
        const auto earlier = QDateTime(day.addDays(-1), QTime(23, 58)).toMSecsSinceEpoch();
        const auto later = QDateTime(day, QTime(0, 1)).toMSecsSinceEpoch();
        QVERIFY(store.write(1, "Ieri sera", 1, "a", "", earlier).contains("body"));
        QVERIFY(store.write(1, "Stamattina", 0, "b", "Ricevuto dal server", later).contains("body"));
        QVERIFY(store.write(1, "Ancora oggi", 1, "c", "", later + 1000).contains("body"));
        QQmlApplicationEngine engine;
        engine.setInitialProperties({{"people",people},{"testMode",true},
                                     {"store",QVariant::fromValue(&store)},
                                     {"session",QVariant::fromValue(&session)}});
        engine.load(QUrl("qrc:/ui/Main.qml"));
        QCOMPARE(engine.rootObjects().size(), 1);
        auto w = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(w);
        w->resize(760, 1160);
        auto history = w->findChild<QQuickItem *>("history");
        QVERIFY(history);
        QVERIFY(QMetaObject::invokeMethod(w, "openChat", Q_ARG(QVariant, QVariant(1))));
        const auto labels = [history](const QString &name) {
            QStringList result;
            auto list = history->childItems();
            while (!list.isEmpty()) {
                auto item = list.takeFirst();
                if (item->isVisible() && item->objectName() == name)
                    result.append(item->property("text").toString());
                list.append(item->childItems());
            }
            return result;
        };
        QTRY_COMPARE(labels("dateSeparator").size(), 2);
        QVERIFY(labels("dateSeparator").contains("Ieri"));
        QVERIFY(labels("dateSeparator").contains("Oggi"));
        QTRY_COMPARE(labels("deliveryMark"), QStringList{"✓"});
        session.progress(1, "b", "Consegnato");
        QTRY_COMPARE(labels("deliveryMark"), QStringList{"✓✓"});
        w->setProperty("today", day.addDays(1).toString(Qt::ISODate));
        const auto full = QLocale("it_IT").toString(day.addDays(-1), "d MMMM yyyy");
        QTRY_VERIFY(labels("dateSeparator").contains(full));
        QVERIFY(labels("dateSeparator").contains("Ieri"));
        QVERIFY(w->close());
    }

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
