// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#include "remote.h"
#include "preferences.h"

#include "config.h"
#include "design.h"
#include "picker.h"

#include <QComboBox>
#include <QCompleter>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include "values.h"
#include <QSet>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <QtConcurrentRun>
#include <utility>

namespace {
QString clientFile(const QString &text)
{
    QString path = QDir::fromNativeSeparators(text.trimmed());
    if (path.isEmpty()) return {};
    if (path.startsWith("~/")) path.replace(0,1,QDir::homePath());
    // Preserve WSL's UNC prefix when converting between the text field,
    // storage and the ssh client.
    return Location::local(path).displayPath();
}

QStringList aliases(const QString &path, QStringList &paths)
{
    // Listing names is intentionally passive: no ssh -G, Match exec or
    // Include expansion. OpenSSH handles those only on an explicit connect.
    if (path.isEmpty()) return {};
    QFile input(path);
    const QFileInfo info(input);
    if (!info.isAbsolute() || !info.isFile() || info.size() > Storage::limit ||
        !input.open(QIODevice::ReadOnly)) return {};
    const auto data = input.read(Storage::limit+1);
    if (data.size() > Storage::limit || !data.isValidUtf8() || data.contains('\0') ||
        data.contains("PRIVATE KEY-----")) return {};
    QStringList names;
    QSet<QString> seen;
    for (const auto &host : Config::hosts(QString::fromUtf8(data),false,&paths)) {
        for (auto name : host.values[Config::Alias].simplified().split(' ',Qt::SkipEmptyParts)) {
            if (name.size() >= 2 && name.startsWith('"') && name.endsWith('"'))
                name = name.mid(1,name.size()-2);
            if (!Config::simpleAlias(name) || seen.contains(name)) continue;
            seen.insert(name);
            names << name;
        }
    }
    return names;
}
}

