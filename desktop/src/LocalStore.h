// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QObject>
#include <QSqlDatabase>
#include <QVariantList>

class LocalStore final : public QObject
{
    Q_OBJECT
public:
    explicit LocalStore(QObject *parent = nullptr);
    ~LocalStore() override;
    bool open(const QString &path);
    Q_INVOKABLE QVariantMap place(const QString &key);
    Q_INVOKABLE bool hasPlaces();
    Q_INVOKABLE bool savePlace(const QString &key, const QString &label, const QString &address,
                               double latitude, double longitude);
    Q_INVOKABLE bool forgetPlace(const QString &key);
    Q_INVOKABLE QVariantList messages(int thread);
    Q_INVOKABLE QString draft(int thread);
    Q_INVOKABLE bool saveDraft(int thread, const QString &body);
    Q_INVOKABLE QVariantMap send(int thread, const QString &body);
    Q_INVOKABLE QString formatStamp(qint64 milliseconds) const;
    QVariantMap write(int thread, const QString &body, int sender, const QString &id,
                      const QString &state, qint64 time);
    bool mark(int thread, const QString &id, const QString &state);
    Q_INVOKABLE bool ready() const { return usable; }

private:
    QSqlDatabase db;
    bool usable = false;
};
