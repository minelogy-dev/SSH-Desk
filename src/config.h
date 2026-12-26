// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#pragma once

#include <QStringList>
#include <QVector>
#include <array>

namespace Config {
enum Field { Alias, HostName, User, Port, IdentityFile, ProxyJump, Count };
using Values = std::array<QString, Count>;

struct Host {
    int begin = 0; // -1 for the global preamble.
    int end = 0; // Exclusive. A Match block always ends a Host block.
    int offset = 0;
    int limit = 0; // Exclusive character offsets in the parsed text.
    Values values;
    std::array<int, Count> lines = {-1, -1, -1, -1, -1, -1};
    int identities = 0;
};

// Each occurrence has a physical line number. Repeated options are distinct.
struct Option {
    int line;
    QString key;
    QString value;
};

// Edits are relative to a single block, without rewriting its neighbours.
class Block {
public:
    explicit Block(const QString &text);
    QList<Option> options;
    void put(int line, const QString &key, const QString &value, bool global);
    void erase(int line);
    void swapLines(int first, int second) { lines.swapItemsAt(first,second); }
    QString text() const { return lines.join('\n'); }
private:
    QStringList lines;
};
const QStringList &keywords();
QString description(const QString &key, bool english = false);
bool validKeyword(const QString &key);
QString identityPath(const QString &value);
bool publicKeyPath(const QString &path);

QVector<Host> hosts(const QString &text, bool conditions = false, QStringList *keys = nullptr);
QString edit(const QString &text, const Host &host, const Values &values);
QString insert(const QString &text, const QString &alias, bool match = false);
QString remove(const QString &text, const Host &host);
struct Issue {
    int line; // one-based
    QString key;
    QString message;
    bool warning;
};
QList<Issue> inspect(const QString &text);
QString check(const QString &text, const QString &previous = {}, int *line = nullptr);
bool simpleAlias(const QString &name);
QString command(const QString &file, const QString &alias, bool standard);
}
