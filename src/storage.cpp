// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#include "storage.h"
#include "config.h"
#include "values.h"
#include "preferences.h"

#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringDecoder>
#include <algorithm>

#ifdef Q_OS_WIN
#include <windows.h>
#include <aclapi.h>
#else
#include <unistd.h>
#endif

namespace {
QString conflict() { return Desk::tr("The file changed or moved. Your edits are still here. Copy them before reloading."); }
QString ownerError() { return Desk::tr("Choose a folder and regular files owned by your account."); }
QString sizeError() { return Desk::tr("Each file must be 1 MiB or smaller."); }
QString symlinkError() { return Desk::tr("Cannot safely edit a link. Select the target folder and regular files."); }

bool singleLine(const QString &value)
{
    return !value.contains('\0') && !value.contains('\r') && !value.contains('\n');
}

bool validData(const QByteArray &data)
{
    return !data.contains('\0') && data.isValidUtf8() && !data.contains("PRIVATE KEY-----");
}

bool keyName(const QString &name)
{
    if (name.isEmpty() || name == "config" || name.endsWith(".conf") || name.endsWith("-cert.pub",Qt::CaseInsensitive) ||
        name == "authorized_keys" || name.startsWith("known_hosts") || name.endsWith('~') ||
        name.contains('/') || name.contains('\\') || name.contains('"') ||
        name.contains('%') || name.contains("${") || !singleLine(name)) return false;
    return true;
}

Result sorted(const Location &loc, QStringList files, QStringList keys)
{
    files.removeDuplicates();
    files.sort(Qt::CaseInsensitive);
    if (files.removeAll("config")) files.prepend("config");
    keys.removeDuplicates();
    keys.sort(Qt::CaseInsensitive);
    const QString base = loc.isHome() ? "~/.ssh" : loc.path;
    for (auto &name : keys) name = QDir(base).filePath(name);
    return {{}, files, {}, keys};
}

bool owned(const QFileInfo &info)
{
#ifdef Q_OS_WIN
    auto path = QDir::toNativeSeparators(info.absoluteFilePath()).toStdWString();
    PSID owner = nullptr;
    PSECURITY_DESCRIPTOR sd = nullptr;
    if (GetNamedSecurityInfoW(path.data(), SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION,
                              &owner, nullptr, nullptr, nullptr, &sd) != ERROR_SUCCESS) return false;
    HANDLE token = nullptr;
    bool match = false;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        DWORD length = 0;
        GetTokenInformation(token, TokenUser, nullptr, 0, &length);
        QByteArray buffer(int(length), '\0');
        if (length && GetTokenInformation(token, TokenUser, buffer.data(), length, &length))
            match = EqualSid(owner, reinterpret_cast<TOKEN_USER *>(buffer.data())->User.Sid);
        CloseHandle(token);
    }
    LocalFree(sd);
    return match;
#else
    return info.ownerId() == static_cast<uint>(geteuid());
#endif
}

QString localDirectory(const Location &loc)
{
    const QFileInfo info(loc.path);
    if (info.isSymLink() || info.isJunction()) return symlinkError();
    if (!info.exists() && loc.isHome()) return {};
    if (!info.isDir() || !info.isReadable()) return Desk::tr("Cannot open the folder. Check the path and access permissions.");
    const QString path = QDir::cleanPath(info.canonicalFilePath());
#ifdef Q_OS_WIN
    const QString system = QDir::fromNativeSeparators(qEnvironmentVariable("ProgramData", "C:/ProgramData")) + "/ssh/";
    if ((path + '/').startsWith(system, Qt::CaseInsensitive)) return Desk::tr("System SSH folders are not supported.");
#else
    for (const QString &prefix : {"/etc/", "/private/etc/", "/usr/"})
        if ((path + '/').startsWith(prefix)) return Desk::tr("System SSH folders are not supported.");
#endif
    if (path.isEmpty() || QDir(path).isRoot() || !owned(info)) return ownerError();
    return {};
}

QByteArray digest(const QByteArray &data)
{
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
}

