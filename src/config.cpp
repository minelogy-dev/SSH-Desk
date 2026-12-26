// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#include "config.h"
#include "values.h"
#include <QHash>
#include <QSet>
#include "preferences.h"

#include <QRegularExpression>
#include <QStringTokenizer>
#include <algorithm>
#include <functional>

namespace Config {
namespace {
const QStringList keys{"Host", "HostName", "User", "Port", "IdentityFile", "ProxyJump"};

struct Directive {
    QString key;
    QString value;
    int start = 0;
    int end = 0;
    bool unclosed = false;
};

// Keep the original prefix, spelling, spacing and inline comment on a field edit.
Directive parse(QStringView line)
{
    static const QRegularExpression syntax(R"(^[ \t]*([a-zA-Z][a-zA-Z0-9_.-]*)(?:[ \t]*=[ \t]*|[ \t]+|$))");
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    const auto m = syntax.matchView(line);
#else
    const auto m = syntax.match(line);
#endif
    if (!m.hasMatch()) return {};
    const int begin = int(m.capturedEnd());
    int end = begin;
    QChar quote;
    bool escaped = false;
    for (; end < line.size(); ++end) {
        const QChar c = line.at(end);
        if (escaped) {
            escaped = false;
        } else if (c == '\\') {
            escaped = true;
        } else if (!quote.isNull()) {
            if (c == quote) quote = QChar();
        } else if (c == '"' || c == '\'') {
            quote = c;
        } else if (c == '#') {
            break;
        }
    }
    while (end > begin && line.at(end - 1).isSpace()) --end;
    return {m.captured(1), line.mid(begin, end - begin).toString(), begin, end, !quote.isNull()};
}

bool boundary(const QString &key)
{
    return key.compare("Host", Qt::CaseInsensitive) == 0
        || key.compare("Match", Qt::CaseInsensitive) == 0;
}
}

QString identityPath(const QString &value)
{
    if (value.size() >= 2 && (value.front() == '"' || value.front() == '\'') && value.back() == value.front())
        return value.mid(1,value.size()-2);
    return value;
}

bool publicKeyPath(const QString &path)
{
    return identityPath(path.trimmed()).endsWith(".pub",Qt::CaseInsensitive);
}

static QString quotedPath(QString value)
{
    if ((value.contains(' ') || value.contains('#') || value.contains('\t'))
        && !value.startsWith('"') && !value.startsWith('\'') && !value.contains("\\ ")) {
        value.replace('"', "\\\"");
        value = '"' + value + '"';
    }
    return value;
}

bool validKeyword(const QString &key)
{
    static const QRegularExpression syntax(R"(^[a-zA-Z][a-zA-Z0-9_.-]*\z)");
    return syntax.match(key).hasMatch();
}

Block::Block(const QString &text) : lines(text.split('\n'))
{
    for (int i = 0; i < lines.size(); ++i) {
        const auto d = parse(lines.at(i));
        if (!d.key.isEmpty() && !boundary(d.key)) options.append(Option{i,d.key,d.value});
    }
}

void Block::put(int line, const QString &key, const QString &value, bool global)
{
    const auto data = key.compare("IdentityFile",Qt::CaseInsensitive) == 0
                      ? quotedPath(value) : value;
    if (line >= 0) {
        const auto d = parse(lines.at(line));
        auto prefix = lines.at(line).left(d.start);
        if (key != d.key) prefix.replace(prefix.indexOf(d.key),d.key.size(),key);
        if (prefix.endsWith(key)) prefix += ' ';
        auto tail = lines.at(line).mid(d.end);
        if (tail.startsWith('#')) tail.prepend(' ');
        lines[line] = prefix + data + tail;
        return;
    }
    QString indent = global ? "" : "    ";
    int pos = global ? 0 : 1;
    if (!options.isEmpty()) {
        const auto &first = options.first();
        const auto &source = lines.at(first.line);
        indent = source.left(source.indexOf(first.key));
        pos = options.last().line + 1;
    } else if (global) {
        while (pos < lines.size() && lines.at(pos).trimmed().startsWith('#')) ++pos;
    }
    lines.insert(pos,indent + key + ' ' + data);
}

void Block::erase(int line)
{
    const auto d = parse(lines.at(line));
    const auto tail = lines.at(line).mid(d.end).trimmed();
    if (tail.startsWith('#')) lines[line] = lines.at(line).left(lines.at(line).indexOf(d.key)) + tail;
    else lines.removeAt(line);
}

QVector<Host> hosts(const QString &text, bool conditions, QStringList *identityPaths)
{
    QVector<Host> out;
    Host *current = nullptr;
    if (conditions) {
        out.append(Host{});
        current = &out.last();
        current->begin = -1;
    }
    if (identityPaths) identityPaths->clear();
    int i = 0, offset = 0;
    for (const QStringView line : QStringView(text).tokenize(QChar(u'\n'))) {
        const auto d = parse(line);
        if (identityPaths && !d.value.isEmpty() && !d.key.compare("IdentityFile",Qt::CaseInsensitive)
            && !publicKeyPath(d.value))
            *identityPaths << d.value;
        if (boundary(d.key)) {
            if (current) {
                current->end = i;
                current->limit = offset;
            }
            current = nullptr;
            if (d.key.compare(conditions ? "Match" : "Host", Qt::CaseInsensitive) == 0) {
                out.append(Host{});
                current = &out.last();
                current->begin = i;
                current->offset = offset;
                current->lines[Alias] = i;
                current->values[Alias] = d.value;
            }
        } else if (current && !d.key.isEmpty()) {
            for (int k = 1; k < Count; ++k) {
                if (keys.at(k).compare(d.key, Qt::CaseInsensitive)) continue;
                if (k == IdentityFile) ++current->identities;
                if (current->lines[k] < 0) {
                    current->values[k] = d.value;
                    current->lines[k] = i;
                }
                break;
            }
        }
        offset += int(line.size()) + 1;
        ++i;
    }
    if (current) {
        current->end = i;
        current->limit = int(text.size());
    }
    if (identityPaths) identityPaths->removeDuplicates();
    return out;
}

QString edit(const QString &text, const Host &host, const Values &values)
{
    if (host.begin < 0) return text;
    // Only split the selected rule, even if the file has thousands of hosts.
    auto lines = text.mid(host.offset,host.limit-host.offset).split('\n');
    QStringList added;
    QString indent = "    ";
    for (int i = 1; i < host.end-host.begin; ++i) {
        if (!parse(lines.at(i)).key.isEmpty()) {
            const auto &line = lines.at(i);
            int j = 0;
            while (j < line.size() && line.at(j).isSpace()) ++j;
            if (j) indent = line.left(j);
            break;
        }
    }
    // Process removals from the bottom so that original line positions stay valid.
    QList<int> removed;
    for (int k = 0; k < Count; ++k) {
        const auto value = k == IdentityFile ? quotedPath(values[k].trimmed()) : values[k].trimmed();
        if (values[k].trimmed() == host.values[k]) continue;
        const int row = host.lines[k] - host.begin;
        if (row < 0) {
            if (!value.isEmpty()) added << indent + keys.at(k) + ' ' + value;
            continue;
        }
        const auto d = parse(lines.at(row));
        if (!value.isEmpty() || k == Alias) {
            QString prefix = lines.at(row).left(d.start);
            if (!prefix.endsWith('=') && !prefix.endsWith(' ') && !prefix.endsWith('\t'))
                prefix += ' ';
            lines[row] = prefix + value + lines.at(row).mid(d.end);
        } else {
            const auto tail = lines.at(row).mid(d.end).trimmed();
            if (tail.startsWith('#')) lines[row] = indent + tail;
            else removed << row;
        }
    }
    std::sort(removed.begin(), removed.end(), std::greater<int>());
    for (int row : removed) lines.removeAt(row);
    int pos = 1;
    for (const auto &line : added) lines.insert(pos++, line);
    QString result = text;
    result.replace(host.offset,host.limit-host.offset,lines.join('\n'));
    return result;
}

QString insert(const QString &text, const QString &alias, bool match)
{
    const auto lines = text.split('\n');
    int position = 0;
    for (const auto &line : lines) {
        if (boundary(parse(line).key)) break;
        position += int(line.size()) + 1;
    }
    // Put specific new entries before a pre-existing catch-all such as Host *.
    const QString before = text.left(position);
    const QString after = text.mid(qMin(position, int(text.size())));
    QString result = before;
    if (!before.isEmpty() && !before.endsWith('\n')) result += '\n';
    if (!result.isEmpty() && !result.endsWith("\n\n")) result += '\n';
    result += (match ? "Match " : "Host ") + alias + '\n';
    if (!after.isEmpty()) result += '\n' + after;
    return result;
}

QString remove(const QString &text, const Host &host)
{
    if (host.begin < 0) return text;
    auto lines = text.split('\n');
    // Never take the next block's leading comments or the following Match clause.
    int end = host.end;
    while (end > host.begin + 1) {
        const auto s = lines.at(end - 1).trimmed();
        if (!s.isEmpty() && !s.startsWith('#')) break;
        --end;
    }
    if (end < lines.size() && lines.at(end).isEmpty()) ++end;
    lines.erase(lines.begin() + host.begin, lines.begin() + end);
    return lines.join('\n');
}

// Shared by the explicit offline check and save. Never evaluate Match exec,
// resolve host names, follow Include, inspect key contents or invoke SSH.
static QList<Issue> scan(const QString &text, const QString &previous, bool full)
{
    QList<Issue> result;
    QHash<QStringView,int> unchanged;
    if (!previous.isEmpty())
        for (const auto line : QStringView(previous).tokenize(QChar(u'\n'))) ++unchanged[line.trimmed()];
    static const QSet<QString> known = [] {
        QSet<QString> values;
        for (const auto &key : keywords()) values.insert(key.toLower());
        return values;
    }();
    static const QSet<QString> repeatable{
        "identityfile","certificatefile","localforward","remoteforward","dynamicforward",
        "include","sendenv","setenv","tag","canonicaldomains","logverbose","channeltimeout"
    };
    static const QSet<QString> rawStrings{
        "localcommand","remotecommand","proxycommand","knownhostscommand","versionaddendum"
    };
    QHash<QString,int> first;
    QStringList aliases;
    int n = 0;
    for (const auto line : QStringView(text).tokenize(QChar(u'\n'))) {
        ++n;
        const auto trimmed = line.trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith('#')) continue;
        const auto d = parse(line);
        const auto key = d.key.toLower();
        const bool header = boundary(key);
        if (full && header) {
            first.clear();
            aliases = key == "host" ? d.value.simplified().split(' ') : QStringList{};
        }
        // Preserve unchanged vendor-specific values when editing another line.
        if (!full && key != "port" && !(header && d.value.isEmpty())) {
            auto old = unchanged.find(trimmed);
            if (old != unchanged.end() && old.value() > 0) { --old.value(); continue; }
        }
        QString problem;
        if (d.key.isEmpty()) problem = Desk::tr("Start with an option name, followed by its value.");
        else if (d.value.isEmpty() && (header || known.contains(key)))
            problem = header ? Desk::tr("Enter a host pattern or Match condition.") : Desk::tr("Enter a single-line value.");
        else if (d.unclosed && !rawStrings.contains(key) && (header || known.contains(key)))
            problem = Desk::tr("Close the quotation mark.");
        else if (key == "match") {
            const auto rule = ValueRules::parseMatch(d.value);
            problem = rule.problem;
            if (full && problem.isEmpty() && !rule.supported)
                result.append(Issue{n,d.key,Desk::tr("Unrecognized condition. Check its spelling or your SSH version."),true});
        } else if (header || known.contains(key)) problem = ValueRules::forKey(key).error(d.value);
        if (!problem.isEmpty()) {
            result.append(Issue{n,d.key,problem,false});
            if (!full) break;
        }
        if (!full || header || key.isEmpty()) continue;
        auto advise = [&](const QString &note) { result.append(Issue{n,d.key,note,true}); };
        if (!known.contains(key)) {
            advise(Desk::tr("Unknown to this editor. Confirm your SSH client supports this option."));
            continue;
        }
        if (first.contains(key) && !repeatable.contains(key))
            advise(Desk::tr("Line %1 already sets this option. SSH usually uses the first value.").arg(first.value(key)));
        if (!first.contains(key)) first.insert(key,n);
        if ((key == "proxyjump" && first.contains("proxycommand")) ||
            (key == "proxycommand" && first.contains("proxyjump")))
            advise(Desk::tr("ProxyJump and ProxyCommand compete. Keep one in this block."));
        if (key == "proxyjump" && d.value.compare("none",Qt::CaseInsensitive)) {
            for (const auto &hop : d.value.split(',')) {
                const auto host = hop.section('@',-1).section(':',0,0);
                if (simpleAlias(host) && aliases.contains(host,Qt::CaseInsensitive)) {
                    advise(Desk::tr("This host is its own jump host. Check the route."));
                    break;
                }
            }
        }
    }
    return result;
}

