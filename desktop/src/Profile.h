// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QSettings>
#include <QStringList>

struct Profile {
    QString user, domain, host;
    QStringList people;
    QString jid() const { return user + "@" + domain; }
    bool valid() const;
    static Profile read(QSettings &s, const QString &jid);
    bool save(QSettings &s) const;
    static bool choose(QSettings &s, Profile &profile, bool english, bool allowDemo);
};
