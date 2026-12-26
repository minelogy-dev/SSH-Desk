// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#pragma once

#include <QStringList>

namespace ValueRules {
// A closed set uses a read-only picker. Other lists are optional presets.
enum Form {
    Text, Fixed, Port, Count, Attempts, Bits, Mask, Address, Jump, Duration,
    AddKey, Persist, Timing, Agent, Forward, RemoteForward, DynamicForward,
    Permit, Device, Escape, Rekey, Timeout, QoS, Environment, Send, CommaList,
    Domains, Cnames, Single, User, Patterns, Criteria
};
struct Choice {
    QString raw, label;
    QString display() const;
};
struct Rule {
    Form form = Text;
    QString hint;
    QList<Choice> choices;
    int indexOf(const QString &raw) const;
    QString error(const QString &value) const;
    QString digitPattern() const;
};

struct Criterion {
    QString type, argument, original;
    bool negated = false;
    QString text() const;
    QString problem() const;
};
struct MatchRule {
    QList<Criterion> terms;
    QString problem;
    bool supported = true;
};
const QStringList &matchTypes();
bool needsArgument(const QString &type);
MatchRule parseMatch(const QString &text);
Rule forKey(const QString &key);
bool destination(const QString &login);
struct Login { QString user, host, port; };
Login splitLogin(QString text);
}