QString friendlyError(const QString &raw, const Location &loc)
{
    const bool remote = loc.type == Location::Remote;
    if (raw.contains("CONFLICT")) return conflict();
    if (raw.contains("OWNER")) return ownerError();
    if (raw.contains("SYSTEM_PATH")) return Desk::tr("System folders are not supported.");
    if (raw.contains("SYMLINK")) return symlinkError();
    if (raw.contains("SIZE")) return sizeError();
    if (raw.contains("INCOMPLETE")) return Desk::tr("Transfer incomplete. The original file was kept.");
    if (raw.contains("NO_DIRECTORY")) return Desk::tr("Cannot open the folder. Check the path and permissions.");
    if (raw.contains("Host key verification failed"))
        return Desk::tr("Host key verification failed. Verify the fingerprint in a terminal before retrying.");
    if (remote && raw.contains("Permission denied (")) {
        if (loc.identity.endsWith(".pub",Qt::CaseInsensitive))
            return Desk::tr("Public key authentication failed. Check the user and load the matching private key into ssh-agent.");
        return Desk::tr("SSH authentication failed. Check the user, config and key. Load encrypted keys into ssh-agent first.");
    }
    return (remote ? Desk::tr("SSH operation failed") : Desk::tr("WSL operation failed")) + '\n' + raw.left(700);
}

// The same small, fixed program runs on WSL and POSIX SSH servers. The path,
// file name and bytes are input data. None of them become shell arguments.
Result process(const Location &loc, const QByteArray &op, const QString &name = {},
               const Snapshot &before = {}, const QByteArray &updated = {})
{
    QFile script(":/desk/storage.sh");
    if (!script.open(QFile::ReadOnly)) return Result::fail(Desk::tr("Missing file operation component."));
    QString body = QString::fromUtf8(script.readAll()).replace("\r\n", "\n");
    const bool remote = loc.type == Location::Remote;
    QString program;
    QStringList args;
    if (remote) {
        const auto problem = loc.connectionFileError();
        if (!problem.isEmpty()) return Result::fail(problem);
#ifdef Q_OS_WIN
        const auto distro = loc.sshDistribution();
        if (!distro.isEmpty()) {
            program = qEnvironmentVariable("SystemRoot") + "/System32/wsl.exe";
            args = {"--distribution", distro, "--cd", "~", "--exec", "/usr/bin/ssh"};
        } else {
            program = qEnvironmentVariable("SystemRoot") + "/System32/OpenSSH/ssh.exe";
            if (!QFileInfo::exists(program)) program = QStandardPaths::findExecutable("ssh");
        }
#else
        program = QStandardPaths::findExecutable("ssh");
#endif
        args << loc.sshOptions();
        body.replace("'", "'\\''");
        args << "--" << loc.endpoint << ("/bin/sh -c '" + body + "'");
    } else {
#ifdef Q_OS_WIN
        program = qEnvironmentVariable("SystemRoot") + "/System32/wsl.exe";
        args = {"--distribution", loc.endpoint, "--exec", "/bin/sh", "-c", body};
#else
        return Result::fail(Desk::tr("WSL folders require Windows."));
#endif
    }
    if (program.isEmpty()) return Result::fail(Desk::tr("OpenSSH client not found."));
    const QByteArray request = op + '\n' + loc.path.toUtf8() + '\n' + name.toUtf8() + '\n'
        + (before.exists ? digest(before.bytes) : QByteArray("new")) + '\n'
        + digest(updated) + '\n' + updated;
    QProcess child;
    child.setWorkingDirectory(QDir::homePath());
    child.start(program, args);
    if (!child.waitForStarted(4000)) return Result::fail(Desk::tr("Could not start %1.").arg(program));
    child.write(request);
    child.closeWriteChannel();
    QElapsedTimer timer;
    timer.start();
    QByteArray out, err;
    do {
        child.waitForFinished(80);
        out += child.readAllStandardOutput();
        err += child.readAllStandardError();
        if (timer.elapsed() > 25000 || out.size() > Storage::limit + 1024 || err.size() > 16384) {
            child.kill();
            child.waitForFinished(2000);
            return Result::fail(Desk::tr("Timed out or response too large. Reload to check the file."));
        }
    } while (child.state() != QProcess::NotRunning);
    if (child.exitStatus() != QProcess::NormalExit || child.exitCode() != 0)
        return Result::fail(friendlyError(QString::fromUtf8(err).trimmed(), loc));
    if (op != "write" && out == "DESK1\nmissing\n") return {};
    if (op == "write" && out == "DESK1\nsaved\n") return {{}, {}, {updated, true}};
    if (op == "list" && out.startsWith("DESK1\nlist\n")) {
        QStringList files, keys;
        for (const auto &bytes : out.mid(11).split('\0')) {
            if (!bytes.isValidUtf8()) continue;
            const auto candidate = QString::fromUtf8(bytes);
            if (candidate.startsWith("K/")) {
                const auto key = candidate.mid(2);
                if (keyName(key) && !Config::publicKeyPath(key)) keys << key;
            } else if (Storage::validName(candidate)) files << candidate;
        }
        return sorted(loc,files,keys);
    }
    if (op == "read" && out.startsWith("DESK1\nfile\n")) return {{}, {}, {out.mid(11), true}};
    return Result::fail(Desk::tr("Unexpected response. Check for extra output from login scripts."));
}
}

