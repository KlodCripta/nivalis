// SPDX-License-Identifier: GPL-3.0-only
#include "LocalStore.h"
#include <QDateTime>
#include <QSqlQuery>
#include <QSqlError>
#include <QUuid>

namespace {
bool validThread(int thread) { return thread >= 0 && thread < 4; }
QVariantMap message(const QString &text, qint64 time)
{
    return {{"body", text}, {"time", time}};
}
}

LocalStore::LocalStore(QObject *parent)
    : QObject(parent),
      db(QSqlDatabase::addDatabase("QSQLITE", QUuid::createUuid().toString()))
{
}

LocalStore::~LocalStore()
{
    const auto connection = db.connectionName();
    db.close();
    db = {};
    if (!connection.isEmpty()) QSqlDatabase::removeDatabase(connection);
}

bool LocalStore::open(const QString &path)
{
    if (db.isOpen() || path.isEmpty()) return false;
    db.setDatabaseName(path);
    db.setConnectOptions("QSQLITE_BUSY_TIMEOUT=1000");
    if (!db.open()) return false;
    QSqlQuery q(db);
    usable = q.exec("CREATE TABLE IF NOT EXISTS messages ("
                    "id INTEGER PRIMARY KEY, thread INTEGER NOT NULL, "
                    "body TEXT NOT NULL, sent_ms INTEGER NOT NULL)")
          && q.exec("CREATE INDEX IF NOT EXISTS by_thread ON messages(thread,id)")
          && q.exec("CREATE TABLE IF NOT EXISTS drafts ("
                    "thread INTEGER PRIMARY KEY, body TEXT NOT NULL)");
    return usable;
}

QVariantList LocalStore::messages(int thread)
{
    QVariantList result;
    if (!usable || !validThread(thread)) return result;
    QSqlQuery q(db);
    q.prepare("SELECT body, sent_ms FROM messages WHERE thread=? ORDER BY id");
    q.addBindValue(thread);
    if (!q.exec()) { usable = false; return result; }
    while (q.next())
        result.append(message(q.value(0).toString(), q.value(1).toLongLong()));
    if (q.lastError().isValid()) usable = false;
    return result;
}

QString LocalStore::draft(int thread)
{
    if (!usable || !validThread(thread)) return {};
    QSqlQuery q(db);
    q.prepare("SELECT body FROM drafts WHERE thread=?");
    q.addBindValue(thread);
    if (!q.exec()) { usable = false; return {}; }
    if (q.next()) return q.value(0).toString();
    if (q.lastError().isValid()) usable = false;
    return {};
}

bool LocalStore::saveDraft(int thread, const QString &body)
{
    if (!usable || !validThread(thread) || body.size() > 3000) return false;
    QSqlQuery q(db);
    if (body.isEmpty()) {
        q.prepare("DELETE FROM drafts WHERE thread=?");
        q.addBindValue(thread);
    } else {
        q.prepare("INSERT OR REPLACE INTO drafts(thread,body) VALUES(?,?)");
        q.addBindValue(thread);
        q.addBindValue(body);
    }
    return q.exec();
}

QVariantMap LocalStore::send(int thread, const QString &body)
{
    const auto text = body.trimmed();
    if (!usable || !validThread(thread) || text.isEmpty() || body.size() > 3000)
        return {};
    const qint64 time = QDateTime::currentMSecsSinceEpoch();
    if (!db.transaction()) return {};
    QSqlQuery q(db);
    q.prepare("INSERT INTO messages(thread,body,sent_ms) VALUES(?,?,?)");
    q.addBindValue(thread);
    q.addBindValue(text);
    q.addBindValue(time);
    if (!q.exec() || !saveDraft(thread, {}) || !db.commit()) {
        db.rollback();
        return {};
    }
    return message(text, time);
}

QString LocalStore::formatStamp(qint64 ms) const
{
    const auto dt = QDateTime::fromMSecsSinceEpoch(ms);
    return dt.toString(dt.date() == QDate::currentDate() ? "HH:mm" : "dd/MM/yyyy HH:mm");
}
