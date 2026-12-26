// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#include "window.h"
#include "values.h"
#include "design.h"
#include "remote.h"
#include "prompts.h"

#include <QApplication>
#include <QDialog>
#include <QAction>
#include <QCompleter>
#include <QHelpEvent>
#include <QToolTip>
#include <QAbstractButton>
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSpinBox>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QProcess>
#include <QStandardPaths>
#include <QSettings>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QUuid>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {
void roundTrip(const Location &loc)
{
    const auto name = "test-" + QUuid::createUuid().toString(QUuid::Id128) + ".conf";
    const QByteArray data("Host demo\n    HostName example.org\n    # 空格 $() ' \" &\n");
    auto old = Storage::load(loc,name);
    QVERIFY2(old.ok(),qPrintable(old.error));
    QVERIFY(!old.file.exists);
    auto write = Storage::save(loc,name,old.file,data);
    QVERIFY2(write.ok(),qPrintable(write.error));
    auto list = Storage::scan(loc);
    QVERIFY2(list.files.contains(name),qPrintable(list.error));
    auto first = Storage::load(loc,name);
    QVERIFY2(first.ok(),qPrintable(first.error));
    QCOMPARE(first.file.bytes,data);
    auto second = Storage::save(loc,name,first.file,data + "    Port 2200\n");
    QVERIFY2(second.ok(),qPrintable(second.error));
    QVERIFY(!Storage::save(loc,name,first.file,"Host stale\n").ok());
    QVERIFY(!Storage::save(loc,name,{},"Host duplicate\n").ok());
    QCOMPARE(Storage::load(loc,name).file.bytes,second.file.bytes);
    if (loc.type == Location::Local) {
        QFile file(QDir(loc.path).filePath(name));
#ifndef Q_OS_WIN
        QVERIFY(!(file.permissions() & (QFile::ReadGroup | QFile::WriteGroup | QFile::ReadOther | QFile::WriteOther)));
#endif
        QVERIFY(file.remove());
    }
}

QPushButton *findButton(QWidget &parent, const QString &caption)
{
    for (auto *b : parent.findChildren<QPushButton *>())
        if (b->isVisible() && b->text().startsWith(caption)) return b;
    return nullptr;
}
}

static void verifyDialogFrame(QWidget *dialog)
{
    QVERIFY(dialog->windowFlags().testFlag(Qt::FramelessWindowHint));
    QVERIFY(!dialog->findChild<QAbstractButton *>("maximizeWindow"));
    auto *bar = dialog->findChild<QWidget *>("titleBar");
    auto *close = dialog->findChild<QAbstractButton *>("closeWindow");
    QVERIFY(bar && close && close->isVisible());
    QCOMPARE(close->accessibleName(),Desk::tr("Close"));
    QTest::mouseDClick(bar,Qt::LeftButton);
    QVERIFY(!dialog->isMaximized());
#ifdef Q_OS_WIN
    if (QApplication::platformName()=="windows") {
        auto hwnd = reinterpret_cast<HWND>(dialog->winId());
        auto hit = [&](QPoint pos) {
            const auto pixels = pos * dialog->devicePixelRatioF();
            POINT pt{pixels.x(),pixels.y()};
            ClientToScreen(hwnd,&pt);
            return int(SendMessageW(hwnd,WM_NCHITTEST,0,MAKELPARAM(pt.x,pt.y)));
        };
        QCOMPARE(hit(bar->mapTo(dialog,bar->rect().center())),HTCAPTION);
        QCOMPARE(hit(close->mapTo(dialog,close->rect().center())),HTCLIENT);
        QCOMPARE(hit({dialog->width()/2,dialog->height()/2}),HTCLIENT);
        QCOMPARE(hit({1,1}),HTTOPLEFT);
    }
#endif
}

class Tests : public QObject {
    Q_OBJECT
    QTemporaryDir settingsRoot;

