// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#include "matcheditor.h"
#include "design.h"
#include "preferences.h"
#include "storage.h"

#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QHash>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <utility>

using namespace Design;
using ValueRules::Criterion;

namespace {
struct Field {
    QString title, example;
};

Field fieldFor(const QString &key)
{
    if (key == "host") return {Desk::tr("Host name"),"*.example.org"};
    if (key == "user") return {Desk::tr("Remote user"),"deploy,admin"};
    if (key == "originalhost") return {Desk::tr("Original host"),"dev-*"};
    if (key == "localuser") return {Desk::tr("Local user"),"alex"};
    if (key == "localnetwork") return {Desk::tr("Local network"),"192.168.1.0/24"};
    if (key == "tagged") return {Desk::tr("Tag"),"work"};
    if (key == "command") return {Desk::tr("Remote command"),"sftp"};
    if (key == "sessiontype") return {Desk::tr("Session type"),{}};
    if (key == "version") return {Desk::tr("Client version"),"OpenSSH_10.*"};
    if (key == "exec") return {Desk::tr("Local command"),Desk::tr("Command to run locally")};
    if (key == "canonical") return {Desk::tr("Canonical pass"),Desk::tr("When SSH re-reads the config")};
    if (key == "final") return {Desk::tr("Final pass"),Desk::tr("Request a final configuration pass")};
    return {Desk::tr("All"),Desk::tr("Always match")};
}
}

class MatchRow final : public QWidget {
public:
    QComboBox *kind = choice();
    QLineEdit *input = new QLineEdit;
    QComboBox *session = choice();
    QCheckBox *exclude = new QCheckBox;
    QPushButton *remove = button("",Trash,"danger");
    QLabel *info = label("","hint");
    Criterion initial;
    QString currentType;
    QHash<QString,QString> drafts;

    explicit MatchRow(const Criterion &term) : initial(term)
    {
        setObjectName("matchRow");
        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(0,0,0,0);
        layout->setSpacing(7);
        kind->setObjectName("matchType");
        kind->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        kind->setMinimumContentsLength(7);
        kind->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        kind->setMaximumWidth(230);
        kind->setMaxVisibleItems(13);
        input->setObjectName("matchValue");
        input->setMaxLength(Storage::limit);
        input->setMinimumWidth(65);
        session->setObjectName("matchSession");
        session->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        session->setMinimumContentsLength(5);
        exclude->setObjectName("matchNegate");
        exclude->setCursor(Qt::PointingHandCursor);
        remove->setFixedSize(30,32);
        info->setWordWrap(true);
        layout->addWidget(kind,5);
        layout->addWidget(input,6);
        layout->addWidget(session,6);
        layout->addWidget(info,6);
        layout->addWidget(exclude);
        layout->addWidget(remove);
        currentType = term.type;
        input->setText(term.argument);
        exclude->setChecked(term.negated);
        retranslate();
    }

    void retranslate()
    {
        const auto key = kind->count() ? type() : initial.type;
        const auto previous = session->count() ? session->currentData().toString() :
                              initial.type == "sessiontype" ? initial.argument : QString();
        const QSignalBlocker a(kind), b(session);
        kind->clear();
        for (const auto &name : ValueRules::matchTypes())
            kind->addItem(ValueRules::Choice{name,fieldFor(name).title}.display(),name);
        kind->setCurrentIndex(kind->findData(key));
        kind->setAccessibleName(Desk::tr("Condition type"));
        session->clear();
        const QList<ValueRules::Choice> modes{
            {"shell",Desk::tr("Interactive shell")},{"exec",Desk::tr("Run a command")},
            {"subsystem",Desk::tr("Subsystem")},{"none",Desk::tr("No session")}
        };
        for (const auto &item : modes) session->addItem(item.display(),item.raw);
        if (!previous.isEmpty() && session->findData(previous) < 0)
            session->addItem(ValueRules::Choice{previous,Desk::tr("Pattern")}.display(),previous);
        session->setCurrentIndex(session->findData(previous));
        session->setPlaceholderText(Desk::tr("Select a value"));
        session->setAccessibleName(Desk::tr("Session type"));
        exclude->setText(Desk::tr("Not"));
        exclude->setToolTip(Desk::tr("Match when this condition is false."));
        remove->setToolTip(Desk::tr("Remove condition"));
        remove->setAccessibleName(remove->toolTip());
        format();
    }

    QString type() const { return kind->currentData().toString(); }

    Criterion criterion() const
    {
        const auto name = type();
        const auto value = !ValueRules::needsArgument(name) ? QString() :
                           name == "sessiontype" ? session->currentData().toString() : input->text();
        if (name == initial.type && value == initial.argument && initial.negated == exclude->isChecked())
            return initial;
        return {name,value,{},exclude->isChecked()};
    }

    void format()
    {
        const auto key = type();
        if (key != currentType) {
            drafts.insert(currentType,input->text());
            const QSignalBlocker block(input);
            input->setText(drafts.value(key));
            currentType = key;
        }
        const auto field = fieldFor(key);
        kind->setToolTip(kind->currentText());
        input->setVisible(ValueRules::needsArgument(key) && key != "sessiontype");
        session->setVisible(key == "sessiontype");
        info->setVisible(!ValueRules::needsArgument(key));
        info->setText(field.example);
        input->setAccessibleName(field.title);
        input->setPlaceholderText(field.example);
        input->setToolTip(field.example);
    }

    void focusInput()
    {
        if (!session->isHidden()) session->setFocus();
        else if (!input->isHidden()) { input->setFocus(); input->selectAll(); }
        else kind->setFocus();
    }
};