RemoteDialog::RemoteDialog(QWidget *parent, const QString &currentFile, const QString &currentAlias,
                           const Location &existing)
    : DialogFrame(parent,existing.type == Location::Remote ? Desk::tr("Edit remote connection")
                                                          : Desk::tr("Connect to remote folder"),Design::Server),
      availableFile(currentFile), availableAlias(currentAlias),
      editing(existing.type == Location::Remote)
{
    using namespace Design;
    setMinimumWidth(560);
    auto *outer = body();
    outer->setSpacing(14);
    form = new QWidget;
    auto *layout = new QVBoxLayout(form);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(7);
    configPath = fileRow(layout,true);
    layout->addSpacing(5);

    auto *connection = new QGridLayout;
    connection->setHorizontalSpacing(14);
    connection->setVerticalSpacing(7);
    connection->setColumnStretch(0,1);
    auto *loginCaption = new QHBoxLayout;
    loginCaption->setSpacing(8);
    loginCaption->addWidget(label(Desk::tr("Destination"),"field"));
    count = label("","hint");
    loginCaption->addWidget(count);
    loginCaption->addStretch();
    split = button(Desk::tr("Split address"),Sliders,"accent");
    split->setFixedHeight(24);
    split->hide();
    loginCaption->addWidget(split);
    connection->addLayout(loginCaption,0,0);
    connection->addWidget(label(Desk::tr("Port"),"field"),0,1);
    address = choice();
    address->setObjectName("remoteAddress");
    address->setAccessibleName(Desk::tr("Destination or host alias"));
    address->setEditable(true);
    address->setInsertPolicy(QComboBox::NoInsert);
    address->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    address->setMinimumContentsLength(12);
    address->setMaxVisibleItems(9);
    address->lineEdit()->setPlaceholderText(Desk::tr("user@host or SSH alias"));
    address->completer()->setCompletionMode(QCompleter::PopupCompletion);
    address->completer()->setCaseSensitivity(Qt::CaseInsensitive);
    port = new QLineEdit;
    port->setObjectName("remotePort");
    port->setAccessibleName(Desk::tr("Port"));
    port->setFixedWidth(112);
    port->setPlaceholderText(Desk::tr("Auto"));
    port->setToolTip(Desk::tr("Leave blank to inherit the SSH port, or enter 1–65535."));
    restrictDigits(port,ValueRules::forKey("Port").digitPattern());
    connection->addWidget(address,1,0);
    connection->addWidget(port,1,1);
    layout->addLayout(connection);
    layout->addSpacing(5);
    layout->addWidget(label(Desk::tr("Remote folder"),"field"));
    directory = new QLineEdit("~/.ssh");
    directory->setObjectName("remoteDirectory");
    directory->setAccessibleName(Desk::tr("Remote folder"));
    layout->addWidget(directory);
    layout->addSpacing(5);
    keyPath = fileRow(layout,false);
    hint = label("","hint");
    hint->setObjectName("remoteHint");
    hint->setWordWrap(true);
    hint->setMinimumHeight(36);
    layout->addWidget(hint);
    outer->addWidget(form);
    error = label("","error");
    error->setObjectName("remoteError");
    error->setWordWrap(true);
    error->setTextInteractionFlags(Qt::TextSelectableByMouse);
    error->hide();
    outer->addWidget(error);
    outer->addWidget(line());
    auto *buttons = new QHBoxLayout;
    cancel = button(Desk::tr("Cancel"),Close,"quiet");
    submit = button(editing ? Desk::tr("Connect and open") : Desk::tr("Connect and add"),Link,"primary");
    // A Return used to accept an alias or complete a path is not a request
    // to start a connection. Only activating the connect button starts I/O.
    submit->setDefault(false);
    buttons->addWidget(label(Desk::tr("Only the key path is saved."),"hint"));
    buttons->addStretch();
    buttons->addWidget(cancel);
    buttons->addWidget(submit);
    outer->addLayout(buttons);

    if (editing) {
        configPath->setText(existing.sshConfig);
        keyPath->setText(existing.identity);
        address->setEditText(existing.endpoint);
        if (existing.port) port->setText(QString::number(existing.port));
        directory->setText(existing.path);
    }
    updateAliases();
    updateHint();
    connect(configPath,&QLineEdit::editingFinished,this,&RemoteDialog::updateAliases);
    connect(configPath,&QLineEdit::textChanged,this,[this](const QString &s) {
        if (s.isEmpty()) updateAliases();
        updateHint();
    });
    connect(keyPath,&QLineEdit::textChanged,this,&RemoteDialog::updateHint);
    connect(address,&QComboBox::editTextChanged,this,[this]{ checkDestination(); });
    connect(port,&QLineEdit::textChanged,this,[this]{ checkDestination(); });
    connect(split,&QPushButton::clicked,this,[this] {
        const auto parts = ValueRules::splitLogin(address->currentText());
        if (parts.host.isEmpty()) return;
        if (port->text().isEmpty()) port->setText(parts.port);
        address->setEditText((parts.user.isEmpty() ? "" : parts.user+"@") + parts.host);
    });
    checkDestination();
    connect(cancel,&QPushButton::clicked,this,&RemoteDialog::reject);
    connect(submit,&QPushButton::clicked,this,&RemoteDialog::connectNow);
    address->setFocus();
}