    // Turn an unexpected blocking dialog into a useful test failure instead of
    // letting its nested event loop consume the timeout for the entire suite.
    bool eventFilter(QObject *obj, QEvent *event) override
    {
        if (event->type() == QEvent::Show) {
            auto *dialog = qobject_cast<QDialog *>(obj);
            if (dialog && dialog->isModal()) {
                QTimer::singleShot(8000, dialog, [dialog] {
                    if (QApplication::activeModalWidget() != dialog) return;
                    const QString problem = "Unhandled dialog: " + dialog->objectName()
                                          + " " + dialog->windowTitle();
                    QTest::qFail(qPrintable(problem), __FILE__, __LINE__);
                    dialog->reject();
                });
            }
        }
        return false;
    }

private slots:
    void initTestCase()
    {
#ifdef Q_OS_WIN
        // Elevated runners default to BUILTIN\\Administrators for new files.
        // Give this test process the same default owner as a regular session.
        if (qEnvironmentVariableIsSet("GITHUB_ACTIONS")) {
            HANDLE token = nullptr;
            QVERIFY(OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY | TOKEN_ADJUST_DEFAULT, &token));
            DWORD length = 0;
            QByteArray buffer(sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE, '\0');
            const bool queried = GetTokenInformation(token, TokenUser, buffer.data(),
                                                     DWORD(buffer.size()), &length);
            TOKEN_OWNER owner{queried ? reinterpret_cast<TOKEN_USER *>(buffer.data())->User.Sid : nullptr};
            const bool set = queried && SetTokenInformation(token, TokenOwner, &owner, sizeof(owner));
            CloseHandle(token);
            QVERIFY2(set, "Could not make the current test account the owner of new files");
        }
#endif
        QVERIFY(settingsRoot.isValid());
        QCoreApplication::setOrganizationName("SshDeskTests");
        QCoreApplication::setApplicationName("DeskTests");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,settingsRoot.path());
        Design::install(*qApp);
        qApp->installEventFilter(this);
        Preferences p;
        p.language = "zh_CN";
        p.applyLanguage();
        QCOMPARE(Desk::tr("Settings"),"设置");
    }

    void parseAndPreserve()
    {
        const QString t = "# 头\nInclude config.d/*.conf\nHost alpha beta # dev\n"
                          "\tHostName = internal # retain\n  IdentityFile \"a#b c\"\n"
                          "  IdentityFile other\n  ForwardAgent no\nMatch all\n  User other\nHost *\n  Port 22\n";
        const auto hosts = Config::hosts(t);
        QCOMPARE(hosts.size(),2);
        QCOMPARE(hosts[0].values[0],"alpha beta");
        QCOMPARE(hosts[0].values[Config::IdentityFile],"\"a#b c\"");
        QCOMPARE(hosts[0].values[Config::User],"");
        QCOMPARE(hosts[0].identities,2);
        QCOMPARE(Config::edit(t,hosts.first(),hosts.first().values),t);
        auto v = hosts.first().values;
        v[Config::HostName] = "example.org";
        QString expected = t;
        expected.replace("internal","example.org");
        QCOMPARE(Config::edit(t,hosts.first(),v),expected);
        v[Config::Alias].clear();
        const auto blank = Config::edit(t,hosts.first(),v);
        QVERIFY(!Config::check(blank).isEmpty());
        QCOMPARE(Config::hosts(blank).size(),2);
        auto inserted = Config::insert(t,"lab");
        QVERIFY(inserted.indexOf("Host lab") > inserted.indexOf("Include"));
        QCOMPARE(Config::hosts(inserted).first().values[0],"lab");
        QVERIFY(Config::remove(t,hosts[0]).contains("Match all\n  User other\nHost *\n  Port 22"));
        QVERIFY(!Config::check("Host a\n  Port 65536").isEmpty());
        QVERIFY(!Config::check("Host # \n").isEmpty());
        QVERIFY(Config::check("Host a\n  Port=22\n").isEmpty());
        auto last = hosts[1].values;
        last[Config::User] = "guest";
        last[Config::Port] = "42";
        QCOMPARE(Config::edit(t,hosts[1],last),t.left(t.indexOf("Host *")) + "Host *\n  User guest\n  Port 42\n");
        const QString noNewline = "Host a\nHost b\n User bob";
        auto final = Config::hosts(noNewline).last();
        auto values = final.values;
        values[Config::User] = "chris";
        QCOMPARE(Config::edit(noNewline,final,values),"Host a\nHost b\n User chris");
    }

    void allDirectives()
    {
        const auto &keywords = Config::keywords();
        QVERIFY(keywords.size() >= 102);
        QStringList names;
        for (const auto &key : keywords) {
            QVERIFY(Config::validKeyword(key));
            QVERIFY(!names.contains(key,Qt::CaseInsensitive));
            names << key;
            Config::Block b("Host dev\n\tUser builder\n\n# next\n");
            b.put(-1,key,"sample",false);
            QCOMPARE(b.text(),"Host dev\n\tUser builder\n\t" + key + " sample\n\n# next\n");
        }
        QVERIFY(!Config::validKeyword("User invalid"));
        const QString original = "Host one\n  LocalForward 1001 localhost:80\n"
                                 "  localforward = 1002 localhost:80  # keep\n"
                                 "  SetEnv A=\"a # b\" B=2\n  Future_Key flag";
        Config::Block b(original);
        QCOMPARE(b.options.size(),4);
        QCOMPARE(b.options.at(2).value,"A=\"a # b\" B=2");
        b.put(2,"localforward","1003 localhost:80",false);
        auto wanted = original;
        wanted.replace("1002","1003");
        QCOMPARE(b.text(),wanted);
        b.swapLines(1,2);
        QVERIFY(b.text().indexOf("1003") < b.text().indexOf("1001"));
        b.erase(1);
        QVERIFY(b.text().contains("  # keep\n  LocalForward 1001"));
        Config::Block empty("");
        empty.put(-1,"Include","configs/*.conf",true);
        QCOMPARE(empty.text(),"Include configs/*.conf\n");
        const QString full = "Include *.conf\nHost a\n  User tester\nMatch all\n  SetEnv A=2\nHost b\n";
        const auto rules = Config::hosts(full,true);
        QCOMPARE(rules.size(),2);
        QCOMPARE(rules[0].limit,15);
        QCOMPARE(rules[1].values[0],"all");
        QCOMPARE(Config::remove(full,rules[1]),"Include *.conf\nHost a\n  User tester\nHost b\n");
        QCOMPARE(Config::remove(full,rules[0]),full);
    }

    void valueRules()
    {
        int fixed = 0;
        for (const auto &key : Config::keywords()) {
            const auto rule = ValueRules::forKey(key);
            if (rule.form != ValueRules::Fixed) continue;
            ++fixed;
            QVERIFY2(rule.choices.size() >= 2,qPrintable(key));
            QVERIFY2(!rule.error("invalid-value").isEmpty(),qPrintable(key));
            for (const auto &choice : rule.choices) {
                QVERIFY(choice.display().endsWith("（"+choice.raw+"）"));
                QVERIFY(rule.error(choice.raw).isEmpty());
                QVERIFY(!rule.error(choice.display()).isEmpty());
            }
        }
        QVERIFY(fixed >= 45);
        const QStringList valid = {
            "Host example *.example.org", "Port \"22\"", "Port 65535","Port 00022","HostName example.org.",
            "HostName %h.internal", "HostName 2001:db8::1","HostName ::ffff:192.0.2.1",
            "HostName 192.0.2.255","HostName fe80::1%%eth0","BindAddress ::1","HostName 服务.example",
            "ProxyJump none","ProxyJump alice@gw:22,[2001:db8::1]:2200", "ProxyJump ssh://bob@jump:22",
            "ProxyJump %r@%h:%p","ControlPersist 10m","AddKeysToAgent confirm 30m","ForwardAgent $SSH_AUTH_SOCK",
            "ServerAliveInterval 2h30m5s","ServerAliveInterval none","ServerAliveCountMax 0","ConnectionAttempts 1",
            "RequiredRSASize 2048","StreamLocalBindMask 0177","ConnectTimeout 0", "ControlMaster autoask",
            "StrictHostKeyChecking accept-new","RequestTTY force", "LogLevel debug2", "AddressFamily inet6",
            "CanonicalizeHostname always","Tunnel point-to-point","SyslogFacility LOCAL3",
            "UpdateHostKeys ask","IdentitiesOnly \"YES\"","BatchMode true","TCPKeepAlive no",
            "LocalForward [::1]:8080 localhost:80","LocalForward 8888 [2001:db8::1]:80",
            "LocalForward /tmp/mysock /tmp/other", "LocalForward \"~/socket dir/%h\" host:80",
            "RemoteForward 0 127.0.0.1:80","RemoteForward *:1080","DynamicForward 1080","DynamicForward :1080",
            "PermitRemoteOpen *:443 [::1]:*", "TunnelDevice any:1","RekeyLimit 1G 1h","RekeyLimit default none",
            "ChannelTimeout global=1h session=30m", "ObscureKeystrokeTiming interval:80",
            "IPQoS af21 cs1","IPQoS 0x10","SendEnv LANG LC_*","SetEnv LANG=en_US.UTF-8 X=\"a b\"",
            "CanonicalDomains one.test two.test","CanonicalizePermittedCNAMEs *.one.test:*.two.test",
            "EscapeChar ^A","PreferredAuthentications publickey,password","IdentityFile \"~/keys/a b\"",
            "IgnoreUnknown Vendor*","CustomClientSetting one two","User \"Test User\"","Match user alice"
        };
        for (const auto &line : valid)
            QVERIFY2(Config::check(line).isEmpty(),qPrintable(line+" / "+Config::check(line)));
        const QStringList invalid = {
            "Port 65536","Port 0","Port 12e1","ConnectionAttempts 0","CanonicalizeMaxDots -1","ServerAliveCountMax 1.2",
            "RequiredRSASize 256","NumberOfPasswordPrompts 4294967295","StreamLocalBindMask 0178","StreamLocalBindMask 1000",
            "HostName 300.1.2.3","HostName 127.0.0","HostName a..b","HostName -bad.org","HostName example.org:2222",
            "BindAddress 1:2:3", "HostName ::1::1","HostName alice@host", "HostName http://example.com",
            "ProxyJump user@bad:65536","ProxyJump a,,b","ProxyJump [::1","ProxyJump @gw","ProxyJump user@999.1.2.3",
            "Compression maybe","LogLevel 3","RequestTTY sometimes","StrictHostKeyChecking accept",
            "ConnectTimeout 5x","ServerAliveInterval 2m3ms","ForwardX11Timeout 9999999w","ControlPersist later",
            "AddKeysToAgent confirm yesterday","ObscureKeystrokeTiming interval:1001","EscapeChar blah",
            "LocalForward 80","LocalForward 0 host:22","LocalForward 8080 bad:65536","RemoteForward 8080 host:0",
            "DynamicForward [:::]:1","PermitRemoteOpen host","StreamLocalBindMask 999","TunnelDevice -2:any",
            "RekeyLimit 1GB 3x","ChannelTimeout session:10m","SetEnv LANG","SendEnv LANG=en","IPQoS 256",
            "CanonicalizePermittedCNAMEs example.org", "PreferredAuthentications publickey,,password"
        };
        for (const auto &line : invalid) QVERIFY2(!Config::check(line).isEmpty(),qPrintable(line));
        const QString old = "Host dev\n  Compression vendor-specific\n";
        QVERIFY(Config::check(old+"  Port 22\n",old).isEmpty());
        QVERIFY(!Config::check(old+"  Compression vendor-specific\n",old).isEmpty());
        QVERIFY(ValueRules::destination("dev@2001:db8::1"));
        QVERIFY(!ValueRules::destination("dev@192.168.1000.1"));
        QVERIFY(!ValueRules::destination("dev@host:22"));
        Preferences lang;
        lang.language = "en";
        lang.applyLanguage();
        QCOMPARE(ValueRules::forKey("Compression").choices.front().display(),"Enable (yes)");
        lang.language = "zh_CN";
        lang.applyLanguage();
    }

    void valueEditors()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto loc = Location::local(temp.path());
        const QByteArray base("Host sample\n    HostName demo.example.org\n    Compression \"YES\" # keep\n");
        QVERIFY(Storage::save(loc,"config",{},base).ok());
        const auto initial = Storage::openDirectory(loc, "config");
        QVERIFY2(initial.ok(), qPrintable(initial.error));
        QCOMPARE(initial.file.bytes, base);
        Design::setTheme("light");
        Window win(loc,false);
        win.setAttribute(Qt::WA_DontShowOnScreen);
        win.show();
        QTRY_VERIFY_WITH_TIMEOUT(!win.busy(),7000);
        auto *host = win.findChild<QLineEdit *>("HostName");
        auto *port = win.findChild<QLineEdit *>("Port");
        auto *jump = win.findChild<QLineEdit *>("ProxyJump");
        auto *list = win.findChild<QListWidget *>("configuredOptions");
        auto *add = findButton(win,"添加参数");
        auto *save = findButton(win,"保存");
        QVERIFY(host && port && jump && list && add && save);
        const auto shots = qEnvironmentVariable("SSH_DESK_SCREENSHOTS");
        auto capture = [&](QWidget *widget, const QString &name) {
            if (shots.isEmpty()) return;
            QTest::qWait(65);
            QVERIFY(widget->grab().save(QDir(shots).filePath(name+".png")));
        };
        auto dialog = [&](const std::function<void()> &trigger,
                          const std::function<void(QWidget *,QComboBox *,QComboBox *,QPushButton *)> &edit) {
            bool opened = false;
            QObject lifetime;
            QTimer::singleShot(0,&lifetime,[&] {
                auto *d = QApplication::activeModalWidget();
                if (!d) return;
                auto *key = d->findChild<QComboBox *>("optionName");
                auto *value = d->findChild<QComboBox *>("optionValue");
                auto *apply = findButton(*d,"应用");
                opened = key && value && apply;
                if (opened) edit(d,key,value,apply);
                if (d->isVisible()) d->close();
            });
            trigger();
            QVERIFY(opened);
        };
        auto editOld = [&] {
            list->setCurrentRow(1);
            QTest::mouseClick(list->viewport(),Qt::LeftButton,Qt::NoModifier,
                              list->visualItemRect(list->item(1)).center());
        };
        dialog(editOld,[&](auto *,auto *,QComboBox *value,QPushButton *apply) {
            QVERIFY(!value->isEditable());
            QCOMPARE(value->currentData().toString(),"yes");
            QCOMPARE(value->currentText(),"启用（yes）");
            QVERIFY(apply->isEnabled());
            apply->click();
        });
        QVERIFY(!win.modified());
        host->setText("dev@[2001:db8::2]:2222");
        auto *split = findButton(win,"拆分填写");
        QVERIFY(split);
        port->setText("22");
        QVERIFY(!split->isVisible());
        QCOMPARE(port->text(),"22");
        port->clear();
        QVERIFY(split->isVisible());
        split->click();
        QCOMPARE(host->text(),"2001:db8::2");
        QCOMPARE(win.findChild<QLineEdit *>("User")->text(),"dev");
        QCOMPARE(port->text(),"2222");
        port->clear();
        port->setFocus();
        QTest::keyClicks(port,"65x536");
        QCOMPARE(port->text(),"65536");
        QVERIFY(port->property("invalid").toBool());
        host->setText("192.168.1.300");
        QVERIFY(host->property("invalid").toBool());
        jump->setText("admin@gateway:2200");
        capture(&win,"address-validation");
        port->setText("2222");
        host->setText("2001:db8::1");
        QVERIFY(!port->property("invalid").toBool());
        QVERIFY(!host->property("invalid").toBool());
        jump->setText("bad:65536");
        QVERIFY(jump->property("invalid").toBool());
        jump->setText("alice@gateway:2200,[::1]:22");
        QVERIFY(!jump->property("invalid").toBool());
        auto create = [&]{add->click();};
        dialog(create,[&](QWidget *d,QComboBox *key,QComboBox *value,QPushButton *apply) {
            key->setEditText("Port");
            QVERIFY(value->isEditable());
            QTest::keyClicks(value->lineEdit(),"abcd65536");
            QCOMPARE(value->currentText(),"65536");
            QVERIFY(!apply->isEnabled());
            QVERIFY(value->property("invalid").toBool());
            key->setEditText("AddressFamily");
            QVERIFY(!value->isEditable());
            QCOMPARE(value->currentIndex(),-1);
            QVERIFY(!apply->isEnabled());
            value->setCurrentIndex(value->findData("inet6"));
            QCOMPARE(value->currentText(),"仅 IPv6（inet6）");
            QVERIFY(apply->isEnabled());
            key->setEditText("StreamLocalBindMask");
            QVERIFY(value->isEditable());
            QTest::keyClicks(value->lineEdit(),"01879x7");
            QCOMPARE(value->currentText(),"0177");
            QVERIFY(apply->isEnabled());
            key->setEditText("HostName");
            value->setEditText("999.7.3.2");
            QVERIFY(!apply->isEnabled());
            value->setEditText("%h.example.org");
            QVERIFY(apply->isEnabled());
            key->setEditText("LocalForward");
            if (auto *direct = findButton(*d,"直接输入")) direct->click();
            value->setEditText("8080 localhost:70000");
            QVERIFY(!apply->isEnabled());
            capture(d,"forward-validation");
            key->setEditText("StrictHostKeyChecking");
            QVERIFY(!value->isEditable());
            value->setCurrentIndex(value->findData("accept-new"));
            QVERIFY(value->currentText().endsWith("（accept-new）"));
            capture(d,"value-choice");
            if (!shots.isEmpty()) {
                value->showPopup();
                capture(value->view()->window(),"value-menu");
                value->hidePopup();
            }
            QVERIFY(apply->isEnabled());
            apply->click();
        });
        dialog(create,[&](auto *,QComboBox *key,QComboBox *value,QPushButton *apply) {
            key->setEditText("ControlPersist");
            QVERIFY(value->isEditable());
            value->setCurrentIndex(value->findData("yes"));
            QCOMPARE(value->currentText(),"yes");
            value->setEditText("10ms");
            QVERIFY(!apply->isEnabled());
            value->setEditText("10m");
            QVERIFY(apply->isEnabled());
            apply->click();
        });
        save->click();
        QTRY_VERIFY_WITH_TIMEOUT(!win.busy(),7000);
        const auto line = Storage::load(loc,"config").file.bytes;
        QVERIFY(line.contains("Port 2222\n"));
        QVERIFY(line.contains("Compression \"YES\" # keep\n"));
        QVERIFY(line.contains("StrictHostKeyChecking accept-new\n"));
        QVERIFY(line.contains("ControlPersist 10m\n"));
        QVERIFY(!line.contains("（"));
    }

    void guidedInput()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        auto loc = Location::local(temp.path());
        const QByteArray base("Host app\n    HostName app.example.org\nHost gateway\n    HostName bastion.example.org\n");
        QVERIFY(Storage::save(loc,"config",{},base).ok());
        Design::setTheme("light");
        Window win(loc,false);
        win.setAttribute(Qt::WA_DontShowOnScreen);
        win.show();
        QTRY_VERIFY_WITH_TIMEOUT(!win.busy(),7000);
        auto *add = findButton(win,"添加参数");
        auto *save = findButton(win,"保存");
        auto *jumps = win.findChild<QComboBox *>("jumpChoices");
        QVERIFY(add && save && jumps);
        QCOMPARE(jumps->findText("app"),-1);
        QCOMPARE(jumps->findText("gateway"),0);
        auto capture = [](QWidget *widget,const QString &name) {
            const auto path = qEnvironmentVariable("SSH_DESK_SCREENSHOTS");
            if (path.isEmpty()) return;
            QTest::qWait(80);
            QVERIFY(widget->grab().save(QDir(path).filePath(name+".png")));
        };
        auto build = [&](const QString &keyName, const std::function<void(QWidget *,QComboBox *,QPushButton *)> &input) {
            bool handled = false;
            QObject lifetime;
            QTimer::singleShot(0,&lifetime,[&] {
                auto *d = QApplication::activeModalWidget();
                if (!d) return;
                auto *key = d->findChild<QComboBox *>("optionName");
                auto *v = d->findChild<QComboBox *>("optionValue");
                auto *apply = findButton(*d,"应用");
                if (key && v && apply) {
                    key->setEditText(keyName);
                    handled = d->findChild<QWidget *>("valueBuilder") && !apply->isEnabled();
                    if (handled) input(d,v,apply);
                }
                if (d->isVisible()) d->close();
            });
            add->click();
            QVERIFY2(handled,qPrintable(keyName));
        };
        build("LocalForward",[&](QWidget *d,QComboBox *raw,QPushButton *apply) {
            auto *a = d->findChild<QLineEdit *>("listenHost");
            auto *b = d->findChild<QLineEdit *>("listenPort");
            auto *c = d->findChild<QLineEdit *>("forwardHost");
            auto *p = d->findChild<QLineEdit *>("forwardPort");
            QVERIFY(a && b && c && p);
            a->setText("127.0.0.1");
            QTest::keyClicks(b,"8x080");
            c->setText("2001:db8::1");
            QVERIFY(!apply->isEnabled());
            p->setText("70000");
            QVERIFY(!apply->isEnabled() && p->property("invalid").toBool());
            p->setText("443");
            QVERIFY(apply->isEnabled());
            QCOMPARE(raw->currentText(),"127.0.0.1:8080 [2001:db8::1]:443");
            auto *preview = d->findChild<QLabel *>("valuePreview");
            QVERIFY(preview && preview->text().contains(raw->currentText()));
            capture(d,"forward-builder");
            QVERIFY(p->geometry().bottom() < p->parentWidget()->height());
            auto *direct = findButton(*d,"直接输入");
            QVERIFY(direct);
            direct->click();
            QVERIFY(raw->isVisible());
            raw->setEditText("8081 localhost:3000");
            auto *back = findButton(*d,"分项填写");
            QVERIFY(back);
            back->click();
            QCOMPARE(d->findChild<QLineEdit *>("forwardPort")->text(),"3000");
            QCOMPARE(raw->currentText(),"8081 localhost:3000");
            QVERIFY(apply->isEnabled());
            apply->click();
        });
        build("ProxyJump",[&](QWidget *d,QComboBox *raw,QPushButton *apply) {
            auto *alias = d->findChild<QComboBox *>("jumpAlias");
            auto *user = d->findChild<QLineEdit *>("jumpUser");
            auto *port = d->findChild<QLineEdit *>("jumpPort");
            QVERIFY(alias && user && port);
            alias->setCurrentIndex(alias->findText("gateway"));
            user->setText("dev");
            port->setText("2222");
            QCOMPARE(raw->currentText(),"dev@gateway:2222");
            capture(d,"jump-builder");
            apply->click();
        });
        QCOMPARE(jumps->currentText(),"dev@gateway:2222");
        build("ServerAliveInterval",[&](QWidget *d,QComboBox *raw,QPushButton *apply) {
            auto *amount = d->findChild<QLineEdit *>("durationNumber");
            auto *unit = d->findChild<QComboBox *>("durationUnit");
            QVERIFY(amount && unit);
            QTest::keyClicks(amount,"5m");
            unit->setCurrentIndex(unit->findData("m"));
            QCOMPARE(raw->currentText(),"5m");
            capture(d,"time-builder");
            auto *direct = findButton(*d,"直接输入");
            QVERIFY(direct);
            direct->click();
            raw->setEditText("1h30m");
            auto *back = findButton(*d,"分项填写");
            QVERIFY(back);
            back->click();
            QVERIFY(raw->isVisible());
            QCOMPARE(raw->currentText(),"1h30m");
            apply->click();
        });
        save->click();
        QTRY_VERIFY_WITH_TIMEOUT(!win.busy(),7000);
        const auto saved = Storage::load(loc,"config").file.bytes;
        QVERIFY(saved.contains("LocalForward 8081 localhost:3000\n"));
        QVERIFY(saved.contains("ProxyJump dev@gateway:2222\n"));
        QVERIFY(saved.contains("ServerAliveInterval 1h30m\n"));
    }

    void offlineCheck()
    {
        const QString text = "Host build\n  HostName 192.168.2.300\n  Port 70000\n"
            "  Port 22\n  ProxyJump build\n  ProxyCommand none\n";
        const auto issues = Config::inspect(text);
        QCOMPARE(issues.size(),5);
        QCOMPARE(issues.at(0).line,2);
        QVERIFY(!issues.at(0).warning);
        QVERIFY(issues.last().warning);
        QCOMPARE(Config::inspect("Host a\n  IdentityFile one\n  IdentityFile two\n"
                                 "  LocalForward 80 host:80\n  LocalForward 81 host:81\n").size(),0);
        QVERIFY(!Config::check("Match host").isEmpty());
        QVERIFY(!Config::check("Match all user test").isEmpty());
        QVERIFY(!Config::check("Match localnetwork 192.0.2.1/35").isEmpty());
        QVERIFY(!Config::check("IdentityFile \"missing").isEmpty());
        QVERIFY(Config::check("Match final all\nMatch host *.test user dev\nMatch localnetwork 2001:db8::/32").isEmpty());
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto loc = Location::local(temp.path());
        const auto marker = temp.filePath("never-created");
        const auto contents = text + "Match exec \"echo unused > " + marker + "\"\nInclude nowhere/*\n";
        QVERIFY(Storage::save(loc,"config",{},contents.toUtf8()).ok());
        Window win(loc,false);
        win.setAttribute(Qt::WA_DontShowOnScreen);
        win.show();
        QTRY_VERIFY_WITH_TIMEOUT(!win.busy(),7000);
        auto *check = findButton(win,"检查");
        auto *source = win.findChild<QPlainTextEdit *>("sourceEdit");
        QVERIFY(check && source);
        bool opened = false;
        QObject context;
        QTimer::singleShot(0,&context,[&] {
            auto *d = QApplication::activeModalWidget();
            if (!d) return;
            auto *list = d->findChild<QListWidget *>("issueList");
            auto *go = findButton(*d,"定位到此行");
            if (list && go && list->count() == 5) {
                opened = true;
                list->setCurrentRow(1);
                const auto path = qEnvironmentVariable("SSH_DESK_SCREENSHOTS");
                if (!path.isEmpty()) {
                    QTest::qWait(80);
                    d->grab().save(QDir(path).filePath("local-inspection.png"));
                }
                go->click();
            } else d->close();
        });
        check->click();
        QVERIFY(opened);
        QVERIFY(!QFile::exists(marker));
        QVERIFY(source->isVisible());
        QCOMPARE(source->textCursor().selectedText().trimmed(),"Port 70000");
        QVERIFY(!win.modified());
        QCOMPARE(Storage::load(loc,"config").file.bytes,contents.toUtf8());
        // Check the all-clear case without saving.
        source->selectAll();
        source->insertPlainText("Host demo\n  HostName 192.0.2.14\n");
        bool clean = false;
        QTimer::singleShot(0,&context,[&] {
            auto *d = QApplication::activeModalWidget();
            if (!d) return;
            auto *list = d->findChild<QListWidget *>("issueList");
            clean = list && list->count() == 0;
            d->close();
        });
        check->click();
        QVERIFY(clean && win.modified());
        QCOMPARE(Storage::load(loc,"config").file.bytes,contents.toUtf8());
    }

    void savedFolderConsent()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        auto loc = Location::local(temp.path());
        QVERIFY(Storage::save(loc,"config",{},"Host dev\n").ok());
        // Unreadable fixture path also prevents any SSH process from starting
        // if a future change bypasses the dialog.
        const Location remote{Location::Remote,"~/.ssh","dev@server.invalid",2200,temp.filePath("missing.conf")};
        QSettings settings;
        const auto original = settings.value("folders");
        const auto language = settings.value("ui/language");
        settings.setValue("ui/language","zh_CN");
        settings.setValue("folders",QJsonDocument(QJsonArray{remote.toJson()}).toJson());
        Window win(loc,true);
        if (original.isValid()) settings.setValue("folders",original);
        else settings.remove("folders");
        if (language.isValid()) settings.setValue("ui/language",language);
        else settings.remove("ui/language");
        win.setAttribute(Qt::WA_DontShowOnScreen);
        win.show();
        QTRY_VERIFY_WITH_TIMEOUT(!win.busy(),7000);
        auto *places = win.findChild<QListWidget *>("locations");
        QVERIFY(places && places->count() == 2);
        QCOMPARE(places->currentRow(),0);
        bool confirmed = false;
        QObject context;
        QTimer::singleShot(0,&context,[&] {
            auto *d = QApplication::activeModalWidget();
            if (!d) return;
            auto *submit = findButton(*d,"连接并打开");
            auto *field = d->findChild<QComboBox *>("remoteAddress");
            confirmed = submit && !submit->isDefault() && field && field->currentText() == remote.endpoint;
            d->close();
        });
        places->setCurrentRow(1);
        QVERIFY(confirmed);
        QCOMPARE(places->currentRow(),0);
        QVERIFY(!win.busy() && !win.modified());
    }

    void matchCriteria()
    {
        using ValueRules::parseMatch;
        const QString line = "host=*.example.org !user guest,bot exec \"test -e \\\"a b\\\"\" command \"\" final";
        auto parsed = parseMatch(line);
        QVERIFY2(parsed.supported && parsed.problem.isEmpty(),qPrintable(parsed.problem));
        QCOMPARE(parsed.terms.size(),5);
        QCOMPARE(parsed.terms[0].argument,"*.example.org");
        QVERIFY(parsed.terms[1].negated);
        QCOMPARE(parsed.terms[2].argument,"test -e \"a b\"");
        QCOMPARE(parsed.terms[3].argument,"");
        QStringList restored;
        for (const auto &term : parsed.terms) restored << term.text();
        QCOMPARE(restored.join(' '),line);
        for (const auto &type : ValueRules::matchTypes()) {
            ValueRules::Criterion term{type,{},{}};
            if (ValueRules::needsArgument(type)) term.argument = type == "localnetwork" ? "10.0.0.0/8" :
                                                               type == "sessiontype" ? "shell" : "work";
            const auto rule = parseMatch(term.text());
            QVERIFY2(rule.supported && rule.problem.isEmpty(),qPrintable(type));
            QCOMPARE(rule.terms[0].type,type);
        }
        const ValueRules::Criterion command{"exec","test -f \"a # b\" && echo '\\path'",{},true};
        const auto exec = parseMatch(command.text());
        QVERIFY(exec.supported && exec.problem.isEmpty());
        QCOMPARE(exec.terms[0].argument,command.argument);
        QVERIFY(exec.terms[0].negated);
        QVERIFY(parseMatch("canonical all").problem.isEmpty());
        QVERIFY(parseMatch("final all").problem.isEmpty());
        QVERIFY(parseMatch("host *.example !user root localnetwork 192.168.1.0/24,2001:db8::/32").problem.isEmpty());
        QVERIFY(!parseMatch("host *.example all").problem.isEmpty());
        QVERIFY(!parseMatch("all host *.example").problem.isEmpty());
        QVERIFY(!parseMatch("host *.example user").problem.isEmpty());
        QVERIFY(!parseMatch("host \"\"").problem.isEmpty());
        QVERIFY(!parseMatch("localnetwork 2001:db8::/129").problem.isEmpty());
        QVERIFY(!parseMatch("user admin,,guest").problem.isEmpty());
        QVERIFY(!parseMatch("exec \"incomplete").supported);
        QVERIFY(!parseMatch("host *.example vendor foo").supported);
        QCOMPARE(Config::inspect("Match host demo usr alice").size(),1);
        QVERIFY(Config::inspect("Match vendor ext").first().warning);
        const auto missing = parseMatch("!user ");
        QVERIFY(!missing.problem.isEmpty());
        QVERIFY(!parseMatch(missing.terms.first().text()+" host demo").problem.isEmpty());
    }

    void matchEditor()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto loc = Location::local(temp.path());
        const QByteArray base("Host web\n    HostName web.example.org\n"
            "Match  host *.example.org user deploy  # keep this comment\n"
            "    IdentityFile ~/.ssh/work\n    ServerAliveInterval 30\n"
            "Match vendorXYZ custom\n    Port 2200\nHost other\n    User admin\n");
        QVERIFY(Storage::save(loc,"config",{},base).ok());
        Design::setTheme("light");
        Window w(loc,false);
        w.setAttribute(Qt::WA_DontShowOnScreen);
        w.show();
        QTRY_VERIFY_WITH_TIMEOUT(!w.busy(),7000);
        auto *tab = findButton(w,"全局 / Match");
        auto *hosts = w.findChild<QListWidget *>("hosts");
        auto *raw = w.findChild<QLineEdit *>("Host");
        auto *panel = w.findChild<QWidget *>("matchEditor");
        auto *save = findButton(w,"保存");
        QVERIFY(tab && hosts && raw && save && panel);
        auto rows = [&] {
            auto items = panel->findChildren<QWidget *>("matchRow");
            items.removeIf([](QWidget *row) { return !row->isVisible(); });
            return items;
        };
        auto click = [&](const QString &text) {
            auto *button = findButton(w,text);
            QVERIFY2(button && button->isEnabled(),qPrintable(text));
            button->click();
        };
        auto shot = [&](const QString &name) {
            const auto dir = qEnvironmentVariable("SSH_DESK_SCREENSHOTS");
            if (dir.isEmpty()) return;
            QTest::qWait(80);
            QVERIFY(w.grab().save(QDir(dir).filePath(name+".png")));
        };
        tab->click();
        QCOMPARE(hosts->count(),3);
        QVERIFY(!panel->isVisible());
        auto *filter = w.findChild<QLineEdit *>("search");
        QVERIFY(filter);
        filter->setText("deploy");
        QCOMPARE(hosts->currentRow(),1);
        filter->setText("no-such-condition");
        QVERIFY(!panel->isEnabled());
        filter->clear();
        QVERIFY(panel->isEnabled());
        QCOMPARE(rows().size(),2);
        QVERIFY(!raw->isVisible());
        auto *preview = panel->findChild<QLabel *>("valuePreview");
        QVERIFY(preview && preview->isVisible());
        QCOMPARE(preview->text(),"Match host *.example.org user deploy");
        click("直接输入");
        QVERIFY(raw->isVisible());
        click("分项填写");
        QVERIFY(!w.modified());
        auto *hostType = rows().first()->findChild<QComboBox *>("matchType");
        auto *hostValue = rows().first()->findChild<QLineEdit *>("matchValue");
        hostType->setCurrentIndex(hostType->findData("exec"));
        QVERIFY(hostValue->text().isEmpty());
        hostType->setCurrentIndex(hostType->findData("host"));
        QCOMPARE(hostValue->text(),"*.example.org");
        QVERIFY(!w.modified());
        click("添加条件");
        QCOMPARE(rows().size(),3);
        auto *third = rows().at(2);
        auto *kind = third->findChild<QComboBox *>("matchType");
        auto *input = third->findChild<QLineEdit *>("matchValue");
        auto *exclude = third->findChild<QCheckBox *>("matchNegate");
        QVERIFY(kind && input && exclude);
        kind->setCurrentIndex(kind->findData("localnetwork"));
        input->setText("192.0.2.0/33");
        QVERIFY(input->property("invalid").toBool());
        save->click();
        QVERIFY(w.modified() && !w.busy());
        QCOMPARE(Storage::load(loc,"config").file.bytes,base);
        input->setText("192.0.2.0/24");
        exclude->click();
        QVERIFY(!input->property("invalid").toBool());
        QCOMPARE(preview->text(),"Match host *.example.org user deploy !localnetwork 192.0.2.0/24");
        shot("match-fields");
        Preferences language;
        language.language = "en";
        language.applyLanguage();
        QTRY_VERIFY(findButton(w,"Add condition"));
        QCOMPARE(kind->currentData().toString(),"localnetwork");
        QCOMPARE(input->text(),"192.0.2.0/24");
        QCOMPARE(preview->text(),"Match host *.example.org user deploy !localnetwork 192.0.2.0/24");
        language.language = "zh_CN";
        language.applyLanguage();
        QTRY_VERIFY(findButton(w,"添加条件"));
        auto *del = rows().at(1)->findChild<QPushButton *>("danger");
        QVERIFY(del);
        del->click();
        QCOMPARE(rows().size(),2);
        QCOMPARE(raw->text(),"host *.example.org !localnetwork 192.0.2.0/24");
        click("直接输入");
        raw->setText("!user");
        click("分项填写");
        click("添加条件");
        rows().last()->findChild<QLineEdit *>("matchValue")->setText("demo");
        QVERIFY(!Config::check("Match " + raw->text()).isEmpty());
        save->click();
        QVERIFY(w.modified() && !w.busy());
        QCOMPARE(Storage::load(loc,"config").file.bytes,base);
        click("直接输入");
        raw->setText("originalhost 'dev-*' !user root command \"git status\"");
        QCOMPARE(preview->text(),"Match "+raw->text());
        shot("match-raw");
        click("分项填写");
        QCOMPARE(rows().size(),3);
        QCOMPARE(rows().at(2)->findChild<QLineEdit *>("matchValue")->text(),"git status");
        rows().at(2)->findChild<QLineEdit *>("matchValue")->setText("git fetch");
        QCOMPARE(raw->text(),"originalhost 'dev-*' !user root command \"git fetch\"");
        save->click();
        QTRY_VERIFY_WITH_TIMEOUT(!w.busy(),7000);
        QByteArray expected = base;
        expected.replace("host *.example.org user deploy","originalhost 'dev-*' !user root command \"git fetch\"");
        QCOMPARE(Storage::load(loc,"config").file.bytes,expected);
        hosts->setCurrentRow(2);
        QVERIFY(raw->isVisible());
        QCOMPARE(raw->text(),"vendorXYZ custom");
        QVERIFY(!w.modified());
        hosts->setCurrentRow(1);
        QCOMPARE(rows().size(),3);
        click("添加 Match");
        QCOMPARE(rows().size(),1);
        auto *first = rows().first()->findChild<QComboBox *>("matchType");
        first->setCurrentIndex(first->findData("all"));
        QCOMPARE(raw->text(),"all");
        QVERIFY(!findButton(w,"添加条件")->isEnabled());
        first->setCurrentIndex(first->findData("final"));
        QCOMPARE(raw->text(),"final");
        click("添加条件");
        auto *second = rows().last()->findChild<QComboBox *>("matchType");
        second->setCurrentIndex(second->findData("sessiontype"));
        auto *session = rows().last()->findChild<QComboBox *>("matchSession");
        QVERIFY(session && session->isVisible());
        session->setCurrentIndex(session->findData("shell"));
        QCOMPARE(raw->text(),"final sessiontype shell");
        second->setCurrentIndex(second->findData("all"));
        QCOMPARE(raw->text(),"final all");
        rows().last()->findChild<QPushButton *>("danger")->click();
        rows().first()->findChild<QPushButton *>("danger")->click();
        QVERIFY(rows().isEmpty() && raw->text().isEmpty());
        click("添加条件");
        QCOMPARE(rows().size(),1);
        click("直接输入");
        raw->setText("final user deploy");
        raw->setCursorPosition(4);
        save->click();
        QTRY_VERIFY_WITH_TIMEOUT(!w.busy(),7000);
        QVERIFY(raw->isVisible());
        QCOMPARE(raw->cursorPosition(),4);
        click("分项填写");
        QCOMPARE(rows().size(),2);
        save->click();
        QTRY_VERIFY_WITH_TIMEOUT(!w.busy(),7000);
        QVERIFY(Storage::load(loc,"config").file.bytes.contains("Match final user deploy\n"));
    }

    void keySuggestions()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        auto loc = Location::local(temp.path());
        const QByteArray base("Host demo\n    IdentityFile \"~/keys/team key.PUB\"\n"
                              "    IdentityFile ~/.ssh/personal\n    CertificateFile ~/.ssh/id-cert.pub\n");
        QVERIFY(Storage::save(loc,"config",{},base).ok());
        for (const auto &name : {"id_alice","id_alice.pub","id_single.pub","id_caps.PUB","team key","team key.pub","work.pem","id_alice-cert.pub"}) {
            QFile f(temp.filePath(name));
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        auto paths = Storage::scan(loc).identities;
        QCOMPARE(paths.size(),3);
        QVERIFY(paths.contains(temp.filePath("team key")));
        QVERIFY(paths.contains(temp.filePath("id_alice")));
        QStringList mentioned;
        Config::hosts(QString::fromUtf8(base),false,&mentioned);
        QCOMPARE(mentioned,QStringList{"~/.ssh/personal"});
        Window w(loc,false);
        w.setAttribute(Qt::WA_DontShowOnScreen);
        w.show();
        QTRY_VERIFY_WITH_TIMEOUT(!w.busy(),7000);
        auto *box = w.findChild<QComboBox *>("hostIdentity");
        QVERIFY(box);
        QCOMPARE(box->currentText(),"~/keys/team key.PUB");
        for (int i = 0; i < box->count(); ++i) QVERIFY(!Config::publicKeyPath(box->itemText(i)));
        auto *add = findButton(w,"添加参数");
        QVERIFY(add);
        bool ok = false;
        QObject lifetime;
        QTimer::singleShot(0,&lifetime,[&] {
            auto *d = QApplication::activeModalWidget();
            if (!d) return;
            auto *key = d->findChild<QComboBox *>("optionName");
            auto *value = d->findChild<QComboBox *>("optionValue");
            if (key && value) {
                key->setEditText("IdentityFile");
                int disabled = 0;
                bool pub = false;
                for (int i=0; i<value->count(); ++i) {
                    if (value->itemText(i) == "none") ++disabled;
                    if (Config::publicKeyPath(value->itemText(i))) pub = true;
                }
                ok = !pub && disabled == 1 && value->findText(temp.filePath("id_alice")) >= 0;
            }
            d->close();
        });
        add->click();
        QVERIFY(ok);
        auto *user = w.findChild<QLineEdit *>("User");
        auto *save = findButton(w,"保存");
        QVERIFY(user && save);
        user->setText("dev");
        save->click();
        QTRY_VERIFY_WITH_TIMEOUT(!w.busy(),7000);
        const auto changed = Storage::load(loc,"config").file.bytes;
        QVERIFY(changed.contains("IdentityFile \"~/keys/team key.PUB\"\n"));
        QVERIFY(changed.contains("CertificateFile ~/.ssh/id-cert.pub\n"));
    }

    void openSshClient()
    {
        // No real user config or connections. Only evaluate this fixed fixture.
        const auto ssh = QStandardPaths::findExecutable("ssh");
        if (ssh.isEmpty()) QSKIP("OpenSSH client unavailable");
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        Config::Block host("Host sample\n    HostName 192.0.2.42\n    Port 2222\n");
        for (const auto &path : {"~/.ssh/id_sample","~/.ssh/other key"}) {
            host.put(-1,"IdentityFile",path,false);
            host = Config::Block(host.text());
        }
        for (const auto &spec : {"8100 localhost:80","8200 localhost:90"}) {
            host.put(-1,"LocalForward",spec,false);
            host = Config::Block(host.text());
        }
        host.put(2,"Port","2200",false);
        Config::Block match("Match all\n");
        match.put(-1,"ServerAliveInterval","42",false);
        const QString text = "User demo\nAddressFamily inet\nRequestTTY auto\n"
                             "StrictHostKeyChecking accept-new\nCompression no\nConnectTimeout 1m30s\n"
                             "StreamLocalBindMask 0177\n" + host.text() +
                             "Match originalhost sample user demo !user guest\n    ServerAliveCountMax 7\n" + match.text();
        QVERIFY2(Config::check(text).isEmpty(),qPrintable(Config::check(text)));
        QVERIFY(Storage::save(Location::local(temp.path()),"config",{},text.toUtf8()).ok());
        QProcess client;
        client.start(ssh,{"-G","-F",temp.filePath("config"),"sample"});
        QVERIFY(client.waitForFinished(8000));
        const auto output = client.readAllStandardOutput().replace("\r\n","\n");
        QVERIFY2(client.exitCode() == 0, client.readAllStandardError().constData());
        QVERIFY(output.contains("user demo\n"));
        QVERIFY(output.contains("connecttimeout 90\n"));
        QVERIFY(output.contains("addressfamily inet\n"));
        QVERIFY(output.contains("port 2200\n"));
        QVERIFY(output.contains("serveraliveinterval 42\n"));
        QVERIFY(output.contains("serveralivecountmax 7\n"));
        QCOMPARE(output.count("identityfile "),2);
        QVERIFY(output.contains("other key"));
        QCOMPARE(output.count("localforward "),2);
    }

    void advancedFields()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto loc = Location::local(temp.path());
        const QByteArray initial("# profile\nInclude conf.d/*.conf\nHost build\n"
            "    HostName build.example.org\n    User dev\n    IdentityFile ~/.ssh/id_ed25519\n"
            "    ServerAliveInterval = 20  # keep\n    IdentityFile ~/.ssh/second\n"
            "    LocalForward 8080 localhost:80\n    LocalForward 9090 localhost:90\n"
            "Match user ops\n    Compression yes\nHost stage\n    User qa\n");
        QVERIFY(Storage::save(loc,"config",{},initial).ok());
        for (auto n : {"id_deploy","team key","team key.pub","build.pem","known_hosts","authorized_keys","other.txt"}) {
            QFile f(temp.filePath(n));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("test fixture");
        }
        const auto listing = Storage::scan(loc);
        QCOMPARE(listing.files,QStringList{"config"});
        QCOMPARE(listing.identities.size(),3);
        const auto file = temp.filePath("team key");
        QVERIFY(listing.identities.contains(file));
        Window w(loc,false);
        w.setAttribute(Qt::WA_DontShowOnScreen);
        w.show();
        QTRY_VERIFY_WITH_TIMEOUT(!w.busy(),7000);
        auto *visible = w.findChild<QListWidget *>("configuredOptions");
        auto *catalog = w.findChild<QListWidget *>("optionCatalog");
        auto *search = w.findChild<QLineEdit *>("optionSearch");
        auto *identity = w.findChild<QComboBox *>("hostIdentity");
        auto *hosts = w.findChild<QListWidget *>("hosts");
        auto *source = w.findChild<QPlainTextEdit *>("sourceEdit");
        auto *advanced = findButton(w,"配置参数");
        auto *add = findButton(w,"添加参数");
        auto *conditions = findButton(w,"全局 / Match");
        auto *save = findButton(w,"保存");
        QVERIFY(visible && catalog && search && identity && hosts && source && advanced && add && conditions && save);
        QCOMPARE(visible->count(),7);
        QVERIFY(visible->isVisible() && !catalog->isVisible());
        QCOMPARE(visible->item(4)->text(),"IdentityFile");
        QVERIFY(identity->isEditable());
        QVERIFY(identity->findText("~/.ssh/second") >= 0);
        const int chosen = identity->findText(file);
        QVERIFY(chosen >= 0);
        identity->setCurrentIndex(chosen);
        QVERIFY(w.modified());
        QCOMPARE(visible->item(2)->data(Qt::UserRole).toString(),"\"" + file + "\"");
        const auto shots = qEnvironmentVariable("SSH_DESK_SCREENSHOTS");
        auto capture = [&](QWidget *widget, const QString &name) {
            if (shots.isEmpty()) return;
            QTest::qWait(100);
            QVERIFY(widget->grab().save(QDir(shots).filePath(name+".png")));
        };
        auto prompt = [&](const std::function<void()> &trigger, const QString &key,
                          const QString &value, const QString &expected) {
            bool opened = false;
            QObject context;
            QTimer::singleShot(0,&context,[&] {
                auto *d = QApplication::activeModalWidget();
                if (!d) return;
                auto *option = d->findChild<QComboBox *>("optionName");
                auto *entry = d->findChild<QComboBox *>("optionValue");
                auto *apply = findButton(*d,"应用");
                opened = option && entry && apply && option->currentText() == expected;
                if (!opened) { d->close(); return; }
                verifyDialogFrame(d);
                if (!key.isEmpty()) option->setEditText(key);
                if (key == "IdentityFile" && entry->findText(file)<0) opened = false;
                if (entry->isEditable()) entry->setEditText(value);
                else entry->setCurrentIndex(entry->findData(value));
                if (expected == "ServerAliveCountMax") capture(d,"option-editor");
                apply->click();
                if (d->isVisible()) { opened = false; d->close(); }
            });
            trigger();
            QVERIFY2(opened,qPrintable(expected));
        };
        auto openRow = [&](int i) {
            visible->scrollToItem(visible->item(i));
            QTest::mouseClick(visible->viewport(),Qt::LeftButton,Qt::NoModifier,
                              visible->visualItemRect(visible->item(i)).center());
        };
        prompt([&] { openRow(6); },{},"9191 localhost:91","LocalForward");
        QVERIFY(source->toPlainText().contains("IdentityFile \"" + file + "\"\n"));
        QVERIFY(source->toPlainText().contains("LocalForward 8080 localhost:80\n    LocalForward 9191 localhost:91"));
        prompt([&] { openRow(3); },{},"45","ServerAliveInterval");
        QVERIFY(source->toPlainText().contains("    ServerAliveInterval = 45  # keep\n"));
        advanced->click();
        QVERIFY(visible->isVisible() && catalog->isVisible());
        QCOMPARE(catalog->count(),Config::keywords().size());
        search->setText("alivecount");
        QVERIFY(catalog->currentItem());
        QCOMPARE(catalog->currentItem()->text(),"ServerAliveCountMax");
        capture(&w,"advanced-search");
        prompt([&]{ QTest::keyClick(search,Qt::Key_Return); },{},"3","ServerAliveCountMax");
        QVERIFY(!catalog->isVisible() && visible->isVisible());
        QCOMPARE(visible->count(),8);
        QCOMPARE(visible->item(7)->text(),"ServerAliveCountMax");
        prompt([&] { add->click(); },"IdentityFile","~/.ssh/extra key",{});
        QCOMPARE(visible->count(),9);
        QVERIFY(source->toPlainText().contains("IdentityFile \"~/.ssh/extra key\"\nMatch user ops"));
        hosts->setCurrentRow(1);
        QCOMPARE(visible->count(),1);
        auto *shortKey = w.findChild<QLineEdit *>("IdentityFile");
        QVERIFY(shortKey);
        shortKey->setText("~/.ssh/first");
        QCOMPARE(visible->count(),2);
        prompt([&] { add->click(); },"IdentityFile","~/.ssh/second",{});
        QCOMPARE(visible->count(),3);
        QCOMPARE(visible->item(0)->data(Qt::UserRole).toString(),"~/.ssh/first");
        QCOMPARE(visible->item(2)->data(Qt::UserRole).toString(),"~/.ssh/second");
        auto deleteLast = [&](bool accept) {
            bool confirmed = false;
            QObject context;
            QTimer::singleShot(0,&context,[&] {
                auto *dialog = QApplication::activeModalWidget();
                if (!dialog) return;
                auto *remove = findButton(*dialog,"删除");
                if (remove) {
                    QTimer::singleShot(0,&context,[&] {
                        auto *prompt = QApplication::activeModalWidget();
                        if (!prompt) return;
                        auto *button = findButton(*prompt,accept ? "删除" : "取消");
                        if (button) { confirmed = true; button->click(); }
                        else prompt->close();
                    });
                    remove->click();
                }
                if (dialog->isVisible()) dialog->close();
            });
            openRow(2);
            QVERIFY(confirmed);
        };
        deleteLast(false);
        QCOMPARE(visible->count(),3);
        deleteLast(true);
        QCOMPARE(visible->count(),2);
        QCOMPARE(shortKey->text(),"~/.ssh/first");
        prompt([&] { openRow(0); },{},"~/.ssh/updated","IdentityFile");
        QCOMPARE(shortKey->text(),"~/.ssh/updated");
        hosts->setCurrentRow(0);
        QCOMPARE(visible->count(),9);
        QVERIFY(!catalog->isVisible());
        conditions->click();
        QCOMPARE(hosts->count(),2);
        QCOMPARE(hosts->currentRow(),0);
        QCOMPARE(visible->item(0)->text(),"Include");
        prompt([&] { add->click(); },"ConnectTimeout","8",{});
        QVERIFY(source->toPlainText().startsWith("# profile\nInclude conf.d/*.conf\nConnectTimeout 8\nHost build\n"));
        hosts->setCurrentRow(1);
        QCOMPARE(visible->item(0)->text(),"Compression");
        prompt([&] { openRow(0); },{},"no","Compression");
        QVERIFY(source->toPlainText().contains("Match user ops\n    Compression no\nHost stage\n"));
        auto *newMatch = findButton(w,"添加 Match");
        QVERIFY(newMatch);
        newMatch->click();
        QCOMPARE(hosts->currentRow(),1);
        auto *pattern = w.findChild<QLineEdit *>("Host");
        QVERIFY(pattern);
        pattern->setText("host *.example.org");
        prompt([&] { add->click(); },"ServerAliveInterval","30",{});
        QVERIFY(source->toPlainText().contains("Match host *.example.org\n    ServerAliveInterval 30\n"));
        capture(&w,"global-match");
        auto *hostsTab = findButton(w,"主机配置");
        QVERIFY(hostsTab);
        hostsTab->click();
        QCOMPARE(visible->count(),9);
        Preferences language;
        language.language = "en";
        language.applyLanguage();
        QTRY_COMPARE(advanced->text(),"SSH options");
        QCOMPARE(visible->count(),9);
        QCOMPARE(visible->item(3)->data(Qt::UserRole).toString(),"45");
        QVERIFY(!catalog->isVisible());
        language.language = "zh_CN";
        language.applyLanguage();
        QTRY_COMPARE(advanced->text(),"配置参数");
        auto *scroll = w.findChild<QScrollArea *>();
        QVERIFY(scroll);
        Design::setTheme("dark");
        QTest::qWait(50);
        scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
        capture(&w,"advanced-closed");
        if (!shots.isEmpty()) {
            auto *popup = identity->view()->window();
            popup->setAttribute(Qt::WA_DontShowOnScreen);
            identity->showPopup();
            capture(popup,"key-choices");
            identity->hidePopup();
        }
        Design::setTheme("light");
        const auto wanted = source->toPlainText().toUtf8();
        save->click();
        QTRY_VERIFY_WITH_TIMEOUT(!w.busy(),7000);
        QCOMPARE(Storage::load(loc,"config").file.bytes,wanted);
        w.openLocation(loc);
        QTRY_VERIFY_WITH_TIMEOUT(!w.busy(),7000);
        QVERIFY(!w.modified() && !catalog->isVisible());
        QCOMPARE(visible->count(),9);
        QCOMPARE(visible->item(6)->data(Qt::UserRole).toString(),"9191 localhost:91");
        QCOMPARE(identity->currentText(),file);
        QVERIFY(identity->findText(file) >= 0);
        QCOMPARE(identity->findText("\""+file+"\""),-1);
        auto *user = w.findChild<QLineEdit *>("User");
        QVERIFY(user);
        user->setText("another");
        QVERIFY(visible->item(2)->data(Qt::UserRole).toString() == "\"" + file + "\"");
        user->setText("dev");
        QVERIFY(!w.modified());
        w.close();
    }

    void optionHelp()
    {
        QTemporaryDir temp;
        const auto loc = Location::local(temp.path());
        const QByteArray base("Host build\n    HostName build.example.org\n    User dev\n"
                              "    IdentityFile ~/.ssh/id_team\n    IdentityFile ~/.ssh/id_backup\n"
                              "    ServerAliveInterval 45\n    LocalForward 8080 localhost:80\n");
        QVERIFY(Storage::save(loc,"config",{},base).ok());
        Window w(loc,false);
        w.setAttribute(Qt::WA_DontShowOnScreen);
        w.show();
        QTRY_VERIFY_WITH_TIMEOUT(!w.busy(),7000);
        auto *set = w.findChild<QListWidget *>("configuredOptions");
        auto *catalog = w.findChild<QListWidget *>("optionCatalog");
        auto *search = w.findChild<QLineEdit *>("optionSearch");
        auto *advanced = findButton(w,"配置参数");
        auto *add = findButton(w,"添加参数");
        auto *scroll = w.findChild<QScrollArea *>();
        QVERIFY(set && catalog && search && advanced && add && scroll);
        const auto shots = qEnvironmentVariable("SSH_DESK_SCREENSHOTS");
        auto capture = [&](QWidget *widget, const QString &name) {
            if (shots.isEmpty()) return;
            QTest::qWait(65);
            QVERIFY(widget->grab().save(QDir(shots).filePath(name+".png")));
        };
        QCOMPARE(set->count(),6);
        QCOMPARE(set->item(0)->text(),"HostName");
        QCOMPARE(set->item(2)->text(),"IdentityFile");
        QCOMPARE(set->item(3)->text(),"IdentityFile");
        QVERIFY(!catalog->isVisible());
        QVERIFY(Config::description("serveraliveinterval").contains("心跳"));
        QVERIFY(Config::description("CustomClientSetting").contains("暂无"));
        auto hover = [&](QListWidget *list, int row, const QString &expected, int x = 18) {
            auto *item = list->item(row);
            list->scrollToItem(item);
            const QPoint point(x,list->visualItemRect(item).center().y());
            auto *view = list->viewport();
            QHelpEvent event(QEvent::ToolTip,point,view->mapToGlobal(point));
            QApplication::sendEvent(view,&event);
            const auto shown = QToolTip::text();
            if (!shots.isEmpty() && expected == "心跳保活间隔" && list == catalog) {
                for (auto *popup : QApplication::topLevelWidgets()) {
                    if (popup->windowType() == Qt::ToolTip && popup->isVisible()) {
                        capture(popup,"hover-help");
                        break;
                    }
                }
            }
            QToolTip::hideText();
            QVERIFY2(shown.contains(expected),qPrintable(shown));
        };
        scroll->ensureWidgetVisible(set,0,10);
        hover(set,4,"心跳保活间隔");
        hover(set,3,"~/.ssh/id_backup",set->viewport()->width()-57);
        QVERIFY(!w.modified());
        advanced->click();
        QVERIFY(catalog->isVisible());
        QCOMPARE(catalog->count(),Config::keywords().size());
        for (int i = 0; i < catalog->count(); ++i) {
            auto *item = catalog->item(i);
            const auto desc = item->data(Qt::AccessibleDescriptionRole).toString();
            QVERIFY2(!desc.isEmpty() && !desc.contains("暂无"),qPrintable(item->text()));
            QVERIFY(item->toolTip().contains(desc.toHtmlEscaped()));
            QVERIFY(Config::description(item->text(),true) != desc);
        }
        search->setText("端口转发");
        auto matches = [catalog] {
            QStringList found;
            for (int i = 0; i < catalog->count(); ++i)
                if (!catalog->isRowHidden(i)) found << catalog->item(i)->text();
            return found;
        };
        QVERIFY(matches().contains("LocalForward"));
        QVERIFY(matches().contains("RemoteForward"));
        QVERIFY(matches().contains("DynamicForward"));
        QCOMPARE(set->count(),6);
        search->setText("心跳");
        QVERIFY(matches().contains("ServerAliveInterval"));
        QVERIFY(matches().contains("ServerAliveCountMax"));
        capture(&w,"option-search");
        search->setText("心跳保活间隔");
        QCOMPARE(matches(),QStringList{"ServerAliveInterval"});
        hover(catalog,catalog->currentRow(),"心跳保活间隔");
        QString chosen,help,completion;
        auto checkDialog = [&] {
            auto *d = QApplication::activeModalWidget();
            if (!d) return;
            auto *key = d->findChild<QComboBox *>("optionName");
            auto *explain = d->findChild<QAction *>("optionHelp");
            if (key && explain) {
                chosen = key->currentText();
                help = explain->toolTip();
                capture(d,"help-editor");
                auto *complete = key->completer();
                complete->setCompletionPrefix("心跳保活间隔");
                if (complete->completionCount() == 1) completion = complete->currentCompletion();
            }
            d->close();
        };
        QTimer::singleShot(0,&w,checkDialog);
        add->click();
        QCOMPARE(chosen,"ServerAliveInterval");
        QCOMPARE(completion,chosen);
        QVERIFY(help.contains("心跳"));
        QVERIFY(!w.modified());

        Preferences language;
        language.language = "en";
        language.applyLanguage();
        QTRY_COMPARE(advanced->text(),"SSH options");
        QVERIFY(matches().isEmpty());
        QVERIFY(!catalog->isVisible());
        search->setText("IDLE SECONDS");
        QCOMPARE(matches(),QStringList{"ServerAliveInterval"});
        hover(set,4,"keepalive");
        QVERIFY(!set->item(4)->toolTip().contains("心跳"));
        search->setText("ServerAlive");
        QCOMPARE(matches().size(),2);
        language.language = "zh_CN";
        language.applyLanguage();
        QTRY_COMPARE(advanced->text(),"配置参数");
        advanced->click();
        QCOMPARE(set->count(),6);
        QVERIFY(set->isVisible() && !catalog->isVisible());
        QCOMPARE(Storage::load(loc,"config").file.bytes,base);
        QVERIFY(!w.modified());
        w.close();
    }

    void paths()
    {
        auto a = Location::local(R"(\\wsl.localhost\Ubuntu-26.04\home\dev\.ssh)");
        QCOMPARE(a.type,Location::Wsl);
        QCOMPARE(a.endpoint,"Ubuntu-26.04");
        QCOMPARE(a.path,"/home/dev/.ssh");
        QCOMPARE(a.displayPath(),R"(\\wsl.localhost\Ubuntu-26.04\home\dev\.ssh)");
        QVERIFY(a == Location::local(R"(\\wsl$\Ubuntu-26.04\home\dev\.ssh)"));
        QVERIFY(a == Location::local("//wsl.localhost/Ubuntu-26.04/home/dev/.ssh/"));
        QVERIFY(a == Location::local(R"(\\?\UNC\wsl.localhost\Ubuntu-26.04\home\dev\.ssh)"));
        QVERIFY(a == Location::fromJson(a.toJson()));
        QVERIFY(Storage::validName("工作 1.conf"));
        for (const QString &f : {"../a.conf","id_rsa","authorized_keys","a.conf\n","aux.conf","C:bad.conf","config.bak"})
            QVERIFY(!Storage::validName(f));
        for (const QString &endpoint : {"-oBad","a b","x;echo","u@-bad","a\nb"}) {
            const Location bad{Location::Remote,"~/.ssh",endpoint,0};
            QVERIFY(!bad.valid());
        }
        const Location ok{Location::Remote,"~/work dir","dev@box",2200};
        QVERIFY(ok.valid());
        QVERIFY(ok == Location::fromJson(ok.toJson()));
    }

    void local()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        roundTrip(Location::local(dir.path()));
        const Snapshot t{"Host demo\r\n\tUser dev\r\n",true};
        QCOMPARE(t.encode(t.text()),t.bytes);
        const auto loc = Location::local(dir.path());
        QVERIFY(!Storage::save(loc,"unsafe.conf",{},"-----BEGIN OPENSSH PRIVATE KEY-----").ok());
        QVERIFY(!Storage::save(loc,"unsafe.conf",{},QByteArray(50,'\0')).ok());
        QVERIFY(!Storage::save(loc,"unsafe.conf",{},QByteArray(Storage::limit+1,'X')).ok());
        QVERIFY(Storage::scan(loc).files.isEmpty());
    }

    void remoteOptions()
    {
        const Location legacy{Location::Remote,"~/.ssh","dev@server",0};
        const auto defaults = legacy.sshOptions();
        QVERIFY(!defaults.contains("-p"));
        QVERIFY(!defaults.contains("-i"));
        QVERIFY(!defaults.contains("-F"));
        QVERIFY(Location::fromJson(legacy.toJson()) == legacy);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto file = dir.filePath("SSH config with spaces");
        const auto key = dir.filePath("工作 key.pub");
        Location custom{Location::Remote,"~/sandbox","build",2201,file,key};
        QVERIFY(custom.valid());
        QVERIFY(!custom.connectionFileError().isEmpty());
        QVERIFY(!Storage::scan(custom).ok());
        const auto opts = custom.sshOptions();
        QCOMPARE(opts.value(opts.indexOf("-F")+1),file);
        QCOMPARE(opts.value(opts.indexOf("-i")+1),key);
        QCOMPARE(opts.value(opts.indexOf("-p")+1),"2201");
        QVERIFY(opts.contains("-oIdentitiesOnly=yes"));
        QVERIFY(opts.contains("-oStrictHostKeyChecking=yes"));
        QVERIFY(Location::fromJson(custom.toJson()) == custom);
        auto changed = custom;
        changed.identity.clear();
        QVERIFY(!(changed == custom));
        changed.sshConfig = "-oInvalid";
        QVERIFY(!changed.valid());
        changed.sshConfig = file + "\ninvalid";
        QVERIFY(!changed.valid());
#ifdef Q_OS_WIN
        custom.sshConfig = R"(\\wsl.localhost\Ubuntu-26.04\home\dev\.ssh\config)";
        custom.identity = R"(\\wsl$\Ubuntu-26.04\home\dev\.ssh\dev key)";
        QCOMPARE(custom.sshDistribution(),"Ubuntu-26.04");
        QVERIFY(custom.sshOptions().contains("/home/dev/.ssh/config"));
        QVERIFY(custom.sshOptions().contains("/home/dev/.ssh/dev key"));
        QVERIFY(custom.valid());
#endif
    }

    void connectionForm()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto path = temp.filePath("team config");
        QFile config(path);
        QVERIFY(config.open(QIODevice::WriteOnly));
        config.write("Host dev build\n HostName example.org\nHost * !exclude *.test\n"
                     " User guest\nHost dev\nHost \"qa\"\nMatch all\n User nobody\n");
        config.write((" IdentityFile " + temp.filePath("id_bad.PUB") + "\n").toUtf8());
        const auto sample = temp.filePath("deploy key");
        config.write((" IdentityFile \"" + sample + "\"\n").toUtf8());
        QFile pem(temp.filePath("id_team"));
        QVERIFY(pem.open(QIODevice::WriteOnly));
        pem.close();
        config.close();
        RemoteDialog dialog(nullptr,path,"build");
        dialog.setAttribute(Qt::WA_DontShowOnScreen);
        dialog.show();
        auto *port = dialog.findChild<QLineEdit *>("remotePort");
        auto *address = dialog.findChild<QComboBox *>("remoteAddress");
        auto *cfg = dialog.findChild<QLineEdit *>("remoteConfig");
        auto *identity = dialog.findChild<QLineEdit *>("remoteIdentity");
        auto *error = dialog.findChild<QLabel *>("remoteError");
        auto *use = findButton(dialog,"使用当前文件");
        auto *submit = findButton(dialog,"连接并添加");
        QVERIFY(port && address && cfg && identity && error && use && submit);
        verifyDialogFrame(&dialog);
        QVERIFY(!dialog.findChild<QSpinBox *>());
        QVERIFY(port->text().isEmpty());
        use->click();
        QCOMPARE(cfg->text(),path);
        QTRY_COMPARE(address->count(),3);
        auto *keyPicker = dialog.findChild<QComboBox *>("remoteIdentityChoices");
        QVERIFY(keyPicker && keyPicker->isEditable() && keyPicker->lineEdit()==identity);
        for (int i=0; i<keyPicker->count(); ++i) QVERIFY(!Config::publicKeyPath(keyPicker->itemText(i)));
        const int keyIndex = keyPicker->findText(QDir::toNativeSeparators(sample));
        QVERIFY(keyIndex >= 0);
        QVERIFY(keyPicker->findText(QDir::toNativeSeparators(pem.fileName())) >= 0);
        keyPicker->setCurrentIndex(keyIndex);
        QCOMPARE(identity->text(),QDir::toNativeSeparators(sample));
        identity->clear();
        QCOMPARE(address->currentText(),"build");
        address->setEditText("dev@host.example:2222");
        auto *split = findButton(dialog,"拆分填写");
        QVERIFY(split);
        split->click();
        QCOMPARE(port->text(),"2222");
        QCOMPARE(address->currentText(),"dev@host.example");
        port->clear();
        address->setEditText("dev@300.3.2.1");
        QVERIFY(error->isVisible());
        QVERIFY(address->property("invalid").toBool());
        submit->click();
        QVERIFY(submit->isEnabled());
        address->setEditText("dev@::1");
        QVERIFY(!error->isVisible());
        QCOMPARE(address->itemText(2),"qa");
        address->setCurrentIndex(2);
        QCOMPARE(address->currentText(),"qa");
        address->setCurrentIndex(1);
        QCOMPARE(address->currentText(),"build");
        const auto shots = qEnvironmentVariable("SSH_DESK_SCREENSHOTS");
        if (!shots.isEmpty()) {
            QTest::qWait(60);
            QVERIFY(dialog.grab().save(QDir(shots).filePath("connection.png")));
        }
        port->setFocus();
        QTest::keyClicks(port,"0");
        submit->click();
        QVERIFY(error->isVisible());
        QVERIFY(error->text().contains("65535"));
        port->clear();
        QTest::keyClicks(port,"65536");
        submit->click();
        QVERIFY(error->text().contains("65535"));
        port->clear();
        QTest::keyClicks(port,"22x");
        QCOMPARE(port->text(),"22");
        auto *close = dialog.findChild<QAbstractButton *>("closeWindow");
        QVERIFY(close);
        identity->setText(temp.filePath("missing.pub"));
        QVERIFY(dialog.findChild<QLabel *>("remoteHint")->text().contains("ssh-agent"));
        submit->click();
        QVERIFY(!close->isEnabled());
        close->click();
        QVERIFY(dialog.isVisible());
        QTRY_VERIFY_WITH_TIMEOUT(submit->isEnabled() && error->isVisible(),5000);
        QVERIFY(close->isEnabled());
        QVERIFY(error->text().contains("密钥文件"));
        QCOMPARE(address->currentText(),"build");
        QCOMPARE(dialog.location().port,22);
        const auto saved = dialog.location();
        QTest::mouseClick(close,Qt::LeftButton);
        QCOMPARE(dialog.result(),int(QDialog::Rejected));
        QVERIFY(!dialog.isVisible());
        RemoteDialog edited(nullptr,{},{},saved);
        QCOMPARE(edited.findChild<QLineEdit *>("remotePort")->text(),"22");
        QCOMPARE(edited.findChild<QLineEdit *>("remoteConfig")->text(),saved.sshConfig);
        QCOMPARE(edited.findChild<QLineEdit *>("remoteIdentity")->text(),saved.identity);
        QCOMPARE(edited.findChild<QComboBox *>("remoteAddress")->currentText(),saved.endpoint);
    }

    void integrated()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto subdir = dir.filePath("servers");
        QVERIFY(QDir().mkpath(subdir));
        const auto loc = Location::local(subdir);
        const QByteArray base("# 只在测试目录中使用\nHost build-box\n    HostName build.example.org\n"
                              "    User deploy\n    Port 2222\n    IdentityFile ~/.ssh/id_ed25519\n"
                              "    ProxyJump gateway\n    ServerAliveInterval 45\n\n"
                              "Host gateway\n    HostName gateway.example.org\n    User ops\n\n"
                              "Host lab-gpu\n    HostName 192.0.2.41\n    User research\n\n"
                              "Host *.internal\n    ProxyJump gateway\n");
        const auto r = Storage::save(loc,"config",{},base);
        QVERIFY2(r.ok(),qPrintable(r.error));
        QVERIFY(Storage::save(loc,"team.conf",{},"Host staging\n").ok());
        Window w(loc,false);
        w.setAttribute(Qt::WA_DontShowOnScreen);
        w.show();
        QTRY_VERIFY_WITH_TIMEOUT(!w.busy(),7000);
        auto *view = w.findChild<QListWidget *>("hosts");
        auto *source = w.findChild<QPlainTextEdit *>("sourceEdit");
        auto *hostName = w.findChild<QLineEdit *>("HostName");
        QVERIFY(view && source && hostName);
        QCOMPARE(view->count(),4);
        QCOMPARE(hostName->text(),"build.example.org");
        QVERIFY(!w.modified());
        const auto shots = qEnvironmentVariable("SSH_DESK_SCREENSHOTS");
        auto shot = [&](const QString &name) {
            if (!shots.isEmpty()) {
                QTest::qWait(120);
                QVERIFY(w.grab().save(QDir(shots).filePath(name+".png")));
            }
        };
        shot("form");
        auto *options = w.findChild<QListWidget *>("configuredOptions");
        auto *scroll = w.findChild<QScrollArea *>();
        QVERIFY(options && scroll);
        scroll->ensureWidgetVisible(options,0,10);
        shot("host-options");
        scroll->verticalScrollBar()->setValue(0);
        hostName->setFocus();
        hostName->selectAll();
        QTest::keyClicks(hostName,"new.example.net");
        QVERIFY(w.modified());
        auto *raw = findButton(w,"源文件");
        QVERIFY(raw);
        raw->click();
        QVERIFY(source->isVisible());
        QVERIFY(source->toPlainText().contains("HostName new.example.net"));
        source->undo();
        QCOMPARE(source->toPlainText().toUtf8(),base);
        source->redo();
        QVERIFY(source->toPlainText().contains("HostName new.example.net"));
        shot("source");
        auto *save = findButton(w,"保存");
        QVERIFY(save);
        save->click();
        QTRY_VERIFY_WITH_TIMEOUT(!w.busy(),7000);
        QByteArray expected = base;
        expected.replace("build.example.org","new.example.net");
        QCOMPARE(Storage::load(loc,"config").file.bytes,expected);
        QVERIFY(!w.modified());
        auto *tab = findButton(w,"主机配置");
        QVERIFY(tab);
        tab->click();
        auto *add = findButton(w,"添加主机");
        QVERIFY(add);
        add->click();
        QCOMPARE(view->count(),5);
        auto *alias = w.findChild<QLineEdit *>("Host");
        QVERIFY(alias);
        alias->selectAll();
        QTest::keyClicks(alias,"qa");
        view->setCurrentRow(1);
        QVERIFY(source->toPlainText().contains("Host qa\n"));
        save->click();
        QTRY_VERIFY_WITH_TIMEOUT(!w.busy(),7000);
        w.openLocation(Location::local(dir.path()));
        QTRY_VERIFY_WITH_TIMEOUT(!w.busy(),7000);
        QCOMPARE(view->count(),0);
        QVERIFY(!QFileInfo::exists(dir.filePath("config")));
        shot("empty");
        w.close();
    }

    void settingsAndLanguage()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto loc = Location::local(temp.path());
        const QByteArray config("Host build\n    HostName dev.example.org\n    User dev\n    Port 2222\n"
                                "    IdentityFile ~/.ssh/id_ed25519\n    ProxyJump gateway\n\n"
                                "Host gateway\n    HostName gateway.example.org\n    User admin\n");
        QVERIFY(Storage::save(loc,"config",{},config).ok());
        const auto shots = qEnvironmentVariable("SSH_DESK_SCREENSHOTS");
        auto capture = [&](QWidget *w, const QString &name) {
            if (shots.isEmpty()) return;
            QTest::qWait(90);
            QVERIFY(w->grab().save(QDir(shots).filePath(name+".png")));
        };
        Preferences defaults;
        defaults.language = "zh_CN";
        QVERIFY(defaults.save());
        QCOMPARE(Preferences::load().language,"zh_CN");
        QCOMPARE(Preferences::load().theme,"system");
        Window w(loc,true);
        w.setAttribute(Qt::WA_DontShowOnScreen);
        w.show();
        QTRY_VERIFY_WITH_TIMEOUT(!w.busy(),7000);
        auto *settings = findButton(w,"设置");
        auto *host = w.findChild<QLineEdit *>("HostName");
        auto *editor = w.findChild<QPlainTextEdit *>("sourceEdit");
        auto *gutter = w.findChild<QWidget *>("sourceGutter");
        QVERIFY(settings && host && editor && gutter);
        QVERIFY(!w.findChild<QLabel *>("railNote"));
        QCOMPARE(host->accessibleName(),"主机地址");
        host->selectAll();
        QTest::keyClicks(host,"changed.example.net");
        QVERIFY(w.modified());
        auto open = [&](const std::function<void(QWidget *)> &test) {
            bool opened = false;
            QTimer::singleShot(0,&w,[&] {
                auto *d = QApplication::activeModalWidget();
                if (!d) return;
                opened = d->objectName() == "preferences";
                if (opened) test(d);
                if (d->isVisible()) d->close();
            });
            settings->click();
            QVERIFY(opened);
        };
        open([&](QWidget *d) {
            auto *language = d->findChild<QComboBox *>("uiLanguage");
            auto *view = d->findChild<QComboBox *>("defaultView");
            auto *font = d->findChild<QComboBox *>("sourceFont");
            auto *lines = d->findChild<QCheckBox *>("lineNumbers");
            auto *apply = findButton(*d,"应用");
            QVERIFY(language && view && font && lines && apply);
            QCOMPARE(language->currentData().toString(),"zh_CN");
            QCOMPARE(font->currentData().toInt(),15);
            QVERIFY(lines->isChecked());
            verifyDialogFrame(d);
            auto *light = findButton(*d,"浅色");
            auto *dark = findButton(*d,"深色");
            auto *system = findButton(*d,"跟随系统");
            QVERIFY(light && dark && system && system->isChecked());
            QTest::mouseClick(light,Qt::LeftButton);
            QVERIFY(!Design::isDark());
            capture(d,"settings-zh");
            QTest::mouseClick(dark,Qt::LeftButton);
            QVERIFY(Design::isDark());
            QVERIFY(qApp->palette().color(QPalette::Window).lightness()<100);
            QCOMPARE(Preferences::load().theme,"system");
            capture(d,"settings-dark");
            capture(&w,"main-dark");
            RemoteDialog sample(d,{},{});
            sample.setAttribute(Qt::WA_DontShowOnScreen);
            sample.show();
            capture(&sample,"connect-dark");
            QTest::keyClick(&sample,Qt::Key_Escape);
            QVERIFY(!sample.isVisible());
            language->setCurrentIndex(language->findData("en"));
            view->setCurrentIndex(1);
            font->setCurrentIndex(font->findData(18));
            lines->setChecked(false);
            apply->click();
        });
        QTRY_COMPARE(settings->text(),"Settings");
        QVERIFY(findButton(w,"Save"));
        QCOMPARE(host->text(),"changed.example.net");
        QVERIFY(w.modified());
        QCOMPARE(host->accessibleName(),"Address");
        QCOMPARE(w.findChild<QAbstractButton *>("closeWindow")->accessibleName(),"Close");
        QVERIFY(Config::check("Host broken\n Port 0\n").contains("line 2"));
        QVERIFY(Storage::scan(Location{}).error.contains("Invalid folder"));
        QCOMPARE(Preferences::load().language,"en");
        QVERIFY(Preferences::load().sourceFirst);
        QCOMPARE(Preferences::load().theme,"dark");
        QVERIFY(Design::isDark());
        QVERIFY(host->isVisible());
        capture(&w,"form-en");
        auto *toggle = findButton(w,"Source");
        QVERIFY(toggle);
        toggle->click();
        QVERIFY(editor->isVisible());
        QVERIFY(!gutter->isVisible());
        QCOMPARE(editor->font().pixelSize(),18);
        QVERIFY(editor->toPlainText().contains("changed.example.net"));
        const auto editPosition = editor->textCursor().position();
        capture(&w,"source-dark");
        open([&](QWidget *d) {
            auto *light = findButton(*d,"Light");
            auto *close = d->findChild<QAbstractButton *>("closeWindow");
            QVERIFY(light && close);
            light->click();
            QVERIFY(!Design::isDark());
            QTest::mouseClick(close,Qt::LeftButton);
        });
        QVERIFY(Design::isDark());
        QCOMPARE(Preferences::load().theme,"dark");
        open([&](QWidget *d) {
            auto *light = findButton(*d,"Light");
            QVERIFY(light);
            light->click();
            QTest::keyClick(d,Qt::Key_Escape);
        });
        QVERIFY(Design::isDark());
        open([&](QWidget *d) {
            auto *reset = findButton(*d,"Reset");
            auto *cancel = findButton(*d,"Cancel");
            QVERIFY(reset && cancel);
            auto *dark = findButton(*d,"Dark");
            QVERIFY(dark && dark->isChecked());
            capture(d,"settings-en");
            reset->click();
            QCOMPARE(d->findChild<QComboBox *>("uiLanguage")->currentData().toString(),"system");
            cancel->click();
        });
        QCOMPARE(Preferences::load().fontSize,18);
        QCOMPARE(Preferences::load().language,"en");
        RemoteDialog remote(nullptr,{},{});
        remote.setAttribute(Qt::WA_DontShowOnScreen);
        remote.show();
        QVERIFY(findButton(remote,"Connect and add"));
        QCOMPARE(remote.findChild<QLineEdit *>("remotePort")->placeholderText(),"Auto");
        capture(&remote,"remote-en");
        remote.reject();
        // Read back persisted settings in a fresh main window.
        {
            Design::setTheme("light");
            Window other(loc,true);
            QVERIFY(Design::isDark());
            other.setAttribute(Qt::WA_DontShowOnScreen);
            other.show();
            QTRY_VERIFY_WITH_TIMEOUT(!other.busy(),7000);
            QVERIFY(findButton(other,"Settings"));
            auto *reopened = other.findChild<QPlainTextEdit *>("sourceEdit");
            QVERIFY(reopened && reopened->isVisible());
            QCOMPARE(reopened->font().pixelSize(),18);
            QVERIFY(!other.findChild<QWidget *>("sourceGutter")->isVisible());
            QCOMPARE(reopened->toPlainText().toUtf8(),config);
            other.close();
        }
        open([&](QWidget *d) {
            auto *reset = findButton(*d,"Reset");
            auto *apply = findButton(*d,"Apply");
            QVERIFY(reset && apply);
            reset->click();
            auto *language = d->findChild<QComboBox *>("uiLanguage");
            language->setCurrentIndex(language->findData("zh_CN"));
            apply->click();
        });
        QTRY_COMPARE(settings->text(),"设置");
        QCOMPARE(Preferences::load().theme,"system");
        QVERIFY(gutter->isVisible());
        QCOMPARE(editor->font().pixelSize(),15);
        QCOMPARE(editor->textCursor().position(),editPosition);
        QVERIFY(editor->document()->isUndoAvailable());
        editor->undo();
        QCOMPARE(editor->toPlainText().toUtf8(),config);
        QVERIFY(!w.modified());
        QCOMPARE(Storage::load(loc,"config").file.bytes,config);
        w.close();
    }

    void applicationPrompts()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto loc = Location::local(temp.path());
        const QByteArray initial = "Host build\n    HostName build.example.org\n";
        QVERIFY(Storage::save(loc,"config",{},initial).ok());
        Design::setTheme("light");
        Window win(loc,false);
        win.setAttribute(Qt::WA_DontShowOnScreen);
        win.show();
        QTRY_VERIFY_WITH_TIMEOUT(!win.busy(),7000);
        const auto shots = qEnvironmentVariable("SSH_DESK_SCREENSHOTS");
        auto shot = [&](QWidget *dialog, const QString &name) {
            if (!shots.isEmpty()) {
                QTest::qWait(60);
                QVERIFY(dialog->grab().save(QDir(shots).filePath(name+".png")));
            }
        };
        auto action = [&](const QString &name) -> QPushButton * {
            for (auto *b : win.findChildren<QPushButton *>())
                if (b->accessibleName() == name) return b;
            return nullptr;
        };
        auto prompt = [&](const QString &id, const std::function<void()> &trigger,
                          const std::function<void(QWidget *)> &handle) {
            bool found = false;
            QObject lifetime;
            QTimer::singleShot(0,&lifetime,[&] {
                auto *d = QApplication::activeModalWidget();
                if (!d) return;
                found = d->objectName() == id;
                if (found) {
                    verifyDialogFrame(d);
                    handle(d);
                }
                if (d->isVisible()) d->close();
            });
            trigger();
            QVERIFY2(found,qPrintable(id));
        };
        auto *add = action("新建配置文件");
        auto *del = action("删除这条 Host 规则");
        auto *hosts = win.findChild<QListWidget *>("hosts");
        auto *files = win.findChild<QListWidget *>("files");
        auto *editor = win.findChild<QPlainTextEdit *>("sourceEdit");
        QVERIFY(add && del && hosts && files && editor);
        prompt("newFilePrompt",[&]{ add->click(); },[&](QWidget *d) {
            auto *name = d->findChild<QLineEdit *>("newFileName");
            auto *submit = findButton(*d,"新建");
            QVERIFY(name && submit);
            QCOMPARE(name->text(),"hosts.conf");
            name->setText("config");
            QCOMPARE(submit->text(),"打开");
            name->setText("../bad.conf");
            submit->click();
            QVERIFY(d->isVisible() && name->property("invalid").toBool());
            QCOMPARE(name->text(),"../bad.conf");
            shot(d,"prompt-invalid");
            name->setText("team");
            QVERIFY(!name->property("invalid").toBool());
            shot(d,"prompt-create");
            QTest::keyClick(name,Qt::Key_Return);
            QVERIFY(!d->isVisible());
        });
        QVERIFY(win.modified());
        QCOMPARE(files->currentItem()->text(),"team.conf");
        QVERIFY(!Storage::load(loc,"team.conf").file.exists);
        auto switchFile = [&]{files->setCurrentRow(0);};
        prompt("unsavedPrompt",switchFile,[&](QWidget *d) {
            shot(d,"prompt-unsaved");
            auto *close = d->findChild<QAbstractButton *>("closeWindow");
            QVERIFY(close);
            close->click();
        });
        QCOMPARE(files->currentItem()->text(),"team.conf");
        QVERIFY(win.modified());
        prompt("unsavedPrompt",switchFile,[&](QWidget *d) { QTest::keyClick(d,Qt::Key_Escape); });
        QVERIFY(win.modified());
        prompt("unsavedPrompt",switchFile,[&](QWidget *d) {
            auto *save = findButton(*d,"保存");
            QVERIFY(save && save->isDefault());
            save->click();
        });
        QTRY_VERIFY_WITH_TIMEOUT(!win.busy(),7000);
        QVERIFY(Storage::load(loc,"team.conf").file.exists);
        QCOMPARE(files->currentItem()->text(),"config");
        QCOMPARE(hosts->count(),1);
        Design::setTheme("dark");
        auto deleteHost = [&]{ del->click(); };
        prompt("deleteHostPrompt",deleteHost,[&](QWidget *d) {
            auto *cancel = findButton(*d,"取消");
            QVERIFY(cancel && cancel->isDefault());
            shot(d,"prompt-delete");
            QTest::keyClick(d,Qt::Key_Return);
            QVERIFY(!d->isVisible());
        });
        QCOMPARE(hosts->count(),1);
        QVERIFY(!win.modified());
        prompt("deleteHostPrompt",deleteHost,[&](QWidget *d) {
            auto *remove = findButton(*d,"删除");
            QVERIFY(remove);
            remove->click();
        });
        QCOMPARE(hosts->count(),0);
        QVERIFY(win.modified());
        QCOMPARE(Storage::load(loc,"config").file.bytes,initial);
        auto *source = findButton(win,"源文件");
        auto *save = findButton(win,"保存");
        QVERIFY(source && save);
        source->click();
        editor->insertPlainText("Host build\n    Port 70000\n");
        prompt("warningPrompt",[&]{save->click();},[&](QWidget *d) {
            auto *message = d->findChild<QLabel *>("promptMessage");
            QVERIFY(message && message->text().contains("65535"));
            shot(d,"prompt-warning");
            QTest::keyClick(d,Qt::Key_Escape);
        });
        QVERIFY(win.modified());
        QCOMPARE(Storage::load(loc,"config").file.bytes,initial);
        prompt("unsavedPrompt",[&]{files->setCurrentRow(1);},[&](QWidget *d) {
            auto *discard = findButton(*d,"不保存");
            QVERIFY(discard);
            discard->click();
        });
        QTRY_VERIFY_WITH_TIMEOUT(!win.busy(),7000);
        QVERIFY(!win.modified());
        QCOMPARE(Storage::load(loc,"config").file.bytes,initial);
        const auto other = Location::local(temp.filePath("team"));
        QVERIFY(QDir().mkpath(other.path));
        QVERIFY(Storage::save(other,"config",{},initial).ok());
        win.openLocation(other);
        QTRY_VERIFY_WITH_TIMEOUT(!win.busy(),7000);
        auto *removeFolder = action("从列表移除，保留磁盘文件");
        QVERIFY(removeFolder && removeFolder->isVisible());
        prompt("removeFolderPrompt",[&]{removeFolder->click();},[&](QWidget *d) {
            auto *remove = findButton(*d,"移除");
            QVERIFY(remove && !remove->isDefault());
            remove->click();
        });
        QTRY_VERIFY_WITH_TIMEOUT(!win.busy(),7000);
        QCOMPARE(win.findChild<QListWidget *>("locations")->count(),1);
        QCOMPARE(Storage::load(other,"config").file.bytes,initial);
        Preferences en;
        en.language = "en";
        en.applyLanguage();
        const auto literal = QString("<b>error</b>\n") + QString(800,'x');
        prompt("warningPrompt",[&]{Prompts::warning(&win,Desk::tr("Operation failed"),literal);},[&](QWidget *d) {
            auto *details = d->findChild<QPlainTextEdit *>("promptDetails");
            QVERIFY(details && details->isReadOnly());
            QCOMPARE(details->toPlainText(),literal);
            QCOMPARE(d->windowTitle(),"Operation failed");
            auto *ok = findButton(*d,"OK");
            QVERIFY(ok);
            ok->click();
        });
        win.close();
        en.language = "zh_CN";
        en.applyLanguage();
        Design::setTheme("system");
    }

    void systemTheme()
    {
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        // Exercise the same signal as the platform plugin without changing
        // the desktop theme of the user running the test.
        const bool original = Design::isDark();
        auto notify = [](Qt::ColorScheme value) {
            QGuiApplication::styleHints()->colorSchemeChanged(value);
            QCoreApplication::processEvents();
        };
        Design::setTheme("system");
        notify(Qt::ColorScheme::Dark);
        QVERIFY(Design::isDark());
        notify(Qt::ColorScheme::Light);
        QVERIFY(!Design::isDark());
        Design::setTheme("light");
        notify(Qt::ColorScheme::Dark);
        QVERIFY(!Design::isDark());
        Design::setTheme("system");
        QVERIFY(Design::isDark());
        Design::setTheme("dark");
        notify(Qt::ColorScheme::Light);
        QVERIFY(Design::isDark());
        Design::setTheme("system");
        QVERIFY(!Design::isDark());
        notify(original ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
#endif
    }

    void titleControls()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        Window win(Location::local(temp.path()),false);
        win.setAttribute(Qt::WA_DontShowOnScreen);
        win.show();
        QTRY_VERIFY_WITH_TIMEOUT(!win.busy(),7000);
        QVERIFY(win.windowFlags().testFlag(Qt::FramelessWindowHint));
        auto *bar = win.findChild<QWidget *>("titleBar");
        auto *small = win.findChild<QAbstractButton *>("minimizeWindow");
        auto *large = win.findChild<QAbstractButton *>("maximizeWindow");
        auto *close = win.findChild<QAbstractButton *>("closeWindow");
        QVERIFY(bar && small && large && close);
#ifdef Q_OS_WIN
        if (QApplication::platformName()=="windows") {
            auto hwnd = reinterpret_cast<HWND>(win.winId());
            auto physical = [&](QPoint p) {
                const auto q = p * win.devicePixelRatioF();
                return POINT{q.x(),q.y()};
            };
            auto screenPosition = [&](QPoint p) {
                auto pos = physical(p);
                ClientToScreen(hwnd,&pos);
                return MAKELPARAM(pos.x,pos.y);
            };
            auto hit = [&](QPoint p) {
                return int(SendMessageW(hwnd,WM_NCHITTEST,0,screenPosition(p)));
            };
            const QPoint center = large->mapTo(&win,large->rect().center());
            const QPoint drag(win.width()/2,20);
            QCOMPARE(hit(center),HTMAXBUTTON);
            QCOMPARE(hit(drag),HTCAPTION);
            QCOMPARE(hit({1,1}),HTTOPLEFT);
            QCOMPARE(hit({win.width()-2,win.height()-2}),HTBOTTOMRIGHT);
            QCOMPARE(hit(close->mapTo(&win,close->rect().center())),HTCLIENT);
            QCOMPARE(hit(small->mapTo(&win,small->rect().center())),HTCLIENT);
            SendMessageW(hwnd,WM_NCLBUTTONDBLCLK,HTCAPTION,screenPosition(drag));
            QTRY_VERIFY(win.isMaximized());
            win.showNormal();
            QTRY_VERIFY(!win.isMaximized());
            const auto pos = physical(center);
            SendMessageW(hwnd,WM_NCLBUTTONDOWN,HTMAXBUTTON,screenPosition(center));
            SendMessageW(hwnd,WM_LBUTTONUP,0,MAKELPARAM(pos.x,pos.y));
            QTRY_VERIFY_WITH_TIMEOUT(win.isMaximized(),1200);
            win.showNormal();
        }
#endif
        large->click();
        QTRY_VERIFY(win.isMaximized());
        large->click();
        QTRY_VERIFY(!win.isMaximized());
        QTest::mouseDClick(bar,Qt::LeftButton);
        QTRY_VERIFY(win.isMaximized());
        win.showNormal();
        small->click();
        QTRY_VERIFY(win.isMinimized());
        win.showNormal();
        close->click();
        QTRY_VERIFY(!win.isVisible());
    }

    void wsl()
    {
        const auto path = qEnvironmentVariable("SSH_DESK_WSL_TEST_DIR");
        if (path.isEmpty()) QSKIP("Set SSH_DESK_WSL_TEST_DIR to an isolated, disposable WSL directory");
        auto loc = Location::local(path);
        QCOMPARE(loc.type,Location::Wsl);
        roundTrip(loc);
        // Select a new file in a disposable WSL directory from the same
        // window used for local files, edit the form, save and reload.
        const auto name = "ui-" + QUuid::createUuid().toString(QUuid::Id128) + ".conf";
        auto created = Storage::save(loc,name,{},"Host build\n    User guest\n    ServerAliveInterval 15\n");
        QVERIFY2(created.ok(),qPrintable(created.error));
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        Window win(Location::local(temp.path()),false);
        win.setAttribute(Qt::WA_DontShowOnScreen);
        win.show();
        QTRY_VERIFY_WITH_TIMEOUT(!win.busy(),7000);
        win.openLocation(loc,name);
        QTRY_VERIFY_WITH_TIMEOUT(!win.busy(),30000);
        auto *user = win.findChild<QLineEdit *>("User");
        QVERIFY(user);
        QCOMPARE(user->text(),"guest");
        auto *keyOptions = win.findChild<QComboBox *>("hostIdentity");
        QVERIFY(keyOptions);
        if (qEnvironmentVariableIsSet("SSH_DESK_WSL_TEST_KEY"))
            QVERIFY(keyOptions->findText(loc.path + "/id_deploy") >= 0);
        user->selectAll();
        QTest::keyClicks(user,"developer");
        auto *save = findButton(win,"保存");
        QVERIFY(save);
        save->click();
        QTRY_VERIFY_WITH_TIMEOUT(!win.busy(),30000);
        QVERIFY(!win.modified());
        win.openLocation(loc,name);
        QTRY_VERIFY_WITH_TIMEOUT(!win.busy(),30000);
        QCOMPARE(user->text(),"developer");
        QCOMPARE(Storage::load(loc,name).file.bytes,
                 QByteArray("Host build\n    User developer\n    ServerAliveInterval 15\n"));
        for (int i=0; i<keyOptions->count(); ++i)
            QVERIFY(!Config::publicKeyPath(keyOptions->itemText(i)));
        auto *connectButton = findButton(win,"添加 SSH 远程目录");
        QVERIFY(connectButton);
        QString selectedConfig, selectedAlias;
        int aliasCount = 0;
        QTimer::singleShot(0,&win,[&] {
            auto *dialog = QApplication::activeModalWidget();
            if (!dialog) return;
            auto *use = findButton(*dialog,"使用当前文件");
            if (use) {
                use->click();
                auto *options = dialog->findChild<QComboBox *>("remoteAddress");
                selectedConfig = dialog->findChild<QLineEdit *>("remoteConfig")->text();
                for (int i=0; i<100 && !options->count(); ++i) QTest::qWait(50);
                aliasCount = options->count();
                selectedAlias = options->currentText();
            }
            dialog->close();
        });
        connectButton->click();
        QCOMPARE(selectedConfig,loc.displayPath() + "\\" + name);
        QCOMPARE(selectedAlias,"build");
        QCOMPARE(aliasCount,1);
        win.close();
    }

    void remote()
    {
        const auto path = qEnvironmentVariable("SSH_DESK_REMOTE_TEST_DIR");
        if (path.isEmpty() || qEnvironmentVariable("SSH_DESK_ALLOW_REMOTE_TEST") != "1")
            QSKIP("Remote connections are disabled by default");
        const Location loc{Location::Remote,path,qEnvironmentVariable("SSH_DESK_TEST_HOST"),
                           qEnvironmentVariableIntValue("SSH_DESK_TEST_PORT"),
                           qEnvironmentVariable("SSH_DESK_TEST_CONFIG"),
                           qEnvironmentVariable("SSH_DESK_TEST_IDENTITY")};
        roundTrip(Location::fromJson(loc.toJson()));
        if (QTest::currentTestFailed()) return;
        RemoteDialog dialog(nullptr,{},{},loc);
        dialog.setAttribute(Qt::WA_DontShowOnScreen);
        dialog.show();
        auto *button = findButton(dialog,"连接并打开");
        QVERIFY(button);
        button->click();
        QTRY_VERIFY_WITH_TIMEOUT(dialog.result()==QDialog::Accepted || button->isEnabled(),60000);
        QVERIFY2(dialog.result()==QDialog::Accepted,qPrintable(dialog.listing().error));
        QCOMPARE(dialog.location().port,loc.port);
        QCOMPARE(dialog.location().endpoint,loc.endpoint);
        QVERIFY(!dialog.listing().files.isEmpty());
        if (qEnvironmentVariableIsSet("SSH_DESK_REMOTE_TEST_KEY"))
            QVERIFY(dialog.listing().identities.contains(path + "/id_remote"));
    }
};

QTEST_MAIN(Tests)
#include "test.moc"