MatchEditor::MatchEditor(QLineEdit *line) : raw(line)
{
    setObjectName("matchEditor");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(8);
    panel = new QWidget;
    rows = new QVBoxLayout(panel);
    rows->setContentsMargins(0,0,0,0);
    rows->setSpacing(8);
    add = button("",Plus,"accent");
    mode = button("",Code,"quiet");
    for (auto *b : {add,mode}) b->setFixedHeight(27);
    auto *tools = new QHBoxLayout;
    tools->addWidget(add);
    tools->addStretch();
    tools->addWidget(mode);
    preview = label("","valuePreview");
    preview->setTextInteractionFlags(Qt::TextSelectableByMouse);
    preview->setWordWrap(true);
    preview->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    help = label("","hint");
    help->setWordWrap(true);
    layout->addWidget(panel);
    layout->addWidget(raw);
    layout->addLayout(tools);
    layout->addWidget(help);
    layout->addWidget(preview);

    connect(add,&QPushButton::clicked,this,[this] {
        QStringList available{"host","user","localuser","localnetwork","tagged","originalhost"};
        for (auto *row : std::as_const(items)) available.removeAll(row->type());
        addRow({available.value(0,"host"),{},{}});
        compose();
        items.last()->focusInput();
    });
    connect(mode,&QPushButton::clicked,this,[this] {
        showMode(!guided);
        focusInput();
    });
    connect(raw,&QLineEdit::textChanged,this,[this] {
        if (writing || !active) return;
        if (guided) showMode(true); // external edits, e.g. undo or replacing the whole rule
        else refresh();
    });
    retranslate();
    load(false);
}

void MatchEditor::load(bool showConditions)
{
    active = showConditions;
    showMode(active);
}

void MatchEditor::showMode(bool asFields)
{
    qDeleteAll(items);
    items.clear();
    guided = false;
    if (asFields) {
        const auto parsed = ValueRules::parseMatch(raw->text());
        // Very long rules should not allocate thousands of widgets on open.
        guided = parsed.supported && parsed.terms.size() <= 128;
        if (guided) for (const auto &term : parsed.terms) addRow(term);
    }
    panel->setVisible(guided);
    raw->setVisible(!guided);
    add->setVisible(guided);
    mode->setVisible(active);
    preview->setVisible(active);
    help->setVisible(active);
    refresh();
}

void MatchEditor::retranslate()
{
    add->setText(Desk::tr("Add condition"));
    preview->setAccessibleName(Desk::tr("Configuration preview"));
    for (auto *row : std::as_const(items)) row->retranslate();
    refresh();
}

void MatchEditor::addRow(const Criterion &term)
{
    auto *row = new MatchRow(term);
    items.append(row);
    rows->addWidget(row);
    row->show(); // Allow immediate keyboard focus when adding to an already visible panel.
    connect(row->kind,&QComboBox::currentIndexChanged,this,[this,row] {
        row->format();
        compose();
    });
    connect(row->input,&QLineEdit::textChanged,this,&MatchEditor::compose);
    connect(row->session,&QComboBox::currentIndexChanged,this,&MatchEditor::compose);
    connect(row->exclude,&QCheckBox::toggled,this,&MatchEditor::compose);
    connect(row->remove,&QPushButton::clicked,this,[this,row] {
        const auto i = items.indexOf(row);
        items.removeOne(row);
        rows->removeWidget(row);
        row->hide();
        row->deleteLater();
        compose();
        if (items.isEmpty()) add->setFocus();
        else items.at(qMin(i,items.size()-1))->focusInput();
    });
}

void MatchEditor::compose()
{
    QStringList parts;
    for (const auto *row : std::as_const(items)) parts << row->criterion().text();
    writing = true;
    raw->setText(parts.join(' '));
    writing = false;
    refresh();
}

void MatchEditor::refresh()
{
    if (!active) return;
    const auto text = raw->text().trimmed();
    preview->setText(text.isEmpty() ? "Match" : "Match " + text);
    mode->setText(guided ? Desk::tr("Enter raw value") : Desk::tr("Use fields"));
    bool hasExec = false, all = false;
    if (guided) {
        for (auto *row : std::as_const(items)) {
            const auto term = row->criterion();
            hasExec |= term.type == "exec";
            all |= term.type == "all";
            const auto problem = term.problem();
            markInvalid(row->input,!problem.isEmpty());
            markInvalid(row->session,!problem.isEmpty());
        }
        add->setEnabled(!all);
    } else {
        const auto parsed = ValueRules::parseMatch(text);
        for (const auto &term : parsed.terms) hasExec |= term.type == "exec";
        const bool editable = parsed.supported && parsed.terms.size() <= 128;
        mode->setEnabled(editable);
        if (!editable) {
            help->setText(Desk::tr("This expression is available in raw input only. Its original text is preserved."));
            return;
        }
    }
    if (hasExec) help->setText(Desk::tr("SSH may run this local command when reading the file. The editor never runs it."));
    else if (!guided) help->setText(Desk::tr("Enter conditions only, for example host *.example.org user deploy."));
    else if (all) help->setText(Desk::tr("Change or remove the ‘all’ row before adding another condition."));
    else help->setText(Desk::tr("All rows must match. A user list like deploy,admin matches either name."));
    if (guided) mode->setEnabled(true);
}

void MatchEditor::focusInput()
{
    if (!guided) { raw->setFocus(); raw->selectAll(); return; }
    if (items.isEmpty()) { add->setFocus(); return; }
    for (auto *row : std::as_const(items))
        if (!row->criterion().problem().isEmpty()) { row->focusInput(); return; }
    items.first()->focusInput();
}
