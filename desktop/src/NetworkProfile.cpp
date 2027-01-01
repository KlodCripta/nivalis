// SPDX-License-Identifier: GPL-3.0-only
#include "NetworkProfile.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QUuid>

namespace {
const QString nm = QStringLiteral("org.freedesktop.NetworkManager");
const QString root = QStringLiteral("/org/freedesktop/NetworkManager");
const QString props = QStringLiteral("org.freedesktop.DBus.Properties");

QDBusMessage query(const QString &path, const QString &method)
{
    auto msg = QDBusMessage::createMethodCall(nm, path, props, method);
    msg.setAutoStartService(false);
    return msg;
}
}

NetworkProfile::NetworkProfile(QObject *parent) : QObject(parent)
{
    auto bus = QDBusConnection::systemBus();
    settle.setSingleShot(true);
    settle.setInterval(1200);
    connect(&settle, &QTimer::timeout, this, &NetworkProfile::refresh);
    auto watcher = new QDBusServiceWatcher(nm, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, &NetworkProfile::connectionChanged);
    // PrimaryConnection may already point at the new Wi-Fi connection while
    // it is still activating. Its state can then change without a new path.
    bus.connect(nm, QString(), nm + ".Connection.Active", "StateChanged",
                this, SLOT(connectionChanged()));
    bus.connect(nm, QString(), props, "PropertiesChanged", this,
                SLOT(propertiesChanged(QString,QVariantMap,QStringList)));
    QTimer::singleShot(0, this, &NetworkProfile::connectionChanged);
}

void NetworkProfile::connectionChanged()
{
    // One trailing read per burst of changes, never continuous polling.
    settle.start();
    refresh();
}

void NetworkProfile::propertiesChanged(const QString &interface, const QVariantMap &values,
                                       const QStringList &invalid)
{
    const auto changedKey = [&](const QString &key) {
        return values.contains(key) || invalid.contains(key);
    };
    if ((interface == nm && (changedKey("PrimaryConnection") || changedKey("ActiveConnections")
                             || changedKey("ActivatingConnection") || changedKey("State")))
        || (interface == nm + ".Connection.Active" && changedKey("State")))
        connectionChanged();
}

void NetworkProfile::refresh()
{
    // Do not block the UI or start a network manager. Obsolete replies are ignored.
    const auto generation = ++revision;
    if (!QDBusConnection::systemBus().isConnected()) return publish();
    auto msg = query(root, "Get");
    msg << nm << QStringLiteral("PrimaryConnection");
    auto first = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(msg, 2000), this);
    connect(first, &QDBusPendingCallWatcher::finished, this, [this, generation, first] {
        QDBusPendingReply<QDBusVariant> reply = *first;
        first->deleteLater();
        if (generation != revision) return;
        if (reply.isError()) return publish();
        const auto path = reply.value().variant().value<QDBusObjectPath>().path();
        if (!path.startsWith(root + "/ActiveConnection/")) return publish();
        auto details = query(path, "GetAll");
        details << nm + ".Connection.Active";
        auto next = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(details, 2000), this);
        connect(next, &QDBusPendingCallWatcher::finished, this, [this, generation, next] {
            QDBusPendingReply<QVariantMap> info = *next;
            next->deleteLater();
            if (generation != revision) return;
            if (info.isError()) return publish();
            const auto v = info.value();
            const QUuid id(v.value("Uuid").toString());
            // A wired profile can be reused on unrelated networks.
            if (id.isNull() || v.value("Type").toString() != "802-11-wireless"
                || v.value("Vpn").toBool() || v.value("State").toUInt() != 2) return publish();
            publish(id.toString(QUuid::WithoutBraces), v.value("Id").toString());
        });
    });
}

void NetworkProfile::publish(const QString &key, const QString &name)
{
    const QVariantMap value{{"key", key}, {"name", name}};
    if (current == value) return;
    current = value;
    emit changed();
}
