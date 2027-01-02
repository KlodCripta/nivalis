// SPDX-License-Identifier: GPL-3.0-only
#include "Desktop.h"
#include "ChatSession.h"
#include <QApplication>
#include <QBuffer>
#include <QDBusMessage>
#include <QDBusConnection>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QProcess>
#include <QPushButton>
#include <QSaveFile>
#include <QScopedValueRollback>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace {
QString startFile() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
           + "/autostart/nivalis-alpha.desktop";
}

bool startup(bool enabled)
{
    if (!enabled) return !QFile::exists(startFile()) || QFile::remove(startFile());
    auto bin = QCoreApplication::applicationFilePath();
    if (bin.contains('\n') || bin.contains('\r')) return false;
    bin.replace("%","%%");
    for (QChar c : QString("\\\"`$")) bin.replace(c,QString("\\")+c);
    bin.replace("\\","\\\\");
    if (!QDir().mkpath(QFileInfo(startFile()).absolutePath())) return false;
    QSaveFile file(startFile());
    const auto body = QString("[Desktop Entry]\nType=Application\nName=Nivalis Alpha\nExec=\"%1\"\n").arg(bin).toUtf8();
    return file.open(QIODevice::WriteOnly) && file.write(body)==body.size() && file.commit();
}

QString photo(const QString &file)
{
    QImageReader reader(file);
    reader.setAutoTransform(true);
    const auto size = reader.size();
    if (!size.isValid() || qint64(size.width())*size.height() > 32000000) return {};
    reader.setScaledSize(size.scaled(256,256,Qt::KeepAspectRatio));
    auto img = reader.read();
    if (img.isNull()) return {};
    img = img.scaled(96,96,Qt::KeepAspectRatioByExpanding,Qt::SmoothTransformation);
    QImage disk(96,96,QImage::Format_ARGB32_Premultiplied);
    disk.fill(Qt::transparent);
    QPainter painter(&disk);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(Qt::white);
    painter.setPen(Qt::NoPen);
    painter.drawEllipse(disk.rect());
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.drawImage((96-img.width())/2,(96-img.height())/2,img);
    painter.end();
    QByteArray data;
    QBuffer buffer(&data);
    buffer.open(QIODevice::WriteOnly);
    if (!disk.save(&buffer,"PNG")) return {};
    return "data:image/png;base64," + QString::fromLatin1(data.toBase64());
}
}

Desktop::Desktop(QSettings &accounts, const QString &path, Profile profile, ChatSession *chat)
    : accounts(accounts), prefs(path,QSettings::IniFormat), profile(profile), chat(chat),
      helper(QStandardPaths::findExecutable("secret-tool"))
{
    if (chat) connect(chat,&ChatSession::changed,this,[this] {
        if (this->chat->online() && !pending.isEmpty() && flag("remember"))
            secret("store",pending);
        if (!this->chat->busy()) pending.clear();
    });
}

bool Desktop::flag(QString key, bool fallback) const
{
    return prefs.value(key, fallback).toBool();
}

QString Desktop::t(const QString &it,const QString &en) const
{
    return accounts.value("english").toBool() ? en : it;
}

QVariantMap Desktop::options() const
{
    return {{"english",accounts.value("english",false).toBool()},
            {"theme",previewTheme.isEmpty() ? prefs.value("theme","Midnight").toString() : previewTheme},
            {"aliases",prefs.value("aliases").toMap()}, {"photos",prefs.value("photos").toMap()},
            {"saved",flag("remember") && flag("stored") && !helper.isEmpty()}, {"waiting",writing}};
}

void Desktop::restore()
{
    if (quitting) return;
    window->showNormal();
    window->raise();
    window->requestActivate();
}

void Desktop::attach(QWindow *w)
{
    window = w;
    tray.setIcon(qApp->windowIcon());
    auto updateTray = [this] {
        QString text = chat ? "Nivalis · " + profile.jid() : "Nivalis";
        if (chat && chat->sharing()) text += t("\nPosizione condivisa · Famiglia","\nSharing location · Family");
        tray.setToolTip(text);
    };
    connect(this,&Desktop::changed,this,updateTray);
    if (chat) connect(chat,&ChatSession::sharingChanged,this,updateTray);
    tray.setContextMenu(&menu);
    connect(&tray,&QSystemTrayIcon::activated,this,[this](auto reason){
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) restore();
    });
    connect(&tray,&QSystemTrayIcon::messageClicked,this,&Desktop::restore);
    refresh();
    if (chat && flag("autoLogin") && options()["saved"].toBool())
        QTimer::singleShot(0,this,[this]{ login({}); });
}