QLineEdit *RemoteDialog::fileRow(QVBoxLayout *layout, bool config)
{
    using namespace Design;
    auto *caption = new QHBoxLayout;
    caption->setSpacing(8);
    caption->addWidget(label(config ? Desk::tr("SSH config file") : Desk::tr("SSH key"),"field"));
    caption->addWidget(label(config ? Desk::tr("Optional") : Desk::tr("Private or public key · Optional"),"hint"));
    caption->addStretch();
    if (!config) identities = editableChoice("remoteIdentityChoices");
    auto *input = config ? new QLineEdit : identities->lineEdit();
    if (!config) identities->setAccessibleName(Desk::tr("SSH key"));
    input->setAccessibleName(config ? Desk::tr("SSH config file") : Desk::tr("SSH key"));
    input->setObjectName(config ? "remoteConfig" : "remoteIdentity");
    input->setClearButtonEnabled(true);
    input->setPlaceholderText(config ? Desk::tr("Defaults to ~/.ssh/config") : Desk::tr("Use key from config or SSH agent"));
    input->setToolTip(config ? Desk::tr("Choose a trusted client config. SSH reads the saved file when connecting.")
                             : Desk::tr("Select a private key or the .pub file for a key loaded in the SSH agent."));
    if (config && !availableFile.isEmpty()) {
        auto *use = button(Desk::tr("Use current file"),File,"accent",Desk::tr("Use the saved version of the current file"));
        use->setFixedHeight(26);
        caption->addWidget(use);
        connect(use,&QPushButton::clicked,this,[this,input] {
            input->setText(availableFile);
            updateAliases();
            if (!availableAlias.isEmpty()) address->setEditText(availableAlias);
        });
    }
    layout->addLayout(caption);
    auto *row = new QHBoxLayout;
    auto *browse = button(Desk::tr("Browse"),Folder,"normal",config ? Desk::tr("Select an SSH config file") : Desk::tr("Select a private or public key"));
    if (config) row->addWidget(input,1);
    else row->addWidget(identities,1);
    row->addWidget(browse);
    layout->addLayout(row);
    connect(browse,&QPushButton::clicked,this,[this,input,config] {
        auto start = clientFile(input->text());
        if (start.isEmpty() && !config) start = clientFile(configPath->text());
        if (start.isEmpty()) start = availableFile;
        start = start.isEmpty() ? QDir::home().filePath(".ssh") : QFileInfo(start).absolutePath();
        const auto file = pickClientFile(this,start,config ? ClientFile::Config : ClientFile::Identity);
        if (file.isEmpty()) return;
        input->setText(QDir::toNativeSeparators(file));
        if (config) updateAliases();
    });
    return input;
}

void RemoteDialog::updateAliases()
{
    const auto path = clientFile(configPath->text());
    auto display = [this](const QStringList &names) {
        const auto previous = address->currentText();
        const QSignalBlocker block(address);
        address->clear();
        address->addItems(names);
        address->setCurrentIndex(-1);
        address->setEditText(previous);
        count->setText(names.isEmpty() ? QString() : names.size() == 1 ? Desk::tr("1 alias")
                                                               : Desk::tr("%1 aliases").arg(names.size()));
    };
    display({});
    Design::setChoices(identities,{});
    if (!path.isEmpty()) count->setText(Desk::tr("Reading aliases…"));
    // Accessing a sleeping WSL distribution or network share can take time.
    // Keep typing responsive and ignore results for a file the user replaced.
    using Suggestions = std::pair<QStringList,QStringList>;
    auto *watcher = new QFutureWatcher<Suggestions>(this);
    connect(watcher,&QFutureWatcher<Suggestions>::finished,this,[this,path,watcher,display] {
        watcher->deleteLater();
        if (clientFile(configPath->text()) != path) return;
        auto [names,keys] = watcher->result();
        if (!keyPath->text().isEmpty() && !Config::publicKeyPath(keyPath->text())
            && !keys.contains(keyPath->text())) keys.prepend(keyPath->text());
        Design::setChoices(identities,keys);
        display(names);
        if (!path.isEmpty() && names.isEmpty()) count->setText(Desk::tr("Enter a destination or alias"));
    });
    watcher->setFuture(QtConcurrent::run([path] {
        QStringList keys, references;
        const auto names = aliases(path,references);
        const auto folder = path.isEmpty() ? Location::home() : Location::local(QFileInfo(path).absolutePath());
        // An explicit WSL config uses Linux paths. Never offer a Windows home key for it.
        auto candidates = Storage::scan(folder).identities;
        if (folder.type == Location::Local && !folder.isHome())
            candidates << Storage::scan(Location::home()).identities;
        for (auto key : references) {
            key = Config::identityPath(key);
            if (key.compare("none",Qt::CaseInsensitive) && !key.contains('%') && !key.contains('$'))
                candidates << key;
        }
        for (const auto &key : std::as_const(candidates)) {
            if (folder.type == Location::Wsl) {
                if (key.startsWith('/')) keys << Location{Location::Wsl,key,folder.endpoint}.displayPath();
            } else if (key.startsWith("~/") || QDir::isAbsolutePath(key)) {
                keys << clientFile(key);
            }
        }
        keys.removeDuplicates();
        return Suggestions{names,keys};
    }));
}

