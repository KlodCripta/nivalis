// SPDX-License-Identifier: GPL-3.0-only
#include "Profile.h"
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHostAddress>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSet>

bool Profile::valid() const
{
    static const QRegularExpression login("^[a-z0-9][a-z0-9_.-]{0,62}$");
    static const QRegularExpression dns("^[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?$");
    if (people.isEmpty() || people.first() != user || domain.size() > 242 ||
        !domain.contains('.') || (!host.isEmpty() && QHostAddress(host).isNull())) return false;
    for (const auto &label : domain.split('.'))
        if (!dns.match(label).hasMatch()) return false;
    QSet<QString> seen;
    for (const auto &name : people) {
        if (!login.match(name).hasMatch() || seen.contains(name)) return false;
        seen.insert(name);
    }
    return true;
}

Profile Profile::read(QSettings &s, const QString &jid)
{
    if (!s.value("accounts").toStringList().contains(jid)) return {};
    return {jid.section('@',0,0), jid.section('@',1), s.value(jid+"/host").toString(),
            s.value(jid+"/people").toStringList()};
}

bool Profile::save(QSettings &s) const
{
    if (!valid()) return false;
    auto list = s.value("accounts").toStringList();
    list.removeAll(jid());
    list.prepend(jid());
    s.setValue("accounts",list);
    s.setValue(jid()+"/host",host);
    s.setValue(jid()+"/people",people);
    s.sync();
    return s.status() == QSettings::NoError;
}

bool Profile::choose(QSettings &s, Profile &profile, bool english, bool allowDemo)
{
    auto t = [english](QString it,QString en){ return english ? en : it; };
    QDialog d;
    d.setWindowTitle("Nivalis · Linux Alpha");
    d.setMinimumWidth(440);
    QFormLayout form(&d);
    form.setContentsMargins(22,22,22,22);
    form.setVerticalSpacing(12);
    auto title = new QLabel(t("<h2>Account di famiglia</h2>","<h2>Family account</h2>"));
    form.addRow(title);
    QComboBox accounts;
    accounts.addItem(t("Nuovo profilo","New profile"));
    accounts.addItems(s.value("accounts").toStringList());
    if (accounts.count() > 1) form.addRow(t("Profilo","Profile"), &accounts);
    QLineEdit user, domain, host, peers;
    domain.setPlaceholderText("xmpp.example.org");
    host.setPlaceholderText(t("Facoltativo · es. 192.0.2.10","Optional · e.g. 192.0.2.10"));
    peers.setPlaceholderText("anna, teo, alex");
    form.addRow(t("Nome utente","Username"),&user);
    form.addRow(t("Dominio XMPP","XMPP domain"),&domain);
    form.addRow(t("IP del server","Server IP"),&host);
    form.addRow(t("Altri utenti","Other users"),&peers);
    auto hint = new QLabel(t("Usa account già creati sul server. Inserisci gli altri nomi dello stesso dominio, separati da virgole. Il server gestisce l’accesso alla stanza famiglia@conference.dominio.",
        "Use existing accounts. Enter other usernames on this domain, separated by commas. The server controls access to famiglia@conference.domain."));
    hint->setWordWrap(true);
    form.addRow(hint);
    auto fill = [&](const Profile &p) {
        user.setText(p.user);
        domain.setText(p.domain);
        host.setText(p.host);
        peers.setText(p.people.mid(1).join(", "));
    };
    if (profile.valid()) accounts.setCurrentIndex(qMax(0, accounts.findText(profile.jid())));
    fill(profile);
    QObject::connect(&accounts,&QComboBox::currentIndexChanged,&d,[&](int i){
        fill(i ? read(s,accounts.currentText()) : Profile{});
    });
    QLabel error;
    error.setWordWrap(true);
    form.addRow(&error);
    QDialogButtonBox buttons;
    auto ok = buttons.addButton(t("Apri profilo","Open profile"),QDialogButtonBox::AcceptRole);
    ok->setDefault(true);
    buttons.addButton(t("Annulla","Cancel"),QDialogButtonBox::RejectRole);
    if (allowDemo) {
        auto demo = buttons.addButton(t("Demo locale","Local demo"),QDialogButtonBox::ActionRole);
        QObject::connect(demo,&QPushButton::clicked,&d,[&]{ profile = {}; d.accept(); });
    }
    form.addRow(&buttons);
    QObject::connect(&buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);
    QObject::connect(&buttons,&QDialogButtonBox::accepted,&d,[&]{
        Profile next{user.text().trimmed().toLower(), domain.text().trimmed().toLower(),
                     host.text().trimmed(), {}};
        next.people << next.user;
        next.people += peers.text().toLower().split(QRegularExpression("[,;\\s]+"),Qt::SkipEmptyParts);
        if (!next.valid()) {
            error.setText(t("Verifica dominio, IP e nomi. Usa lettere latine, cifre, punto, trattino o _ ed evita doppioni, incluso il tuo nome.",
                            "Check domain, IP and names. Use Latin letters, digits, dot, dash or underscore. Avoid duplicates including yourself."));
            return;
        }
        if (!next.save(s)) { error.setText(t("Salvataggio fallito","Save failed")); return; }
        profile = next;
        d.accept();
    });
    return d.exec() == QDialog::Accepted;
}