void Desktop::refresh()
{
    if (chat) chat->setReconnect(flag("retry",true));
    menu.clear();
    menu.addAction(t("Apri Nivalis","Open Nivalis"),this,&Desktop::restore);
    if (chat) {
        auto stop = menu.addAction(t("Interrompi condivisione","Stop sharing"),chat,&ChatSession::stopSharing);
        stop->setVisible(chat->sharing());
        connect(chat,&ChatSession::sharingChanged,stop,[this,stop]{ stop->setVisible(chat->sharing()); });
    }
    menu.addAction(t("Esci","Quit"),this,&Desktop::quit);
    tray.setVisible(flag("tray") && QSystemTrayIcon::isSystemTrayAvailable());
    emit changed();
}

bool Desktop::hideToTray()
{
    if (!window || switching || quitting || !tray.isVisible() || !QSystemTrayIcon::isSystemTrayAvailable())
        return false;
    window->hide();
    QTimer::singleShot(1000,this,[this] {
        if (!window->isVisible() && !QSystemTrayIcon::isSystemTrayAvailable()) restore();
    });
    return true;
}

// This path handles a window-manager close after QML has checked the draft.
bool Desktop::closeRequested()
{
    if (hideToTray()) return false;
    finishExit();
    return true;
}

void Desktop::quit()
{
    if (!window || quitting) return;
    if (inSettings) {
        if (auto dialog = QApplication::activeModalWidget()) {
            dialog->raise();
            dialog->activateWindow();
        }
        QMessageBox::information(QApplication::activeModalWidget(),"Nivalis",
            t("Chiudi le impostazioni prima di uscire.","Close settings before quitting."));
        return;
    }
    // A hidden window must not be reactivated just to save its draft.
    bool ready = false;
    if (!QMetaObject::invokeMethod(window,"prepareExit",Qt::DirectConnection,
                                   Q_RETURN_ARG(bool,ready)) || !ready) {
        restore();
        return;
    }
    finishExit();
}

void Desktop::finishExit()
{
    if (quitting) return;
    quitting = true;
    // Leave the native tray menu callback before removing its icon. Do not
    // rely on lastWindowClosed or route an explicit quit through the X again.
    QTimer::singleShot(0,this,[this] {
        tray.hide();
        window->hide();
        QCoreApplication::exit(0);
    });
}

void Desktop::notify(int thread,const QString &name)
{
    if (!flag("notify",true)) return;
    QString body = t("Nuovo messaggio","New message");
    if (flag("showName")) body += " · " + (thread ? name : t("Famiglia","Family") + " · " + name);
    if (tray.isVisible() && QSystemTrayIcon::supportsMessages()) {
        tray.showMessage("Nivalis",body,QSystemTrayIcon::Information);
        return;
    }
    auto msg = QDBusMessage::createMethodCall("org.freedesktop.Notifications",
        "/org/freedesktop/Notifications","org.freedesktop.Notifications","Notify");
    msg << "Nivalis" << uint(0) << "nivalis-alpha" << "Nivalis" << body.toHtmlEscaped()
        << QStringList{} << QVariantMap{} << 5000;
    QDBusConnection::sessionBus().send(msg);
}

void Desktop::login(const QString &password)
{
    if (!chat || writing || chat->online() || chat->busy()) return;
    if (password.isEmpty()) {
        if (options()["saved"].toBool()) secret("lookup");
        return;
    }
    if (flag("remember") && !helper.isEmpty()) pending = password;
    chat->login(password);
}

