// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#include "advanced.h"
#include "values.h"
#include "valuebuilder.h"
#include <QSignalBlocker>
#include <QHash>
#include <utility>
#include "design.h"
#include "frame.h"
#include "picker.h"
#include "preferences.h"
#include "prompts.h"

#include <QAction>
#include <QCompleter>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QShortcut>
#include <QToolTip>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QVBoxLayout>

using namespace Design;

namespace {
constexpr int rowHeight = 39;
constexpr int searchRole = Qt::UserRole+1;

QRect helpRect(const QRect &row)
{
    return QRect(row.left()+6,row.center().y()-12,24,24);
}

QString tooltip(const QString &key, const QString &description)
{
    return "<b>" + key.toHtmlEscaped() + "</b><br>" + description.toHtmlEscaped();
}

void describe(QAbstractItemModel *model, int row)
{
    const auto index = model->index(row,0);
    const auto name = index.data().toString();
    const auto help = Config::description(name);
    const auto english = Config::description(name,true);
    model->setData(index,tooltip(name,help),Qt::ToolTipRole);
    model->setData(index,help,Qt::AccessibleDescriptionRole);
    auto searchable = name + '\n' + help;
    if (help != english) searchable += '\n' + english;
    model->setData(index,searchable,searchRole);
}

// The completion model filters on names and descriptions. Insert only the
// keyword, never the explanatory text, into the user's SSH configuration.
class OptionCompleter final : public QCompleter {
public:
    using QCompleter::QCompleter;
    QString pathFromIndex(const QModelIndex &index) const override
    {
        return index.data(Qt::DisplayRole).toString();
    }
};

class OptionList final : public QListWidget {
    bool helpPressed = false;
    void mousePressEvent(QMouseEvent *event) override
    {
        const auto index = indexAt(event->pos());
        const auto hit = helpRect(visualRect(index));
        helpPressed = event->button() == Qt::LeftButton && index.isValid() && hit.contains(event->pos());
        if (helpPressed) {
            QToolTip::showText(event->globalPosition().toPoint(),index.data(Qt::ToolTipRole).toString(),
                               viewport(),hit);
            event->accept();
            return;
        }
        QListWidget::mousePressEvent(event);
    }
    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (helpPressed) {
            helpPressed = false;
            event->accept();
            return;
        }
        QListWidget::mouseReleaseEvent(event);
    }
};

class OptionRow final : public QStyledItemDelegate {
public:
    explicit OptionRow(QObject *parent, bool actions = true)
        : QStyledItemDelegate(parent), withAction(actions) {}
    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override
    { return {100,rowHeight}; }

    bool helpEvent(QHelpEvent *event, QAbstractItemView *view, const QStyleOptionViewItem &o,
                   const QModelIndex &index) override
    {
        if (event->type() != QEvent::ToolTip || !index.isValid())
            return QStyledItemDelegate::helpEvent(event,view,o,index);
        auto area = view->visualRect(index);
        auto text = index.data(Qt::ToolTipRole).toString();
        if (const auto value = index.data(Qt::UserRole); value.isValid()) {
            const int start = area.left() + valueColumn(area.width());
            if (event->pos().x() >= start) {
                area.setLeft(start);
                text = (index.data().toString() + "  " + value.toString()).toHtmlEscaped();
            } else area.setRight(start-1);
        }
        QToolTip::showText(event->globalPos(),text,view->viewport(),area);
        return true;
    }