Location Location::home()
{
    return {Local, QDir::home().filePath(".ssh"), {}, 0};
}

Location Location::local(QString p)
{
    if (p == "~" || p.startsWith("~/")) p.replace(0, 1, QDir::homePath());
    // Identify UNC before QDir::cleanPath. On some platforms it collapses //.
    QString unc = p;
    unc.replace('\\', '/');
    if (unc.startsWith("//?/UNC/", Qt::CaseInsensitive)) unc = "//" + unc.mid(8);
    static const QRegularExpression wsl(R"(^//(?:wsl\.localhost|wsl\$)/([^/]+)(/.*)?$)",
                                         QRegularExpression::CaseInsensitiveOption);
    const auto m = wsl.match(unc);
    if (m.hasMatch()) {
        const auto rest = m.captured(2);
        return {Wsl, rest.isEmpty() ? "/" : QDir::cleanPath(rest), m.captured(1), 0};
    }
    return {Local, QDir::cleanPath(QDir::fromNativeSeparators(p)), {}, 0};
}

Location Location::fromJson(const QJsonObject &obj)
{
    const auto path = obj.value("path").toString();
    const auto host = obj.value("endpoint").toString();
    const auto type = obj.value("type").toString();
    if (type == "ssh") return {Remote, path, host, obj.value("port").toInt(),
                               obj.value("sshConfig").toString(),obj.value("identity").toString()};
    if (type == "wsl") return {Wsl, path, host, 0};
    return local(path);
}

QJsonObject Location::toJson() const
{
    QJsonObject obj{{"type", type == Remote ? "ssh" : type == Wsl ? "wsl" : "local"},
                    {"path", path}, {"endpoint", endpoint}, {"port", port}};
    if (type == Remote && !sshConfig.isEmpty()) obj.insert("sshConfig",sshConfig);
    if (type == Remote && !identity.isEmpty()) obj.insert("identity",identity);
    return obj;
}

bool Location::isHome() const { return *this == home(); }

bool Location::operator==(const Location &other) const
{
    if (type != other.type || endpoint != other.endpoint || port != other.port) return false;
    if (sshConfig != other.sshConfig || identity != other.identity) return false;
#ifdef Q_OS_WIN
    if (type == Local) return path.compare(other.path, Qt::CaseInsensitive) == 0;
#endif
    return path == other.path;
}

QString Location::label() const
{
    if (isHome()) return Desk::tr("Local user");
    if (type == Wsl) return endpoint;
    if (type == Remote) return endpoint + (port ? ":" + QString::number(port) : QString());
    return QDir(path).dirName();
}

