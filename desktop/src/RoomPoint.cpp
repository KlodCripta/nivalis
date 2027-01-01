// SPDX-License-Identifier: GPL-3.0-only
#include "RoomPoint.h"
#include <QDomElement>
#include <cmath>
#include <utility>
#include <QXmppPresence.h>
#if QXMPP_VERSION >= QT_VERSION_CHECK(1, 16, 0)
#include <QXmppXmlElement.h>
#endif

namespace {
const auto pointNs = QStringLiteral("urn:nivalis:room-point:1");
}

bool RoomPoint::valid(qint64 now) const
{
    return std::isfinite(latitude) && std::abs(latitude) <= 85.051128
        && std::isfinite(longitude) && std::abs(longitude) <= 180
        && time > now - lifetime && time <= now + 30000;
}

QXmppElement RoomPoint::element() const
{
    QXmppElement e;
    e.setTagName("point");
    e.setAttribute("xmlns", pointNs);
    e.setAttribute("lat", QString::number(latitude, 'f', 6));
    e.setAttribute("lon", QString::number(longitude, 'f', 6));
    e.setAttribute("ms", QString::number(time));
    return e;
}

std::optional<RoomPoint> RoomPoint::parse(const QXmppElementList &extensions, qint64 now)
{
    std::optional<RoomPoint> result;
    for (const auto &e : extensions) {
        if (e.tagName() != "point" || (e.attribute("xmlns") != pointNs
            && e.sourceDomElement().namespaceURI() != pointNs)) continue;
        if (result) return {};
        bool latOk, lonOk, timeOk;
        RoomPoint point{e.attribute("lat").toDouble(&latOk), e.attribute("lon").toDouble(&lonOk),
                        e.attribute("ms").toLongLong(&timeOk)};
        if (!latOk || !lonOk || !timeOk || !point.valid(now)) return {};
        result = point;
    }
    return result;
}

void RoomPoint::attachTo(QXmppPresence &presence) const
{
#if QXMPP_VERSION >= QT_VERSION_CHECK(1, 16, 0)
    QXmpp::Xml::Element point(QStringLiteral("point"), pointNs);
    const auto fields = element();
    for (const auto &name : {QStringLiteral("lat"), QStringLiteral("lon"), QStringLiteral("ms")})
        point.setAttribute(name, fields.attribute(name));
    presence.extensions().add(std::move(point));
#else
    presence.setExtensions({element()});
#endif
}

std::optional<RoomPoint> RoomPoint::fromPresence(const QXmppPresence &presence, qint64 now)
{
#if QXMPP_VERSION >= QT_VERSION_CHECK(1, 16, 0)
    // Since 1.16, unknown presence extensions live in the typed XML container.
    QXmppElementList fields;
    for (const auto &e : presence.extensions().getAll<QXmpp::Xml::Element>()) {
        if (e.tag() != "point" || e.xmlns() != pointNs) continue;
        if (!fields.isEmpty()) return {};
        QXmppElement point;
        point.setTagName("point");
        point.setAttribute("xmlns", pointNs);
        for (const auto &name : {QStringLiteral("lat"), QStringLiteral("lon"), QStringLiteral("ms")}) {
            const auto value = e.attribute(name);
            if (!value) return {};
            point.setAttribute(name, *value);
        }
        fields.append(point);
    }
    return parse(fields, now);
#else
    return parse(presence.extensions(), now);
#endif
}