void RemoteDialog::updateHint()
{
    const auto key = keyPath->text().trimmed();
    const Location loc{Location::Remote,{}, {},0,configPath->text().trimmed(),key};
    QString text;
    if (key.endsWith(".pub",Qt::CaseInsensitive))
        text = Desk::tr("Load the matching private key into ssh-agent. Password prompts are disabled.");
    else if (!key.isEmpty())
        text = Desk::tr("Load encrypted keys into ssh-agent first. Password prompts are disabled.");
    else
        text = Desk::tr("Use a trusted config. Password prompts are disabled. Verify the host key in a terminal before first use.");
    const auto distro = loc.sshDistribution();
    if (!distro.isEmpty()) text.prepend(Desk::tr("SSH via %1").arg(distro) + "  ·  ");
    hint->setText(text);
}

void RemoteDialog::setBusy(bool busy)
{
    connecting = busy;
    closeButton->setEnabled(!busy);
    form->setEnabled(!busy);
    submit->setEnabled(!busy);
    cancel->setEnabled(!busy);
    submit->setText(busy ? Desk::tr("Connecting…") : editing ? Desk::tr("Connect and open") : Desk::tr("Connect and add"));
}

void RemoteDialog::reject()
{
    if (!connecting) QDialog::reject();
}

bool RemoteDialog::checkDestination(bool required)
{
    const auto login = address->currentText().trimmed();
    const auto value = port->text();
    const bool badHost = (required || !login.isEmpty()) && !ValueRules::destination(login);
    const auto parts = badHost ? ValueRules::splitLogin(login) : ValueRules::Login{};
    const bool canSplit = !parts.host.isEmpty() && (value.isEmpty() || parts.port.isEmpty() || parts.port == value)
        && ValueRules::destination((parts.user.isEmpty() ? "" : parts.user+"@") + parts.host);
    split->setVisible(canSplit);
    const bool badPort = !value.isEmpty() && !ValueRules::forKey("Port").error(value).isEmpty();
    Design::markInvalid(address,badHost);
    Design::markInvalid(port,badPort);
    if (badPort) error->setText(Desk::tr("Leave the port blank or enter an integer from 1 to 65535."));
    else if (canSplit) error->setText(Desk::tr("Use Split address to separate the destination and port."));
    else if (badHost) error->setText(Desk::tr("Enter [user@]host, an IP address or an SSH alias. Set the port separately."));
    error->setVisible(badPort || badHost);
    if (required && (badHost || badPort)) {
        if (badPort) port->setFocus();
        else address->setFocus();
    }
    return !badPort && !badHost;
}

void RemoteDialog::connectNow()
{
    if (connecting || !checkDestination(true)) return;
    auto fail = [this](const QString &text) {error->setText(text); error->show();};
    const auto value = port->text();
    target = {Location::Remote,directory->text().trimmed(),address->currentText().trimmed(),value.toInt(),
              clientFile(configPath->text()),clientFile(keyPath->text())};
    if (!target.valid()) {
        fail(Desk::tr("Check the destination. Use ~/ or an absolute remote path and full paths for client files."));
        return;
    }
    target.path = QDir::cleanPath(target.path);
    setBusy(true);
    auto *watcher = new QFutureWatcher<Result>(this);
    connect(watcher,&QFutureWatcher<Result>::finished,this,[this,watcher,fail] {
        opened = watcher->result();
        watcher->deleteLater();
        setBusy(false);
        if (opened.ok()) {
            accept();
        } else {
            fail(opened.error.left(450));
        }
    });
    watcher->setFuture(QtConcurrent::run([loc=target] {return Storage::openDirectory(loc);}));
}
