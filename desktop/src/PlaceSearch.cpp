// SPDX-License-Identifier: GPL-3.0-only
#include "PlaceSearch.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>
#include <QUrl>

namespace {
constexpr int maxBytes = 256 * 1024;

QVariantList placesFrom(const QJsonArray &features)
{
    QVariantList places;
    for (const auto &feature : features) {
        const auto obj = feature.toObject();
        const auto geo = obj.value("geometry").toObject();
        const auto coords = geo.value("coordinates").toArray();
        if (geo.value("type") != "Point" || coords.size() < 2) continue;
        // Photon follows GeoJSON order. Qt Positioning takes latitude first.
        const double lon = coords.at(0).toDouble(999);
        const double lat = coords.at(1).toDouble(999);
        if (lon < -180 || lon > 180 || lat < -85.051129 || lat > 85.051129) continue;
        const auto props = obj.value("properties").toObject();
        const auto field = [&props](const char *key) {
            return props.value(QLatin1String(key)).toString().simplified().left(120);
        };
        const QString street = (field("street") + " " + field("housenumber")).trimmed();
        QStringList parts{field("name"), street, field("city"), field("county"),
                          field("state"), field("country")};
        parts.removeAll(QString());
        parts.removeDuplicates();
        if (parts.isEmpty()) continue;
        const int zoom = !field("housenumber").isEmpty() ? 18 : street.isEmpty() ? 15 : 17;
        places.append(QVariantMap{{"label", parts.join(", ")}, {"title", parts.first().left(36)},
                                  {"lat", lat}, {"lon", lon}, {"zoom", zoom}});
        if (places.size() == 5) break;
    }
    return places;
}
}

PlaceSearch::PlaceSearch(QNetworkAccessManager &manager, QObject *parent)
    : QObject(parent), network(manager) {}

PlaceSearch::~PlaceSearch() { cancel(); }

void PlaceSearch::cancel()
{
    auto reply = active.data();
    active.clear();
    if (reply) {
        reply->abort();
        reply->deleteLater();
    }
}

void PlaceSearch::search(const QString &query)
{
    if (active) return;
    const auto text = query.simplified();
    if (text.size() < 3 || text.size() > 160) {
        emit finished({}, "Inserisci da 3 a 160 caratteri.");
        return;
    }
    // Let Photon use local names. Its public server rejects lang=it.
    const QUrl url = QUrl::fromEncoded("https://photon.komoot.io/api/?limit=5&q="
                                      + QUrl::toPercentEncoding(text));
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", "Nivalis/0.1.0-alpha.2.1 (+https://github.com/KlodCripta/nivalis)");
    request.setRawHeader("Accept", "application/json, application/geo+json");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    auto reply = network.get(request);
    active = reply;
    reply->setReadBufferSize(maxBytes + 1);
    auto deadline = new QTimer(reply);
    deadline->setSingleShot(true);
    connect(deadline, &QTimer::timeout, this, [this, reply] {
        if (active != reply) return;
        cancel();
        emit finished({}, "Tempo scaduto. Riprova o scegli sulla mappa.");
    });
    deadline->start(12000);
    connect(reply, &QNetworkReply::readyRead, this, [this, reply] {
        if (active == reply && reply->bytesAvailable() > maxBytes) {
            cancel();
            emit finished({}, "Risposta troppo grande. Precisa la ricerca.");
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (active != reply) return;
        active.clear();
        const auto status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 400) {
            emit finished({}, "Photon ha rifiutato la richiesta (HTTP 400).");
            return;
        }
        if (status == 429) {
            emit finished({}, "Troppe richieste. Riprova più tardi.");
            return;
        }
        if (status != 200 || reply->error() != QNetworkReply::NoError) {
            emit finished({}, "Ricerca non disponibile. Riprova o scegli sulla mappa.");
            return;
        }
        const auto data = reply->read(maxBytes + 1);
        const auto features = QJsonDocument::fromJson(data).object().value("features");
        if (data.size() > maxBytes || !features.isArray()) {
            emit finished({}, "Risposta non valida. Riprova più tardi.");
            return;
        }
        const auto places = placesFrom(features.toArray());
        emit finished(places, places.isEmpty() ? QStringLiteral("Nessun risultato. Prova con il comune e la via.") : QString());
    });
}