// The password is only passed over a pipe. Never put it in argv, settings or logs.
void Desktop::secret(QString operation, const QString &password)
{
    if (writing || helper.isEmpty() || !chat) return;
    writing = true;
    emit changed();
    auto proc = new QProcess(this);
    QStringList args{operation};
    if (operation == "store") args << "--label=Nivalis Alpha";
    args << "application" << "nivalis-alpha" << "jid" << profile.jid();
    auto done = [this,proc,operation](bool ok) {
        if (proc->property("handled").toBool()) return;
        proc->setProperty("handled",true);
        proc->deleteLater();
        writing = false;
        if (operation == "lookup") {
            auto password = QString::fromUtf8(proc->readAllStandardOutput());
            if (password.endsWith('\n')) password.chop(1);
            ok = ok && !password.isEmpty();
            if (ok) chat->login(password);
        } else if (ok) {
            prefs.setValue("stored",operation == "store");
            prefs.sync();
        }
        emit changed();
        if (!ok) QMessageBox::warning(nullptr,"Nivalis",t(
            "Operazione sul portachiavi fallita. Verifica che sia sbloccato. Puoi inserire la password a mano.",
            "Keyring operation failed. Check whether it is unlocked. You can enter the password manually."));
    };
    connect(proc,&QProcess::finished,this,[done](int code,auto state){done(!code && state==QProcess::NormalExit);});
    connect(proc,&QProcess::errorOccurred,this,[done](auto error){ if (error==QProcess::FailedToStart) done(false); });
    QTimer::singleShot(45000,proc,[proc]{ if (proc->state()!=QProcess::NotRunning) proc->kill(); });
    proc->start(helper,args);
    if (operation=="store") proc->write(password.toUtf8());
    proc->closeWriteChannel();
}

