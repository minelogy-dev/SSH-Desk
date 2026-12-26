// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#include "valuebuilder.h"
#include "design.h"
#include "preferences.h"

#include <QComboBox>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QRegularExpression>

namespace {
QString bracket(QString host)
{
    if (host.contains(':') && !host.startsWith('[')) return "[" + host + "]";
    return host;
}

QString unbracket(const QString &host)
{
    return host.startsWith('[') && host.endsWith(']') ? host.mid(1,host.size()-2) : host;
}
}

bool ValueBuilder::supports(ValueRules::Form kind)
{
    using namespace ValueRules;
    return kind == Forward || kind == RemoteForward || kind == DynamicForward ||
           kind == Jump || kind == Duration;
}

QLineEdit *ValueBuilder::field(const QString &id, const QString &title, const QString &example,
                               int row, int column, bool numeric)
{
    auto *edit = new QLineEdit;
    edit->setObjectName(id);
    edit->setAccessibleName(title);
    edit->setPlaceholderText(example);
    edit->setMinimumWidth(76);
    if (numeric) Design::restrictDigits(edit,"[0-9]*");
    auto *label = Design::label(title,"field");
    label->setBuddy(edit);
    grid->addWidget(label,row,column);
    grid->addWidget(edit,row+1,column);
    connect(edit,&QLineEdit::textChanged,this,&ValueBuilder::compose);
    return edit;
}

ValueBuilder::ValueBuilder(ValueRules::Form kind, QComboBox *editor, const QStringList &aliases)
    : form(kind), raw(editor), grid(new QGridLayout(this))
{
    using namespace ValueRules;
    setObjectName("valueBuilder");
    grid->setContentsMargins(0,0,0,0);
    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    const bool twoRows = form == Jump || form == Forward || form == RemoteForward;
    setMinimumHeight(twoRows ? 144 : 67);
    grid->setVerticalSpacing(8);
    grid->setHorizontalSpacing(12);
    grid->setColumnStretch(0,3);
    grid->setColumnStretch(1,2);
    if (form == Duration) {
        local = field("durationNumber",Desk::tr("Duration"),"30",0,0,true);
        units = Design::choice();
        units->setObjectName("durationUnit");
        const QList<Choice> options{
            {"s",Desk::tr("Seconds")},{"m",Desk::tr("Minutes")},{"h",Desk::tr("Hours")},
            {"d",Desk::tr("Days")},{"w",Desk::tr("Weeks")},{"none",Desk::tr("Disable")}
        };
        for (const auto &option : options) units->addItem(option.display(),option.raw);
        const auto caption = Desk::tr("Unit");
        units->setAccessibleName(caption);
        grid->addWidget(Design::label(caption,"field"),0,1);
        grid->addWidget(units,1,1);
        connect(units,&QComboBox::currentIndexChanged,this,&ValueBuilder::compose);
    } else if (form == Jump) {
        jump = Design::editableChoice("jumpAlias");
        jump->addItems(aliases);
        jump->setCurrentIndex(-1);
        jump->lineEdit()->setPlaceholderText("gateway.example.org");
        const auto caption = Desk::tr("Jump host or SSH alias");
        jump->setAccessibleName(caption);
        grid->addWidget(Design::label(caption,"field"),0,0,1,2);
        grid->addWidget(jump,1,0,1,2);
        local = field("jumpUser",Desk::tr("User"),Desk::tr("Optional"),2,0);
        port = field("jumpPort",Desk::tr("Port"),Desk::tr("Optional"),2,1,true);
        connect(jump,&QComboBox::editTextChanged,this,&ValueBuilder::compose);
    } else {
        const bool remote = form == RemoteForward;
        local = field("listenHost",remote ? Desk::tr("Listen on server") : Desk::tr("Listen on this computer"),
                      Desk::tr("Optional, e.g. 127.0.0.1"),0,0);
        port = field("listenPort",Desk::tr("Listening port"),form == DynamicForward ? "1080" : "8080",0,1,true);
        if (form != DynamicForward) {
            target = field("forwardHost",remote ? Desk::tr("Destination from this computer") :
                                                   Desk::tr("Destination from server"),"localhost",2,0);
            targetPort = field("forwardPort",Desk::tr("Destination port"),"80",2,1,true);
        }
    }
}

