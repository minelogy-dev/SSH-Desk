// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#pragma once

#include <QByteArray>
#include <QStringList>
#include <QJsonObject>

struct Location {
    enum Type { Local, Wsl, Remote } type = Local;
    QString path;       // Local OS path, or a POSIX path for WSL and SSH.
    QString endpoint;   // Distribution name or [user@]host
    int port = 0;       // Zero inherits the port from OpenSSH.
    QString sshConfig;  // Paths on the client, never paths on the SSH server.
    QString identity;

    static Location home();
    static Location local(QString path);
    static Location fromJson(const QJsonObject &obj);
    QJsonObject toJson() const;
    QString label() const;
    QString displayPath() const;
    bool isHome() const;
    bool valid() const;
    bool operator==(const Location &other) const;
    QString sshDistribution() const;
    QString connectionFileError() const;
    QStringList sshOptions() const;
};

struct Snapshot {
    QByteArray bytes;
    bool exists = false;
    QString text() const;
    QByteArray encode(const QString &text) const;
};

struct Result {
    QString error;
    QStringList files;
    Snapshot file;
    QStringList identities; // Candidate paths, never key contents.
    static Result fail(const QString &message) { return {message, {}, {}}; }
    bool ok() const { return error.isEmpty(); }
    QString selectedName(const QString &preferred = {}) const
    { return files.contains(preferred) ? preferred : files.value(0,"config"); }
};

namespace Storage {
constexpr int limit = 1024 * 1024;
bool validName(const QString &name);
Result scan(const Location &loc);
Result openDirectory(const Location &loc, const QString &preferred = {});
Result load(const Location &loc, const QString &name);
Result save(const Location &loc, const QString &name, const Snapshot &original, const QByteArray &updated);
}