    void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &index) const override
    {
        const auto rect = o.rect.adjusted(0,2,-2,-2);
        const bool active = o.state & (QStyle::State_Selected | QStyle::State_MouseOver);
        const bool used = index.data(Qt::UserRole).isValid();
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(active ? tone("#e5f6f1","#1b4446") : tone("#f4f7fa","#1b293a")));
        p->drawRoundedRect(rect,6,6);
        auto font = o.font;
        font.setPixelSize(13);
        font.setWeight(QFont::DemiBold);
        p->setFont(font);
        const auto help = helpRect(o.rect).adjusted(3,3,-3,-3);
        icon(Help,active ? tone("#087f74","#72dfcf") : tone("#607d91","#9fb5c9")).paint(p,help);
        const int width = rect.width() - (withAction ? 75 : 43);
        const int col = used ? valueColumn(o.rect.width())-42 :
            qMin(width,QFontMetrics(font).horizontalAdvance(index.data().toString())+14);
        p->setPen(QColor(tone("#1c394c","#ddedf5")));
        p->drawText(rect.adjusted(35,0,0,0),Qt::AlignVCenter | Qt::AlignLeft,
                    p->fontMetrics().elidedText(index.data().toString(),Qt::ElideRight,col));
        if (used || width-col > 66) {
            font.setWeight(QFont::Normal);
            if (!used) font.setPixelSize(12);
            p->setFont(font);
            p->setPen(QColor(tone("#455e74","#b4c9da")));
            p->drawText(rect.adjusted(col+42,0,0,0),Qt::AlignVCenter | Qt::AlignLeft,
                        p->fontMetrics().elidedText(index.data(used ? Qt::UserRole : Qt::AccessibleDescriptionRole).toString(),
                                                    used ? Qt::ElideMiddle : Qt::ElideRight,width-col));
        }
        if (withAction)
            icon(used ? Edit : Plus,tone("#158478","#68d6c7")).paint(p,QRect(rect.right()-26,rect.center().y()-8,16,16));
        p->restore();
    }
private:
    static int valueColumn(int width) { return 42 + qMin(222,(width-77)/2); }
    bool withAction;
};

QListWidget *optionList(const QString &id)
{
    auto *list = new OptionList;
    list->setObjectName(id);
    list->setItemDelegate(new OptionRow(list));
    list->setUniformItemSizes(true);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setMouseTracking(true);
    list->setCursor(Qt::PointingHandCursor);
    return list;
}

// An editable combo must insert just the token, even when the popup
// includes a localized explanation.
class PresetRow final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void initStyleOption(QStyleOptionViewItem *style, const QModelIndex &index) const override
    {
        QStyledItemDelegate::initStyleOption(style,index);
        const auto label = index.data(Qt::UserRole+1).toString();
        if (!label.isEmpty()) style->text = label;
    }
};
}

Advanced::Advanced()
{
    setObjectName("advanced");
    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Maximum);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(6);
    layout->addWidget(line());
    auto *title = new QHBoxLayout;
    title->setSpacing(4);
    toggle = button("",Down,"quiet");
    toggle->setCheckable(true);
    count = label("","badge");
    count->setFixedHeight(24);
    count->setAlignment(Qt::AlignCenter);
    add = button("",Plus,"accent");
    title->addWidget(toggle);
    title->addWidget(count,0,Qt::AlignVCenter);
    title->addStretch();
    title->addWidget(add);
    layout->addLayout(title);
    configured = optionList("configuredOptions");
    configured->setContextMenuPolicy(Qt::CustomContextMenu);
    configured->hide();
    layout->addWidget(configured);
    configured->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);

    catalog = new QWidget;
    auto *picker = new QVBoxLayout(catalog);
    picker->setContentsMargins(0,0,0,0);
    picker->setSpacing(5);
    search = new QLineEdit;
    search->setObjectName("optionSearch");
    search->setClearButtonEnabled(true);
    search->addAction(icon(Search,"#778c9e"),QLineEdit::LeadingPosition);
    choices = optionList("optionCatalog");
    choices->setFixedHeight(rowHeight*5);
    choices->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    picker->addWidget(search);
    picker->addWidget(choices);
    noMatches = label("","sub");
    noMatches->setAlignment(Qt::AlignCenter);
    noMatches->setFixedHeight(rowHeight);
    noMatches->hide();
    picker->addWidget(noMatches);
    layout->addWidget(catalog);
    catalog->hide();
    retranslate();
    connect(toggle,&QPushButton::toggled,this,[this](bool expanded) {
        if (expanded && !choices->count()) {
            choices->addItems(Config::keywords());
            for (int i = 0; i < choices->count(); ++i) describe(choices->model(),i);
        }
        catalog->setVisible(expanded);
        refreshTitle();
        if (expanded) {
            search->setFocus();
            search->selectAll();
            QTimer::singleShot(0,this,[this] {
                for (auto *w = parentWidget(); w; w = w->parentWidget())
                    if (auto *area = qobject_cast<QScrollArea *>(w)) {
                        area->ensureWidgetVisible(catalog,0,8);
                        break;
                    }
            });
        } else search->clear();
    });
    connect(search,&QLineEdit::textChanged,this,[this]{ filter(); });
    auto addOption = [this] {
        const auto term = search->text().trimmed();
        const auto *item = choices->currentItem();
        edit(-1,!term.isEmpty() && item && !item->isHidden() ? item->text() : term);
    };
    connect(search,&QLineEdit::returnPressed,this,addOption);
    connect(add,&QPushButton::clicked,this,addOption);
    auto choose = [this](QListWidgetItem *item) { edit(-1,item->text()); };
    auto open = [this](QListWidgetItem *item) { edit(configured->row(item)); };
    connect(choices,&QListWidget::itemClicked,this,choose);
    connect(configured,&QListWidget::itemClicked,this,open);
    for (const auto key : {Qt::Key_Return,Qt::Key_Enter}) {
        new QShortcut(QKeySequence(key),choices,[this,choose] {
            if (auto *item = choices->currentItem()) choose(item);
        },Qt::WidgetShortcut);
        new QShortcut(QKeySequence(key),configured,[this,open] {
            if (auto *item = configured->currentItem()) open(item);
        },Qt::WidgetShortcut);
    }
    connect(configured,&QListWidget::customContextMenuRequested,this,&Advanced::contextMenu);
}