bool ValueBuilder::load(const QString &text)
{
    using namespace ValueRules;
    if (text.isEmpty()) return true;
    // Avoid normalising quotes, tokens, socket paths or compound expressions
    // merely by opening the editor or switching between the two views.
    if (form == Duration) {
        static const QRegularExpression format("^([0-9]+)([smhdwSMHDW]?)$");
        const auto match = format.match(text);
        if (text == "none") {
            units->setCurrentIndex(units->findData(text));
            local->setEnabled(false);
        } else if (match.hasMatch()) {
            local->setText(match.captured(1));
            if (!match.captured(2).isEmpty()) units->setCurrentIndex(units->findData(match.captured(2).toLower()));
        } else return false;
        return true;
    }
    if (form == Jump) {
        static const QRegularExpression format(R"(^(?:([^@,:\s/]+)@)?(\[[^\]]+\]|[^@,\s:/\[\]]+)(?::([0-9]+))?$)");
        const auto match = format.match(text);
        if (!match.hasMatch() || !text.compare("none",Qt::CaseInsensitive)) return false;
        local->setText(match.captured(1));
        jump->setEditText(unbracket(match.captured(2)));
        port->setText(match.captured(3));
        return true;
    }
    static const QRegularExpression format(
        R"(^(?:(\[[^\]]+\]|[^\s:/\[\]]*):)?([0-9]+)(?:\s+(\[[^\]]+\]|[^\s:/\[\]]+):([0-9]+))?$)");
    const auto match = format.match(text);
    if (!match.hasMatch() || (target != nullptr) != !match.captured(3).isEmpty()) return false;
    local->setText(unbracket(match.captured(1)));
    port->setText(match.captured(2));
    if (target) {
        target->setText(unbracket(match.captured(3)));
        targetPort->setText(match.captured(4));
    }
    return true;
}

void ValueBuilder::focusFirst()
{
    if (jump) jump->setFocus();
    else if (units && !local->isEnabled()) units->setFocus();
    else if (units) { local->setFocus(); local->selectAll(); }
    else { port->setFocus(); port->selectAll(); }
}

void ValueBuilder::compose()
{
    if (!parentWidget()) return;
    const auto a = local->text().trimmed();
    QString result;
    if (units) {
        const auto unit = units->currentData().toString();
        local->setEnabled(unit != "none");
        if (unit == "none") result = "none";
        else if (!a.isEmpty()) result = a + unit;
    } else {
        const auto listen = port->text();
        auto markPort = [](QLineEdit *edit, bool zeroAllowed) {
            if (!edit) return;
            bool ok = false;
            const auto p = edit->text().toUInt(&ok);
            Design::markInvalid(edit,!edit->text().isEmpty() && (!ok || (!p && !zeroAllowed) || p > 65535));
        };
        markPort(port,form == ValueRules::RemoteForward);
        markPort(targetPort,false);
        if (jump) {
            const auto host = jump->currentText().trimmed();
            if (!host.isEmpty()) {
                if (!a.isEmpty()) result = a + '@';
                result += bracket(host);
                if (!listen.isEmpty()) result += ':' + listen;
            }
        } else if (!listen.isEmpty()) {
            result = (a.isEmpty() ? "" : bracket(a)+':') + listen;
            if (target) {
                const auto dest = target->text().trimmed();
                if (dest.isEmpty() || targetPort->text().isEmpty()) result.clear();
                else result += ' ' + bracket(dest) + ':' + targetPort->text();
            }
        }
    }
    raw->setEditText(result);
}
