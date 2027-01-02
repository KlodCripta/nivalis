// SPDX-License-Identifier: GPL-3.0-only
#include "LocalStore.h"
#include <QDateTime>
#include <QSettings>
#include <QSysInfo>
#include <QSqlQuery>
#include <QSqlError>
#include <QUuid>

namespace {
QString localHostLabel()
{
    const auto host = QSysInfo::machineHostName().section('.', 0, 0).trimmed();
    if (host.isEmpty() || host.compare("localhost", Qt::CaseInsensitive) == 0
        || host == "(none)") return QStringLiteral("PC · locale");
    return host;
}

bool validPoint(double lat, double lon)
{
    // Match the latitude range visible on the web Mercator map.
    return lat >= -85.051129 && lat <= 85.051129 && lon >= -180 && lon <= 180;
}
bool validNetwork(const QString &key)
{
    const QUuid uuid(key);
    return !uuid.isNull() && key == uuid.toString(QUuid::WithoutBraces);
}

QVariantMap message(const QString &text, qint64 time, int sender, const QString &id, const QString &state)
{
    return {{"body", text}, {"time", time}, {"sender", sender}, {"mid", id}, {"status", state}};
}
}

LocalStore::LocalStore(QObject *parent)
    : QObject(parent),
      hostLabel(localHostLabel()),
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

bool LocalStore::open(const QString &path, const QString &settingsFile)
{
    if (db.isOpen() || path.isEmpty()) return false;
    deviceSettings = settingsFile;
    if (!deviceSettings.isEmpty()) {
        QSettings settings(deviceSettings, QSettings::IniFormat);
        localName = settings.value("device/name").toString().trimmed();
    }
    db.setDatabaseName(path);
    db.setConnectOptions("QSQLITE_BUSY_TIMEOUT=1000");
    if (!db.open()) return false;
    QSqlQuery q(db);
    usable = q.exec("CREATE TABLE IF NOT EXISTS messages ("
                    "id INTEGER PRIMARY KEY, thread INTEGER NOT NULL, "
                    "body TEXT NOT NULL, sent_ms INTEGER NOT NULL, sender INTEGER NOT NULL, "
                    "mid TEXT NOT NULL, status TEXT NOT NULL, UNIQUE(thread,sender,mid))")
          && q.exec("UPDATE messages SET status='Invio incerto' WHERE status='In corso'")
          && q.exec("CREATE INDEX IF NOT EXISTS by_thread ON messages(thread,id)")
          && q.exec("CREATE TABLE IF NOT EXISTS places ("
                    "network TEXT PRIMARY KEY, label TEXT NOT NULL, address TEXT NOT NULL, "
                    "latitude REAL NOT NULL, longitude REAL NOT NULL)")
          && q.exec("CREATE TABLE IF NOT EXISTS peers (id INTEGER PRIMARY KEY, login TEXT UNIQUE NOT NULL)")
          && q.exec("CREATE TABLE IF NOT EXISTS cursors (thread INTEGER PRIMARY KEY, seen INTEGER NOT NULL)")
          && q.exec("CREATE TABLE IF NOT EXISTS drafts ("
                    "thread INTEGER PRIMARY KEY, body TEXT NOT NULL)");
    return usable;
}

bool LocalStore::saveDeviceName(const QString &name)
{
    const auto value = name.trimmed();
    if (deviceSettings.isEmpty() || value.size() > 32) return false;
    for (const auto c : value)
        if (c.category() == QChar::Other_Control || c == QChar::LineSeparator ||
            c == QChar::ParagraphSeparator) return false;
    QSettings settings(deviceSettings, QSettings::IniFormat);
    if (value.isEmpty()) settings.remove("device/name");
    else settings.setValue("device/name", value);
    settings.sync();
    if (settings.status() != QSettings::NoError) return false;
    localName = value;
    emit deviceNameChanged();
    return true;
}

QVariantList LocalStore::messages(int thread)
{
    QVariantList result;
    if (!usable || !validThread(thread)) return result;
    QSqlQuery q(db);
    q.prepare("SELECT body, sent_ms, sender, mid, status FROM messages WHERE thread=? ORDER BY sent_ms,id");
    q.addBindValue(keys.at(thread));
    if (!q.exec()) { usable = false; return result; }
    while (q.next())
        result.append(message(q.value(0).toString(), q.value(1).toLongLong(), keys.indexOf(q.value(2).toInt()),
                              q.value(3).toString(), q.value(4).toString()));
    if (q.lastError().isValid()) usable = false;
    return result;
}

QString LocalStore::draft(int thread)
{
    if (!usable || !validThread(thread)) return {};
    QSqlQuery q(db);
    q.prepare("SELECT body FROM drafts WHERE thread=?");
    q.addBindValue(keys.at(thread));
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
        q.addBindValue(keys.at(thread));
    } else {
        q.prepare("INSERT OR REPLACE INTO drafts(thread,body) VALUES(?,?)");
        q.addBindValue(keys.at(thread));
        q.addBindValue(body);
    }
    return q.exec();
}

QVariantMap LocalStore::send(int thread, const QString &body)
{
    const auto text = body.trimmed();
    if (!usable || !validThread(thread) || text.isEmpty() || body.size() > 3000)
        return {};
    return write(thread, text, 0, QUuid::createUuid().toString(), "", QDateTime::currentMSecsSinceEpoch());
}