QString Location::displayPath() const
{
    if (type == Wsl) return "\\\\wsl.localhost\\" + endpoint + QString(path).replace('/', '\\');
    if (type == Remote) return label() + "  ·  " + path;
    return QDir::toNativeSeparators(path);
}

bool Location::valid() const
{
    if (!singleLine(path) || !singleLine(endpoint) || path.isEmpty()) return false;
    if (type == Local) return QDir::isAbsolutePath(path) && !path.startsWith(':');
    if (path.split('/').contains("..")) return false;
    if (type == Wsl) {
        static const QRegularExpression distro(R"(^[\p{L}\p{N}_][\p{L}\p{N} ._-]*$)");
        return path.startsWith('/') && distro.match(endpoint).hasMatch();
    }
    for (const auto &file : {sshConfig,identity}) {
        if (!file.isEmpty() && (!singleLine(file) || !Location::local(file).valid())) return false;
    }
    return port >= 0 && port <= 65535 && ValueRules::destination(endpoint)
        && (path == "~" || path.startsWith("~/") || path.startsWith('/'));
}

QString Location::sshDistribution() const
{
#ifdef Q_OS_WIN
    for (const auto &file : {sshConfig,identity}) {
        if (file.isEmpty()) continue;
        const auto localFile = Location::local(file);
        if (localFile.type == Wsl) return localFile.endpoint;
    }
#endif
    return {};
}

QString Location::connectionFileError() const
{
    const auto distro = sshDistribution();
    for (const auto &file : {sshConfig,identity}) {
        if (file.isEmpty()) continue;
        const auto source = Location::local(file);
        if (source.endpoint.compare(distro,Qt::CaseInsensitive))
            return Desk::tr("Use a config and key from the same system or WSL distribution.");
        const QFileInfo info(source.displayPath());
        if (!info.isFile() || !info.isReadable())
            return (file == sshConfig ? Desk::tr("Cannot read SSH config file") : Desk::tr("Cannot read key file")) + '\n'
                + source.displayPath();
    }
    return {};
}

QStringList Location::sshOptions() const
{
    QStringList options{"-T", "-oBatchMode=yes", "-oStrictHostKeyChecking=yes", "-oConnectTimeout=9",
                        "-oForwardAgent=no", "-oClearAllForwardings=yes", "-oForwardX11=no",
                        "-oPermitLocalCommand=no", "-oUpdateHostKeys=no", "-oControlPath=none"};
    // Pass client paths as individual argv items. WSL ssh needs the Linux
    // path, so ~, Include and IdentityFile resolve in that distribution.
    if (!sshConfig.isEmpty()) options << "-F" << Location::local(sshConfig).path;
    if (!identity.isEmpty()) options << "-i" << Location::local(identity).path << "-oIdentitiesOnly=yes";
    if (port) options << "-p" << QString::number(port);
    return options;
}

QString Snapshot::text() const
{
    return QString::fromUtf8(bytes).replace("\r\n", "\n").replace('\r', '\n');
}

QByteArray Snapshot::encode(const QString &text) const
{
    auto data = text.toUtf8();
    if (bytes.contains("\r\n")) data.replace("\n", "\r\n");
    if (bytes.startsWith("\xef\xbb\xbf")) data.prepend("\xef\xbb\xbf");
    return data;
}

bool Storage::validName(const QString &name)
{
    static const QRegularExpression fragment(R"(^[\p{L}\p{N}_][\p{L}\p{N}_ .-]*\.conf\z)");
    static const QRegularExpression device(R"(^(?:con|prn|aux|nul|com[1-9]|lpt[1-9])\.)",
                                           QRegularExpression::CaseInsensitiveOption);
    return name == "config" || (name.toUtf8().size() <= 240 && fragment.match(name).hasMatch()
                                && !device.match(name).hasMatch());
}

