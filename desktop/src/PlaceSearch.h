// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QObject>
#include <QPointer>
#include <QVariantList>

class QNetworkAccessManager;
class QNetworkReply;

class PlaceSearch final : public QObject
{
    Q_OBJECT
public:
    explicit PlaceSearch(QNetworkAccessManager &manager, QObject *parent = nullptr);
    ~PlaceSearch() override;
    Q_INVOKABLE void search(const QString &query);
    Q_INVOKABLE void cancel();

signals:
    void finished(const QVariantList &places, const QString &error);

private:
    QNetworkAccessManager &network;
    QPointer<QNetworkReply> active;
};