void Desktop::settings()
{
    if (inSettings) return;
    QScopedValueRollback<bool> guard(inSettings,true);
    QDialog d;
    d.setWindowTitle("Nivalis · "+t("Impostazioni","Settings"));
    d.setMinimumWidth(505);
    QVBoxLayout layout(&d);
    QTabWidget tabs;
    layout.addWidget(&tabs);
    auto page = [&](QString title) {
        auto panel = new QWidget;
        auto form = new QFormLayout(panel);
        form->setContentsMargins(18,18,18,18);
        form->setVerticalSpacing(12);
        tabs.addTab(panel,title);
        return form;
    };
    auto note = [](QFormLayout *form, QString text) {
        auto l = new QLabel(text);
        l->setWordWrap(true);
        l->setTextFormat(Qt::PlainText);
        form->addRow(l);
    };
    auto check = [](QFormLayout *form, QString label, bool value) {
        auto c = new QCheckBox(label);
        c->setChecked(value);
        form->addRow(c);
        return c;
    };
    auto general = page(t("Generale","General"));
    QComboBox lang;
    lang.addItems({"Italiano","English"});
    lang.setCurrentIndex(accounts.value("english").toBool());
    general->addRow(t("Lingua","Language"),&lang);
    auto boot = check(general,t("Avvia con la sessione Linux","Start at Linux login"),QFile::exists(startFile()));
    auto minimize = check(general,t("Riduci a icona nell’area di sistema anche con la X","Minimize to the system tray on minimize or close"),flag("tray"));
    if (!QSystemTrayIcon::isSystemTrayAvailable())
        note(general,t("Area di sistema non rilevata. La finestra resterà nella barra delle applicazioni.",
                       "No tray detected. The window will stay on the taskbar."));
    note(general,t("Con l’icona attiva, la X nasconde la finestra e la condivisione prosegue. Per chiudere scegli Esci dal menu dell’icona o premi Ctrl+Q. Senza icona la X chiude Nivalis.",
                   "With a tray icon, closing the window hides it and keeps sharing active. Use Quit in the tray menu or Ctrl+Q to exit. Without a tray icon, closing exits Nivalis."));
    auto account = page("Account");
    note(account,chat ? profile.jid() : t("Demo locale","Local demo"));
    QPushButton edit(t("Cambia profilo, server o contatti…","Change profile, server or contacts…"));
    account->addRow(&edit);
    note(account,t("Cambiando profilo si riapre la finestra. Salva prima eventuali modifiche a queste impostazioni.",
                   "Changing profile reopens the window. Save any changes to these settings first."));
    if (chat)
        note(account,t("Inserisci nell’elenco tutti i membri. I messaggi dei nomi assenti dall’elenco non vengono mostrati.",
                       "List all members. Messages from unlisted usernames are hidden."));
    auto retry = check(account,t("Riconnetti dopo un’interruzione","Reconnect after an interruption"),flag("retry",true));
    auto remember = check(account,t("Salva la password al prossimo accesso","Save password at next login"),flag("remember"));
    auto automatic = check(account,t("Accedi automaticamente all’avvio","Sign in automatically at startup"),flag("autoLogin"));
    QPushButton forget(t("Elimina password dal portachiavi","Delete password from keyring"));
    account->addRow(&forget);
    auto available = chat && !helper.isEmpty() && !writing;
    retry->setEnabled(chat);
    remember->setEnabled(available);
    automatic->setEnabled(available && remember->isChecked());
    forget.setEnabled(available && flag("stored"));
    edit.setEnabled(!writing);
    connect(remember,&QCheckBox::toggled,automatic,&QWidget::setEnabled);
    if (helper.isEmpty()) note(account,t("Per il portachiavi serve secret-tool.","Keyring integration needs secret-tool."));
    else note(account,t("Disattivando il salvataggio, la password esistente resta nel portachiavi finché la elimini.",
                        "Turning off saving leaves any existing password in the keyring until you delete it."));
    auto look = page(t("Aspetto","Appearance"));
    QComboBox theme;
    theme.addItems({"Midnight","Nordic","Snow","Frozen Forest"});
    theme.setCurrentText(prefs.value("theme","Midnight").toString());
    look->addRow(t("Tema","Theme"),&theme);
    QWidget sample;
    sample.setObjectName("themeSample");
    QVBoxLayout bubbles(&sample);
    bubbles.setContentsMargins(12,9,12,9);
    bubbles.setSpacing(4);
    QLabel incoming(t("Ci vediamo al parco?","Meet at the park?"));
    QLabel outgoing(t("Sì, a tra poco!","Yes, see you soon!"));
    bubbles.addWidget(&incoming,0,Qt::AlignLeft);
    bubbles.addWidget(&outgoing,0,Qt::AlignRight);
    look->addRow(&sample);
    auto preview = [&] {
        auto color = [this](const char *name) { return window->property(name).value<QColor>().name(); };
        sample.setStyleSheet(QString("QWidget#themeSample {background:%1; border-radius:9px;}").arg(color("color")));
        const QString bubble = "QLabel {background:%1; color:%2; border-radius:8px; padding:5px 10px;}";
        incoming.setStyleSheet(bubble.arg(color("incomingColor"),color("messageColor")));
        outgoing.setStyleSheet(bubble.arg(color("outgoingColor"),"#ffffff"));
    };
    preview();
    connect(&theme,&QComboBox::currentTextChanged,&d,[&,this](const QString &name) {
        previewTheme = name;
        emit changed();
        preview();
    });
    QComboBox person;
    person.addItems(profile.people);
    look->addRow(t("Persona","Person"),&person);
    QLineEdit alias;
    alias.setMaxLength(24);
    look->addRow(t("Nome visibile","Display name"),&alias);
    auto aliases = prefs.value("aliases").toMap(), photos = prefs.value("photos").toMap();
    QLabel icon;
    icon.setFixedSize(52,52);
    QHBoxLayout photoRow;
    QPushButton select(t("Scegli avatar…","Choose avatar…")), clear(t("Rimuovi","Remove"));
    photoRow.addWidget(&icon); photoRow.addWidget(&select); photoRow.addWidget(&clear);
    look->addRow("Avatar",&photoRow);
    auto load = [&] {
        const auto key = person.currentText();
        alias.setPlaceholderText(key);
        alias.setText(aliases.value(key).toString());
        QPixmap pix;
        pix.loadFromData(QByteArray::fromBase64(photos.value(key).toString().section(',',1).toLatin1()),"PNG");
        clear.setEnabled(!pix.isNull());
        icon.setPixmap(pix.isNull() ? pix : pix.scaled(48,48,Qt::KeepAspectRatio,Qt::SmoothTransformation));
    };
    load();
    connect(&person,&QComboBox::currentIndexChanged,&d,load);
    connect(&alias,&QLineEdit::textEdited,&d,[&](QString text){
        if (text.trimmed().isEmpty()) aliases.remove(person.currentText());
        else aliases[person.currentText()] = text.trimmed();
    });
    connect(&select,&QPushButton::clicked,&d,[&]{
        const auto file = QFileDialog::getOpenFileName(&d,"Avatar",{},"PNG / JPEG (*.png *.jpg *.jpeg *.PNG *.JPG *.JPEG)");
        if (file.isEmpty()) return;
        const auto url = photo(file);
        if (url.isEmpty()) QMessageBox::warning(&d,"Nivalis",t("Immagine non valida o troppo grande.","Invalid or oversized image."));
        else { photos[person.currentText()] = url; load(); }
    });
    connect(&clear,&QPushButton::clicked,&d,[&]{photos.remove(person.currentText()); load();});
    note(look,t("Nomi e avatar restano in questo profilo locale.","Names and avatars stay in this local profile."));
    auto alerts = page(t("Notifiche","Alerts"));
    auto notify = check(alerts,t("Mostra notifiche per messaggi non letti","Notify me about unread messages"),flag("notify",true));
    auto sender = check(alerts,t("Mostra anche il mittente","Include sender name"),flag("showName"));
    sender->setEnabled(notify->isChecked());
    connect(notify,&QCheckBox::toggled,sender,&QWidget::setEnabled);
    note(alerts,t("Il testo dei messaggi resta nella chat. Un pallino pieno indica la presenza nella stanza Famiglia.",
                  "Message text stays in the chat. A filled dot indicates presence in the Family room."));
    auto location = page(t("Posizione","Location"));
    note(location,t("Gestisci il nome del dispositivo, il punto sulla mappa e i luoghi associati al Wi-Fi. La condivisione richiede conferma a ogni accesso.",
                    "Manage your device name, map marker and Wi-Fi locations. Sharing requires confirmation each time you sign in."));
    QPushButton position(t("Posizione PC…","PC location…"));
    location->addRow(&position);
    auto about = page("Info");
    note(about,"Nivalis · GNU/Linux  "+qApp->applicationVersion()+"\nKlod Cripta  ·  GPL-3.0-only\nQt "+qVersion()+"\ngithub.com/KlodCripta/nivalis");
    note(about,t("XMPP con TLS. Il server può leggere i contenuti. Cronologia, bozze e luoghi sono in chiaro sul PC. Usa dati di prova.",
                 "XMPP with TLS. The server can read content. History, drafts and places are stored in plain text on this PC. Use test data."));
    note(about,"© OpenStreetMap contributors · Photon (Komoot)");
    QDialogButtonBox buttons;
    buttons.addButton(t("Salva","Save"),QDialogButtonBox::AcceptRole);
    buttons.addButton(t("Annulla","Cancel"),QDialogButtonBox::RejectRole);
    layout.addWidget(&buttons);
    connect(&buttons,&QDialogButtonBox::accepted,&d,&QDialog::accept);
    connect(&buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);
    connect(&edit,&QPushButton::clicked,&d,[&]{d.done(2);});
    connect(&position,&QPushButton::clicked,&d,[&]{d.done(3);});
    connect(&forget,&QPushButton::clicked,&d,[&]{d.done(4);});
    d.winId();
    d.windowHandle()->setTransientParent(window);
    const int result = d.exec();
    if (!previewTheme.isEmpty()) {
        previewTheme.clear();
        if (result != QDialog::Accepted) emit changed();
    }
    switch (result) {
    case 2: {
        Profile next = chat ? profile : Profile{};
        if (Profile::choose(accounts,next,accounts.value("english").toBool(),false)) {
            switching = true;
            if (!window->close()) switching = false;
        }
        return;
    }
    case 3: QMetaObject::invokeMethod(window,"managePoint"); return;
    case 4:
        pending.clear();
        prefs.setValue("remember",false);
        prefs.setValue("autoLogin",false);
        secret("clear");
        return;
    case QDialog::Accepted: break;
    default: return;
    }
    if (boot->isChecked() != QFile::exists(startFile()) && !startup(boot->isChecked()))
        QMessageBox::warning(nullptr,"Nivalis",t("Avvio automatico non aggiornato.","Autostart update failed."));
    accounts.setValue("english",lang.currentIndex()==1);
    prefs.setValue("theme",theme.currentText());
    prefs.setValue("photos",photos);
    prefs.setValue("aliases",aliases);
    prefs.setValue("tray",minimize->isChecked());
    prefs.setValue("notify",notify->isChecked());
    prefs.setValue("showName",sender->isChecked());
    prefs.setValue("retry",retry->isChecked());
    prefs.setValue("remember",remember->isChecked());
    prefs.setValue("autoLogin",remember->isChecked() && automatic->isChecked());
    prefs.sync(); accounts.sync();
    if (prefs.status()!=QSettings::NoError || accounts.status()!=QSettings::NoError)
        QMessageBox::warning(nullptr,"Nivalis",t("Impostazioni non salvate.","Could not save settings."));
    refresh();
}