QVariantMap LocalStore::write(int thread, const QString &text, int sender, const QString &id,
                              const QString &state, qint64 time)
{
    if (!usable || !validThread(thread) || !validThread(sender)
        || (thread != 0 && sender != 0 && sender != thread) || id.isEmpty()
        || text.trimmed().isEmpty() || text.size() > 3000 || !db.transaction()) return {};
    QSqlQuery q(db);
    q.prepare("INSERT INTO messages(thread,body,sent_ms,sender,mid,status) VALUES(?,?,?,?,?,?) "
              "ON CONFLICT(thread,sender,mid) DO NOTHING");
    q.addBindValue(keys.at(thread));
    q.addBindValue(text);
    q.addBindValue(time);
    q.addBindValue(keys.at(sender));
    q.addBindValue(id);
    q.addBindValue(state.isNull() ? QStringLiteral("") : state);
    if (!q.exec()) { db.rollback(); return {}; }
    if (q.numRowsAffected() == 0) { db.rollback(); return {{"duplicate", true}}; }
    if ((!sender && !saveDraft(thread, {})) || !db.commit()) {
        db.rollback();
        return {};
    }
    return message(text, time, sender, id, state);
}

bool LocalStore::mark(int thread, const QString &id, const QString &state)
{
    if (!validThread(thread) || id.isEmpty() || (thread == 0 && state == "Consegnato")) return false;
    QSqlQuery q(db);
    // A late stream acknowledgement must never downgrade a delivery receipt.
    q.prepare("UPDATE messages SET status=? WHERE thread=? AND sender=0 AND mid=? "
              "AND status NOT IN ('Rifiutato','Confermato dal gruppo','Consegnato')");
    q.addBindValue(state);
    q.addBindValue(keys.at(thread));
    q.addBindValue(id);
    return q.exec() && q.numRowsAffected() == 1;
}

QString LocalStore::formatStamp(qint64 ms) const
{
    return QDateTime::fromMSecsSinceEpoch(ms).toString("HH:mm");
}

QVariantMap LocalStore::place(const QString &key)
{
    if (!usable || !validNetwork(key)) return {};
    QSqlQuery q(db);
    q.prepare("SELECT latitude,longitude,label,address FROM places WHERE network=?");
    q.addBindValue(key);
    if (!q.exec() || !q.next()) return {};
    const double lat = q.value(0).toDouble(), lon = q.value(1).toDouble();
    if (!validPoint(lat, lon)) return {};
    return {{"latitude", lat}, {"longitude", lon}, {"label", q.value(2)}, {"address", q.value(3)}};
}

bool LocalStore::hasPlaces()
{
    QSqlQuery q(db);
    return usable && q.exec("SELECT 1 FROM places LIMIT 1") && q.next();
}

bool LocalStore::savePlace(const QString &key, const QString &label, const QString &address,
                           double lat, double lon)
{
    if (!usable || !validNetwork(key) || !validPoint(lat, lon) || label.trimmed().isEmpty()
        || label.size() > 36 || address.size() > 160) return false;
    QSqlQuery q(db);
    q.prepare("INSERT OR REPLACE INTO places(network,label,address,latitude,longitude) VALUES(?,?,?,?,?)");
    q.addBindValue(key);
    q.addBindValue(label.trimmed());
    q.addBindValue(address.isNull() ? QStringLiteral("") : address.trimmed());
    q.addBindValue(lat);
    q.addBindValue(lon);
    return q.exec();
}

bool LocalStore::forgetPlace(const QString &key)
{
    if (!usable || !validNetwork(key)) return false;
    QSqlQuery q(db);
    q.prepare("DELETE FROM places WHERE network=?");
    q.addBindValue(key);
    return q.exec() && q.numRowsAffected() == 1;
}

// Keep stable IDs even if a contact is removed, renamed locally or added back.
bool LocalStore::bindContacts(const QStringList &people)
{
    if (!usable || people.isEmpty() || !db.transaction()) return false;
    QList<int> ids{0};
    QSqlQuery q(db);
    for (const auto &name : people.mid(1)) {
        if (name.isEmpty() || name == people.first()) break;
        q.prepare("INSERT OR IGNORE INTO peers(login) VALUES(?)");
        q.addBindValue(name);
        if (!q.exec()) break;
        q.prepare("SELECT id FROM peers WHERE login=?");
        q.addBindValue(name);
        if (!q.exec() || !q.next() || ids.contains(q.value(0).toInt())) break;
        ids.append(q.value(0).toInt());
        q.finish();
    }
    if (ids.size() != people.size() || !db.commit()) {
        db.rollback();
        return false;
    }
    keys = ids;
    return true;
}

int LocalStore::unread(int thread)
{
    if (!usable || !validThread(thread)) return 0;
    QSqlQuery q(db);
    q.prepare("SELECT COUNT(*) FROM messages WHERE thread=? AND sender<>0 AND "
              "id>COALESCE((SELECT seen FROM cursors WHERE thread=?),0)");
    q.addBindValue(keys.at(thread));
    q.addBindValue(keys.at(thread));
    return q.exec() && q.next() ? q.value(0).toInt() : 0;
}

bool LocalStore::markRead(int thread)
{
    if (!usable || !validThread(thread)) return false;
    QSqlQuery q(db);
    q.prepare("INSERT OR REPLACE INTO cursors(thread,seen) "
              "SELECT ?, COALESCE(MAX(id),0) FROM messages WHERE thread=?");
    q.addBindValue(keys.at(thread));
    q.addBindValue(keys.at(thread));
    return q.exec();
}
