// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QXmppElement.h>
#include <optional>

class QXmppPresence;

struct RoomPoint {
    double latitude, longitude;
    qint64 time;
    static constexpr qint64 lifetime = 150000;
    bool valid(qint64 now) const;
    void attachTo(QXmppPresence &presence) const;
    static std::optional<RoomPoint> fromPresence(const QXmppPresence &presence, qint64 now);
    QXmppElement element() const;
    static std::optional<RoomPoint> parse(const QXmppElementList &extensions, qint64 now);
};