QList<Issue> inspect(const QString &text) { return scan(text,{},true); }

QString check(const QString &text, const QString &previous, int *line)
{
    const auto issues = scan(text,previous,false);
    if (issues.isEmpty()) return {};
    const auto &issue = issues.first();
    if (line) *line = issue.line;
    if (issue.key.compare("Port",Qt::CaseInsensitive) == 0)
        return Desk::tr("Port on line %1 must be an integer from 1 to 65535.").arg(issue.line);
    if (issue.key.isEmpty()) return Desk::tr("Line %1 — %2").arg(issue.line).arg(issue.message);
    return Desk::tr("%1 on line %2 — %3").arg(issue.key).arg(issue.line).arg(issue.message);
}

bool simpleAlias(const QString &name)
{
    static const QRegularExpression allowed(R"(^[A-Za-z0-9_][A-Za-z0-9._-]*$)");
    return allowed.match(name).hasMatch();
}

QString command(const QString &file, const QString &alias, bool standard)
{
    if (!simpleAlias(alias)) return {};
    if (standard) return "ssh " + alias;
    // Only copy paths that do not require shell-dependent escaping.
    static const QRegularExpression safe(R"(^[a-zA-Z0-9_.:/\\ -]+$)");
    if (!safe.match(file).hasMatch()) return {};
    return "ssh -F \"" + file + "\" " + alias;
}
}