void Advanced::retranslate()
{
    refreshTitle();
    add->setText(Desk::tr("Add option"));
    search->setPlaceholderText(Desk::tr("Search names or descriptions"));
    search->setAccessibleName(search->placeholderText());
    noMatches->setText(Desk::tr("No matches"));
    choices->setAccessibleName(Desk::tr("All options"));
    configured->setAccessibleName(Desk::tr("Configured options"));
    QToolTip::hideText();
    for (auto *list : {configured,choices})
        for (int i = 0; i < list->count(); ++i) describe(list->model(),i);
    if (choices->count()) filter();
}

void Advanced::refreshTitle()
{
    toggle->setText(Desk::tr("SSH options"));
    toggle->setToolTip(toggle->isChecked() ? Desk::tr("Hide available options") : Desk::tr("Show all options"));
}

void Advanced::filter()
{
    const auto term = search->text().trimmed();
    int first = -1, best = 4;
    for (int i = 0; i < choices->count(); ++i) {
        auto *item = choices->item(i);
        const auto name = item->text();
        const int rank = !name.compare(term,Qt::CaseInsensitive) ? 0
                       : name.startsWith(term,Qt::CaseInsensitive) ? 1
                       : name.contains(term,Qt::CaseInsensitive) ? 2
                       : item->data(searchRole).toString().contains(term,Qt::CaseInsensitive) ? 3 : 4;
        item->setHidden(rank == 4);
        if (rank < best) { first = i; best = rank; }
    }
    noMatches->setVisible(first < 0);
    choices->setVisible(first >= 0);
    choices->setCurrentRow(first);
    if (first >= 0) choices->scrollToItem(choices->item(first));
}

void Advanced::setBlock(const QString &text, bool preamble,
                        const Location &loc, const QStringList &paths)
{
    folder = loc;
    keys = paths;
    global = preamble;
    block = Config::Block(text);
    // Keep every occurrence in file order, including the basic form's shortcuts.
    const int total = int(block.options.size());
    while (configured->count() > total) delete configured->takeItem(configured->count()-1);
    for (int i = 0; i < total; ++i) {
        const auto &entry = block.options.at(i);
        auto *item = i < configured->count() ? configured->item(i) : new QListWidgetItem(configured);
        if (item->text() == entry.key && item->data(Qt::UserRole).toString() == entry.value) continue;
        if (item->text() != entry.key) {
            item->setText(entry.key);
            describe(configured->model(),i);
        }
        item->setData(Qt::UserRole,entry.value);
        item->setData(Qt::AccessibleTextRole,entry.key + "  " + entry.value);
    }
    count->setText(QString::number(total));
    count->setVisible(total > 0);
    configured->setVisible(total > 0);
    configured->setFixedHeight(rowHeight * qMin(64,total));
}

