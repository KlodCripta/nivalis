// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QObject>
#include <QTimer>
#include <QVariantMap>

class NetworkProfile final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap profile READ profile NOTIFY changed)
public:
    explicit NetworkProfile(QObject *parent = nullptr);
    QVariantMap profile() const { return current; }

signals:
    void changed();

private slots:
    void connectionChanged();
    void propertiesChanged(const QString &interface, const QVariantMap &values, const QStringList &invalid);

private:
    void refresh();
    void publish(const QString &key = {}, const QString &name = {});
    QTimer settle;
    QVariantMap current;
    quint64 revision = 0;
};