Result Storage::scan(const Location &loc)
{
    if (!loc.valid()) return Result::fail(Desk::tr("Invalid folder or destination."));
    if (loc.type != Location::Local) return process(loc, "list");
    const auto problem = localDirectory(loc);
    if (!problem.isEmpty()) return Result::fail(problem);
    QStringList files, keys;
    const QDir folder(loc.path);
    const auto entries = folder.entryInfoList(QDir::Files | QDir::NoSymLinks,QDir::Unsorted);
    for (const auto &entry : entries) {
        const auto name = entry.fileName();
        if (validName(name)) {
            if (owned(entry)) files << name;
        } else if (keyName(name) && (name.startsWith("id_") || name.endsWith(".key") ||
                   name.endsWith(".pem") || Config::publicKeyPath(name)) && owned(entry)) {
            if (Config::publicKeyPath(name)) {
                const auto stem = name.chopped(4);
                const QFileInfo paired(folder.filePath(stem));
                if (keyName(stem) && !Config::publicKeyPath(stem) &&
                    !paired.isSymLink() && paired.isFile() && owned(paired)) keys << stem;
            } else keys << name;
        }
    }
    return sorted(loc,files,keys);
}

Result Storage::openDirectory(const Location &loc, const QString &preferred)
{
    auto listing = scan(loc);
    if (!listing.ok()) return listing;
    if (listing.files.isEmpty()) listing.files << "config";
    auto result = load(loc,listing.selectedName(preferred));
    result.files = listing.files;
    result.identities = listing.identities;
    return result;
}

Result Storage::load(const Location &loc, const QString &name)
{
    if (!loc.valid() || !validName(name)) return Result::fail(Desk::tr("Invalid folder or file name."));
    Result result;
    if (loc.type != Location::Local) {
        result = process(loc, "read", name);
    } else {
        const auto problem = localDirectory(loc);
        if (!problem.isEmpty()) return Result::fail(problem);
        const QFileInfo info(QDir(loc.path).filePath(name));
        if (info.isSymLink()) return Result::fail(symlinkError());
        if (!info.exists()) return {};
        if (!info.isFile() || !owned(info)) return Result::fail(ownerError());
        if (info.size() > limit) return Result::fail(sizeError());
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly)) return Result::fail(file.errorString());
        result.file = {file.read(limit + 1), true};
        if (file.error() != QFile::NoError) return Result::fail(file.errorString());
    }
    if (result.file.bytes.size() > limit) return Result::fail(sizeError());
    if (!validData(result.file.bytes)) return Result::fail(Desk::tr("Open a UTF-8 text config. Keys and binary files cannot be opened."));
    return result;
}

Result Storage::save(const Location &loc, const QString &name,
                     const Snapshot &original, const QByteArray &updated)
{
    if (!loc.valid() || !validName(name)) return Result::fail(Desk::tr("Invalid folder or file name."));
    if (updated.size() > limit) return Result::fail(sizeError());
    if (!validData(updated)) return Result::fail(Desk::tr("Do not put private keys or binary data in a config file."));
    if (loc.type != Location::Local) return process(loc, "write", name, original, updated);

    const auto problem = localDirectory(loc);
    if (!problem.isEmpty()) return Result::fail(problem);
    if (loc.isHome() && !QFileInfo::exists(loc.path)) {
        if (!QDir::home().mkdir(".ssh", QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner))
            return Result::fail(Desk::tr("Cannot create your .ssh folder."));
    }
    const QString fileName = QDir(loc.path).filePath(name);
    QSaveFile out(fileName);
    out.setDirectWriteFallback(false);
    const QFileInfo target(fileName);
    if (target.isSymLink()) return Result::fail(symlinkError());
    if (!out.open(QIODevice::WriteOnly)) return Result::fail(out.errorString());
#ifndef Q_OS_WIN
    if (!out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner))
        return Result::fail(out.errorString());
#endif
    if (out.write(updated) != updated.size()) return Result::fail(out.errorString());
    const auto now = load(loc, name);
    if (!now.ok()) return now;
    if (now.file.exists != original.exists || now.file.bytes != original.bytes)
        return Result::fail(conflict());
    if (!out.commit()) return Result::fail(out.errorString());
    return {{}, {}, {updated, true}};
}