void Advanced::remove(int index)
{
    const auto item = block.options.at(index);
    if (!Prompts::deleteOption(this,item.key)) return;
    block.erase(item.line);
    emit edited(block.text());
}

void Advanced::contextMenu(const QPoint &pos)
{
    const int index = configured->row(configured->itemAt(pos));
    if (index < 0) return;
    QMenu menu(this);
    auto *change = menu.addAction(icon(Edit),Desk::tr("Edit option"));
    auto *up = menu.addAction(icon(Up),Desk::tr("Move up"));
    auto *down = menu.addAction(icon(Down),Desk::tr("Move down"));
    up->setEnabled(index > 0);
    down->setEnabled(index+1 < block.options.size());
    menu.addSeparator();
    auto *del = menu.addAction(icon(Trash),Desk::tr("Delete option"));
    const auto *action = menu.exec(configured->viewport()->mapToGlobal(pos));
    if (action == change) edit(index);
    if (action == del) remove(index);
    if (action == up || action == down) {
        const int dest = index + (action == up ? -1 : 1);
        block.swapLines(block.options.at(index).line,block.options.at(dest).line);
        emit edited(block.text());
        configured->setCurrentRow(dest);
    }
}

void Advanced::edit(int index, const QString &suggestion)
{
    const bool existing = index >= 0;
    const auto item = existing ? block.options.at(index) : Config::Option{-1,suggestion,{}};
    DialogFrame dialog(this,existing ? Desk::tr("Edit option") : Desk::tr("Add option"),Sliders);
    dialog.setObjectName("optionDialog");
    dialog.setMinimumWidth(522);
    auto *body = dialog.body();
    body->setSpacing(9);
    auto *key = editableChoice("optionName");
    key->addItems(Config::keywords());
    for (int i = 0; i < key->count(); ++i) describe(key->model(),i);
    key->setItemDelegate(new OptionRow(key,false));
    auto *complete = new OptionCompleter(key->model(),key);
    complete->setCompletionRole(searchRole);
    complete->setCaseSensitivity(Qt::CaseInsensitive);
    complete->setFilterMode(Qt::MatchContains);
    complete->setCompletionMode(QCompleter::PopupCompletion);
    key->setCompleter(complete);
    complete->popup()->setItemDelegate(new OptionRow(complete->popup(),false));
    key->setCurrentIndex(-1);
    key->setEditText(item.key);
    key->setAccessibleName(Desk::tr("Option"));
    key->lineEdit()->setPlaceholderText(Desk::tr("Search names or descriptions"));
    auto *help = key->lineEdit()->addAction(icon(Help),QLineEdit::LeadingPosition);
    help->setObjectName("optionHelp");
    help->setText(Desk::tr("Option help"));
    body->addWidget(label(Desk::tr("Option"),"field"));
    body->addWidget(key);
    auto *meaning = label("","sub");
    meaning->setWordWrap(true);
    body->addWidget(meaning);
    body->addSpacing(3);
    auto *caption = new QHBoxLayout;
    auto *valueTitle = label(Desk::tr("Value"),"field");
    auto *switchMode = button("",Code,"accent");
    switchMode->setFixedHeight(25);
    caption->addWidget(valueTitle);
    caption->addStretch();
    caption->addWidget(switchMode);
    body->addLayout(caption);
    auto *fields = new QVBoxLayout;
    body->addLayout(fields);
    ValueBuilder *builder = nullptr;
    auto *preview = label("","valuePreview");
    preview->setTextInteractionFlags(Qt::TextSelectableByMouse);
    preview->setWordWrap(true);
    preview->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    body->addWidget(preview);
    auto *row = new QHBoxLayout;
    auto *value = editableChoice("optionValue");
    value->setItemDelegate(new PresetRow(value));
    value->setAccessibleName(Desk::tr("Value"));
    value->setPlaceholderText(Desk::tr("Select a value"));
    auto *browse = button(Desk::tr("Browse"),Folder);
    row->addWidget(value,1);
    row->addWidget(browse);
    body->addLayout(row);
    auto *hint = label("","hint");
    hint->setWordWrap(true);
    body->addWidget(hint);
    auto *error = label("","error");
    error->setWordWrap(true);
    error->hide();
    body->addWidget(error);
    body->addSpacing(8);
    auto *actions = new QHBoxLayout;
    auto *del = button(Desk::tr("Delete"),Trash,"danger");
    del->setVisible(existing);
    actions->addWidget(del);
    actions->addStretch();
    auto *cancel = button(Desk::tr("Cancel"),Close,"quiet");
    auto *apply = button(Desk::tr("Apply"),Check,"primary");
    apply->setDefault(true);
    actions->addWidget(cancel);
    actions->addWidget(apply);
    body->addLayout(actions);
    ValueRules::Rule rule;
    const auto initial = ValueRules::forKey(item.key);
    const bool isKey = !item.key.compare("IdentityFile",Qt::CaseInsensitive);
    const auto original = isKey || !initial.digitPattern().isEmpty() ? Config::identityPath(item.value) : item.value;
    QString active;
    QHash<QString,QString> drafts{{item.key.toLower(),original}};
    auto raw = [&] {
        if (value->isEditable()) return value->currentText().trimmed();
        return value->currentData().toString();
    };
    auto mode = [&](bool guided) {
        delete builder;
        builder = nullptr;
        const bool available = ValueBuilder::supports(rule.form);
        if (available && guided) {
            auto *candidate = new ValueBuilder(rule.form,value,aliases);
            if (candidate->load(raw())) {
                builder = candidate;
                fields->addWidget(builder);
                builder->ensurePolished();
                builder->show();
            } else delete candidate;
        }
        switchMode->setVisible(available);
        switchMode->setText(builder ? Desk::tr("Enter raw value") : Desk::tr("Use fields"));
        valueTitle->setText(builder ? Desk::tr("Fill in the fields") : Desk::tr("Value"));
        value->setVisible(!builder);
        preview->setVisible(builder);
        if (builder && rule.form == ValueRules::Jump)
            hint->setText(Desk::tr("Use raw input for multiple jump hosts."));
        else if (builder && rule.form == ValueRules::RemoteForward)
            hint->setText(Desk::tr("Use raw input for a remote SOCKS proxy or a socket path."));
        else if (builder) hint->clear();
        else hint->setText(rule.form == ValueRules::Text ? QString() : rule.hint);
    };
    auto validate = [&] {
        const auto name = key->currentText().trimmed();
        const QString data = raw();
        QString problem;
        if (!name.isEmpty() && !Config::validKeyword(name)) problem = Desk::tr("Enter an option name without spaces.");
        else if (!name.compare("Host",Qt::CaseInsensitive) || !name.compare("Match",Qt::CaseInsensitive))
            problem = Desk::tr("Choose Add host or Add Match rule to start a block.");
        const bool keyInvalid = !problem.isEmpty();
        if (!keyInvalid && !data.isEmpty()) problem = rule.error(data);
        if (builder) {
            const auto line = data.isEmpty() ? Desk::tr("Preview appears when required fields are filled") : name + "  " + data;
            preview->setText(line);
        }
        markInvalid(key,keyInvalid);
        markInvalid(value,!keyInvalid && !problem.isEmpty());
        error->setText(problem);
        error->setVisible(!problem.isEmpty());
        hint->setVisible(problem.isEmpty() && !hint->text().isEmpty());
        apply->setEnabled(problem.isEmpty() && !name.isEmpty() && !data.isEmpty());
    };
    auto update = [&] {
        const auto name = key->currentText().trimmed();
        const bool identity = name.compare("IdentityFile",Qt::CaseInsensitive) == 0;
        const auto explanation = name.isEmpty() ? Desk::tr("Choose or enter an option") : Config::description(name);
        help->setToolTip(name.isEmpty() ? explanation : tooltip(name,explanation));
        key->setAccessibleDescription(explanation);
        meaning->setText(explanation);
        meaning->setVisible(Config::keywords().contains(name,Qt::CaseInsensitive));
        browse->setVisible(identity && folder.type != Location::Remote);
        if (!active.isEmpty()) drafts.insert(active,raw());
        active = name.toLower();
        const auto data = drafts.value(active);
        rule = ValueRules::forKey(name);
        const bool fixed = rule.form == ValueRules::Fixed;
        const QSignalBlocker blocked(value);
        value->clear();
        value->setEditable(!fixed);
        for (const auto &c : std::as_const(rule.choices)) {
            value->addItem(fixed ? c.display() : c.raw,c.raw);
            if (!fixed) value->setItemData(value->count()-1,c.display(),Qt::UserRole+1);
        }
        if (identity) {
            for (const auto &path : std::as_const(keys))
                if (path.compare("none",Qt::CaseInsensitive) && !Config::publicKeyPath(path)) value->addItem(path);
        }
        if (fixed) {
            int index = rule.indexOf(data);
            // Preserve a legacy spelling for inspection; require a valid selection to replace it.
            if (index < 0 && !data.isEmpty()) {
                index = value->count();
                value->addItem(ValueRules::Choice{data,Desk::tr("Original value")}.display(),data);
            }
            value->setCurrentIndex(index);
        } else {
            auto *input = value->lineEdit();
            input->setClearButtonEnabled(true);
            input->setMaxLength(Storage::limit);
            input->setPlaceholderText(rule.hint);
            restrictDigits(input,rule.digitPattern());
            if (auto *completer = value->completer()) {
                completer->setCompletionMode(QCompleter::PopupCompletion);
                completer->setCaseSensitivity(Qt::CaseInsensitive);
                completer->setFilterMode(Qt::MatchContains);
            }
            value->setCurrentIndex(-1);
            value->setEditText(data);
        }
        value->setAccessibleDescription(rule.hint);
        value->setToolTip(rule.hint);
        mode(true);
        validate();
        if (dialog.isVisible()) QTimer::singleShot(0,&dialog,[&dialog] {
            dialog.layout()->activate();
            dialog.adjustSize();
        });
    };
    connect(switchMode,&QPushButton::clicked,&dialog,[&] {
        const bool requested = !builder;
        mode(requested);
        validate();
        if (builder) builder->focusFirst();
        else {
            value->setFocus();
            if (requested) {
                hint->setText(Desk::tr("This format needs raw input. Clear the value to switch to fields."));
                hint->show();
            }
        }
        dialog.adjustSize();
    });
    update();
    connect(key,&QComboBox::editTextChanged,&dialog,update);
    connect(value,&QComboBox::currentTextChanged,&dialog,validate);
    connect(value,&QComboBox::currentIndexChanged,&dialog,validate);
    connect(help,&QAction::triggered,&dialog,[=] {
        QToolTip::showText(key->mapToGlobal(QPoint(16,key->height())),help->toolTip(),key);
    });
    connect(browse,&QPushButton::clicked,&dialog,[&] {
        const auto path = pickIdentity(&dialog,folder);
        if (!path.isEmpty()) value->setEditText(path);
    });
    connect(cancel,&QPushButton::clicked,&dialog,&QDialog::reject);
    connect(del,&QPushButton::clicked,&dialog,[&] {
        if (Prompts::deleteOption(&dialog,item.key)) dialog.done(2);
    });
    connect(apply,&QPushButton::clicked,&dialog,&QDialog::accept);
    if (item.key.isEmpty()) key->setFocus();
    else if (builder) builder->focusFirst();
    else {
        value->setFocus();
        if (value->isEditable()) value->lineEdit()->selectAll();
    }
    const int result = dialog.exec();
    if (result == 2) block.erase(item.line);
    else if (result == QDialog::Accepted) {
        const auto name = key->currentText().trimmed(), data = raw();
        if (existing && name == item.key && (data == original ||
            (rule.form == ValueRules::Fixed && rule.indexOf(original) == value->currentIndex()))) return;
        block.put(item.line,name,data,global);
        if (!existing) toggle->setChecked(false);
    } else return;
    emit edited(block.text());
}
