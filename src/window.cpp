// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#include "window.h"
#include "values.h"
#include "advanced.h"
#include "matcheditor.h"
#include <QComboBox>
#include "design.h"
#include "picker.h"
#include "prompts.h"
#include "remote.h"

#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDialog>
#include <QDir>
#include <QFutureWatcher>
#include <QGridLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QTextBlock>
#include <QTimer>
#include <QtConcurrentRun>
#include <utility>
#include <algorithm>
#include <QStyle>

using namespace Design;

namespace {
enum RowType { Place, Document, Entry };
enum Role { Detail = Qt::UserRole + 1, Symbol };

class Row final : public QStyledItemDelegate {
    RowType type;
public:
    Row(RowType t, QObject *parent) : QStyledItemDelegate(parent), type(t) {}
    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override
    {
        return QSize(100, type == Document ? 41 : type == Place ? 62 : 70);
    }
    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const override
    {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const bool selected = opt.state & QStyle::State_Selected;
        const bool hover = opt.state & QStyle::State_MouseOver;
        const bool dark = type != Entry;
        const bool single = type == Document;
        const auto r = opt.rect.adjusted(1,2,-2,-2);
        if (selected || hover) {
            p->setPen(dark || !selected ? Qt::NoPen : QPen(QColor(tone("#b9e2d9","#27746b"))));
            p->setBrush(QColor(dark ? selected ? "#24485a" : "#20384e" : selected ? tone("#e6f6f1","#183f40") : tone("#f2f6f9","#263749")));
            p->drawRoundedRect(r,8,8);
        }
        const int cx = r.left()+21;
        const int cy = r.center().y();
        if (dark && selected) {
            p->setPen(Qt::NoPen);
            p->setBrush(QColor("#60dbbd"));
            p->drawRoundedRect(QRect(r.left(),cy-10,3,20),1.5,1.5);
        }
        const auto color = dark ? (selected ? "#73e2c7" : "#aec2d6")
                                : selected ? tone("#0c8175","#64dfc5") : tone("#8295a9","#a5b7c9");
        const auto ic = icon(Icon(idx.data(Symbol).toInt()),color);
        ic.paint(p,QRect(cx-9,cy-9,19,19));
        const int left = r.left()+39;
        const int available = qMax(8,r.right()-left-8);
        auto font = opt.font;
        font.setPixelSize(14);
        font.setWeight(selected || !single ? QFont::DemiBold : QFont::Normal);
        p->setFont(font);
        p->setPen(QColor(dark ? selected ? "#ffffff" : "#dce8f2" :
                         selected ? tone("#086e64","#76e8d3") : tone("#20384e","#e5edf6")));
        p->drawText(QRect(left,cy-(single?11:22),available,23), Qt::AlignVCenter | Qt::AlignLeft,
                    p->fontMetrics().elidedText(idx.data().toString(),Qt::ElideRight,available));
        if (!single) {
            font.setPixelSize(12);
            font.setWeight(QFont::Normal);
            p->setFont(font);
            p->setPen(QColor(dark ? selected ? "#b5dcd8" : "#9eb3c7" :
                             selected ? tone("#387b75","#b1dcd7") : tone("#73879a","#a5b7c9")));
            p->drawText(QRect(left,cy+2,available,20), Qt::AlignVCenter | Qt::AlignLeft,
                        p->fontMetrics().elidedText(idx.data(Detail).toString(),
                                                    dark ? Qt::ElideMiddle : Qt::ElideRight, available));
        }
        p->restore();
    }
};

class PlaceList final : public QListWidget {
    void mousePressEvent(QMouseEvent *event) override
    {
        // A saved remote may no longer be reachable. Open its context menu
        // without attempting to connect using the old credentials first.
        if (event->button()==Qt::RightButton) {event->accept(); return;}
        QListWidget::mousePressEvent(event);
    }
};

QListWidget *list(RowType t, const QString &id)
{
    QListWidget *l = t == Place ? new PlaceList : new QListWidget;
    l->setObjectName(id);
    l->setItemDelegate(new Row(t,l));
    l->setMouseTracking(true);
    l->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    l->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    l->setSelectionMode(QAbstractItemView::SingleSelection);
    l->setCursor(Qt::PointingHandCursor);
    return l;
}

QListWidgetItem *row(QListWidget *l, const QString &title, const QString &detail, Icon glyph)
{
    auto *item = new QListWidgetItem(title,l);
    item->setData(Detail,detail);
    item->setData(Symbol,int(glyph));
    return item;
}

template<class T> T *makeLayout(QWidget *parent, int margin, int spacing)
{
    auto *l = new T(parent);
    l->setContentsMargins(margin,margin,margin,margin);
    l->setSpacing(spacing);
    return l;
}

QWidget *box(const QString &id = {})
{
    auto *w = new QWidget;
    w->setObjectName(id);
    w->setAttribute(Qt::WA_StyledBackground);
    return w;
}

void mark(QLabel *label, bool dirty)
{
    const auto style = dirty ? "unsaved" : "badge";
    if (label->objectName() == style) return;
    label->setObjectName(style);
    label->style()->unpolish(label);
    label->style()->polish(label);
}

class Illustration final : public QWidget {
public:
    Illustration() { setFixedSize(164,116); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(tone("#edf8f5","#173836")));
        p.drawEllipse(QRect(27,4,110,110));
        p.setBrush(QColor(tone("#aadbcf","#4fa999")));
        for (const QPoint &pt : {QPoint(19,50),QPoint(141,76),QPoint(126,12),QPoint(34,98)})
            p.drawEllipse(pt,2,2);
        p.setPen(QPen(QColor(tone("#bdddd6","#487677")),1.5));
        p.setBrush(QColor(tone("#ffffff","#203442")));
        p.drawRoundedRect(QRect(39,21,86,66),9,9);
        p.setBrush(QColor("#26465c"));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRect(31,31,86,64),9,9);
        p.setBrush(QColor("#77d9c2"));
        for (int x : {43,51,59}) p.drawEllipse(QPoint(x,42),2,2);
        p.setPen(QPen(QColor("#95ebd5"),3,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.drawPolyline(QPolygon({{46,59},{54,66},{46,73}}));
        p.drawLine(62,73,77,73);
        p.setPen(QPen(Qt::white,3));
        p.setBrush(QColor("#0a887a"));
        p.drawEllipse(QPoint(115,86),17,17);
        p.drawLine(108,86,122,86);
        p.drawLine(115,79,115,93);
    }
};
}

Window::Window(const Location &initial, bool remember) : remember(remember)
{
    locations << initial;
    if (remember) {
        preferences = Preferences::load();
        setTheme(preferences.theme);
        preferences.applyLanguage();
        loadSettings();
    }
    setMinimumSize(890,600);
    const auto available = screen()->availableGeometry().size();
    resize(qMin(1160,available.width()-40),qMin(770,available.height()-40));
    auto *root = new QWidget;
    auto *stack = makeLayout<QVBoxLayout>(root,0,0);
    auto *l = new QHBoxLayout;
    l->setSpacing(0);
    buildRail();
    stack->addWidget(buildTitleBar());
    workspace = buildWorkspace();
    l->addWidget(rail);
    l->addWidget(workspace,1);
    stack->addLayout(l,1);
    setCentralWidget(root);
    timer = new QTimer(this);
    timer->setSingleShot(true);
    connect(timer,&QTimer::timeout,this,[this] {showNotice();});
    new QShortcut(QKeySequence::Save,this,[this] {if (!working && ready) save();});
    new QShortcut(QKeySequence::New,this,[this] {if (!working && ready) addHost(conditions);});
    new QShortcut(QKeySequence::Refresh,this,[this] {
        if (!working) guard([this] {openLocation(locations.at(location),file);});
    });
    new QShortcut(QKeySequence::Find,this,[this] {
        if (!working && ready && !hosts.isEmpty()) {
            changeTab(false,true,conditions);
            search->setFocus();
            search->selectAll();
        }
    });
    QKeySequence settingsKey(QKeySequence::Preferences);
    if (settingsKey.isEmpty()) settingsKey = QKeySequence("Ctrl+,");
    settingsButton->setToolTip(settingsKey.toString(QKeySequence::NativeText));
    new QShortcut(settingsKey,this,[this] { editPreferences(); });
    retranslate();
    openLocation(initial);
}

QWidget *Window::buildTitleBar()
{
    auto *left = box("rail");
    left->setFixedWidth(rail->width());
    auto *brand = makeLayout<QHBoxLayout>(left,0,11);
    brand->setContentsMargins(22,6,4,0);
    auto *logo = new QLabel;
    const auto scale = devicePixelRatioF();
    auto image = icon(Logo).pixmap(QSize(29,29),scale);
    logo->setPixmap(image);
    brand->addWidget(logo);
    brand->addWidget(label("SSH Desk","logo"));
    brand->addStretch();
    auto *right = box("header");
    auto *title = makeLayout<QHBoxLayout>(right,0,11);
    title->setContentsMargins(25,8,0,0);
    name = label("config","h1");
    name->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Fixed);
    badge = label("","badge");
    title->addWidget(name);
    title->addWidget(badge,0,Qt::AlignVCenter);
    title->addStretch();
    return titleBar(left,right);
}

void Window::buildRail()
{
    rail = box("rail");
    rail->setFixedWidth(234);
    auto *l = makeLayout<QVBoxLayout>(rail,14,7);
    auto addCaption = [l](QLabel *&title, QPushButton *b) {
        auto *r = new QHBoxLayout;
        r->setContentsMargins(9,0,0,0);
        title = label("","section");
        r->addWidget(title);
        r->addStretch();
        r->addWidget(b);
        r->addStrut(32);
        l->addLayout(r);
    };
    removeDirectory = button("",Close,"railQuiet");
    addCaption(folderTitle,removeDirectory);
    places = list(Place,"locations");
    places->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(places,&QListWidget::customContextMenuRequested,this,[this](const QPoint &p) {
        const int index = places->row(places->itemAt(p));
        if (index < 1 || index >= locations.size() || locations.at(index).type != Location::Remote) return;
        QMenu menu(this);
        auto *edit = menu.addAction(icon(Edit),Desk::tr("Edit connection"));
        if (menu.exec(places->viewport()->mapToGlobal(p)) == edit) addRemote(index);
    });
    places->setMinimumHeight(72);
    l->addWidget(places,5);
    addFolder = button("",AddFolder,"railAdd");
    addSsh = button("",Server,"railQuiet");
    l->addWidget(addFolder);
    l->addWidget(addSsh);
    l->addSpacing(5);
    auto *sep = line();
    sep->setObjectName("railLine");
    l->addWidget(sep);
    l->addSpacing(5);
    fileButton = button("",Plus,"railQuiet");
    addCaption(filesTitle,fileButton);
    documents = list(Document,"files");
    documents->setMinimumHeight(52);
    l->addWidget(documents,4);
    auto *bottom = line();
    bottom->setObjectName("railLine");
    l->addWidget(bottom);
    settingsButton = button("",Settings,"railSettings");
    l->addWidget(settingsButton);
    connect(settingsButton,&QPushButton::clicked,this,&Window::editPreferences);
    connect(addFolder,&QPushButton::clicked,this,[this] {
        const auto dir = pickDirectory(this);
        if (dir.isEmpty()) return;
        const auto selected = Location::local(dir);
        guard([this,selected] {openLocation(selected);});
    });
    connect(addSsh,&QPushButton::clicked,this,[this] {addRemote();});
    connect(removeDirectory,&QPushButton::clicked,this,[this] {forget();});
    connect(fileButton,&QPushButton::clicked,this,[this] {newFile();});
    connect(places,&QListWidget::currentRowChanged,this,[this](int index) {
        if (working || index < 0 || index == location) return;
        QSignalBlocker block(places);
        places->setCurrentRow(location);
        // Selecting a saved SSH folder is never consent to connect.
        if (locations.at(index).type == Location::Remote) addRemote(index);
        else guard([this,index] {openLocation(locations.at(index));});
    });
    connect(documents,&QListWidget::currentRowChanged,this,[this](int index) {
        if (working || index < 0 || files.value(index) == file) return;
        QSignalBlocker block(documents);
        documents->setCurrentRow(int(files.indexOf(file)));
        const auto next = files.value(index);
        guard([this,next] {chooseFile(next);});
    });
}


QWidget *Window::buildWorkspace()
{
    auto *w = new QWidget;
    auto *outer = makeLayout<QVBoxLayout>(w,0,0);
    auto *header = box("header");
    auto *hl = makeLayout<QVBoxLayout>(header,0,8);
    hl->setContentsMargins(25,0,25,0);
    path = label("","sub");
    path->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    path->setTextInteractionFlags(Qt::TextSelectableByMouse);
    hl->addWidget(path);
    inspectButton = button("",Check,"accent");
    inspectButton->setEnabled(false);
    connect(inspectButton,&QPushButton::clicked,this,&Window::inspectFile);
    reload = button("",Refresh);
    saveButton = button("",Save,"primary");
    auto *switcher = new QHBoxLayout;
    switcher->setSpacing(10);
    formTab = button("",Card,"tab");
    matchTab = button("",Sliders,"tab");
    sourceTab = button("",Code,"tab");
    for (auto *b : {formTab,matchTab,sourceTab}) {
        b->setCheckable(true);
        b->setFixedHeight(48);
        switcher->addWidget(b);
        if (b == formTab) switcher->addSpacing(7);
    }
    formTab->setChecked(true);
    notice = label("","sub");
    notice->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    notice->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    switcher->addWidget(notice,2);
    switcher->addWidget(inspectButton);
    switcher->addWidget(reload);
    switcher->addWidget(saveButton);
    hl->addLayout(switcher);
    outer->addWidget(header);
    outer->addWidget(line());
    content = new QWidget;
    auto *body = makeLayout<QVBoxLayout>(content,20,0);
    body->setContentsMargins(22,20,22,0);
    pages = new QStackedWidget;
    pages->addWidget(buildHosts());
    source = new Source;
    source->configure(preferences.fontSize,preferences.lineNumbers);
    editor = source->editor();
    pages->addWidget(source);
    body->addWidget(pages);
    outer->addWidget(content,1);
    auto *foot = new QHBoxLayout;
    foot->setContentsMargins(25,10,25,12);
    footer = label("","hint");
    footer->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    stats = label("","hint");
    foot->addWidget(footer,1);
    foot->addWidget(stats);
    outer->addLayout(foot);
    connect(editor,&QPlainTextEdit::textChanged,this,[this] { if (!changing) updateState(); });
    connect(formTab,&QPushButton::clicked,this,[this] {changeTab(false);});
    connect(matchTab,&QPushButton::clicked,this,[this] {changeTab(false,true,true);});
    connect(sourceTab,&QPushButton::clicked,this,[this] {changeTab(true);});
    connect(reload,&QPushButton::clicked,this,[this] {
        guard([this] {openLocation(locations.at(location),file);});
    });
    connect(saveButton,&QPushButton::clicked,this,[this] {save();});
    return w;
}

QWidget *Window::buildHosts()
{
    hostPages = new QStackedWidget;
    hostPages->addWidget(emptyPanel());
    auto *panel = box("panel");
    auto *l = makeLayout<QHBoxLayout>(panel,1,0);
    auto *left = new QWidget;
    left->setMinimumWidth(210);
    left->setMaximumWidth(286);
    auto *side = makeLayout<QVBoxLayout>(left,12,9);
    side->setContentsMargins(12,16,12,14);
    search = new QLineEdit;
    search->setClearButtonEnabled(true);
    search->setObjectName("search");
    search->addAction(icon(Search,"#778c9e"),QLineEdit::LeadingPosition);
    side->addWidget(search);
    entries = list(Entry,"hosts");
    side->addWidget(entries,1);
    noResults = label("","sub");
    noResults->setAlignment(Qt::AlignCenter);
    side->addWidget(noResults,1);
    createHost = button("",Plus);
    side->addWidget(createHost);
    l->addWidget(left,3);
    l->addWidget(line(true));
    formArea = buildForm();
    l->addWidget(formArea,7);
    hostPages->addWidget(panel);
    connect(search,&QLineEdit::textChanged,this,[this] {filterHosts();});
    connect(createHost,&QPushButton::clicked,this,[this] {addHost(conditions);});
    connect(entries,&QListWidget::currentRowChanged,this,[this](int index) {
        if (changing || index < 0 || current == index) return;
        commitForm();
        showHost(index);
    });
    return hostPages;
}

QWidget *Window::buildForm()
{
    auto *area = new QScrollArea;
    area->setWidgetResizable(true);
    auto *form = new QWidget;
    auto *l = makeLayout<QVBoxLayout>(form,20,10);
    auto *head = new QHBoxLayout;
    heading = label("","h2");
    heading->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    head->addWidget(heading,1);
    copy = button("",Copy,"accent");
    jump = button("",Code,"quiet");
    removeRule = button("",Trash,"danger");
    for (auto *b : {removeDirectory,fileButton,jump,removeRule}) b->setFixedSize(32,32);
    head->addWidget(copy);
    head->addWidget(jump);
    head->addWidget(removeRule);
    l->addLayout(head);
    l->addWidget(line());
    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(16);
    grid->setVerticalSpacing(10);
    grid->setColumnStretch(0,3);
    grid->setColumnStretch(1,2);
    auto field = [this,grid](int k, int r, int c, int span, const QString &key) {
        groups[k] = new QWidget;
        auto *group = makeLayout<QVBoxLayout>(groups[k],0,5);
        auto *caption = new QHBoxLayout;
        caption->setSpacing(7);
        fieldLabels[k] = label("","field");
        fieldKeys[k] = label(key,"hint");
        caption->addWidget(fieldLabels[k]);
        caption->addWidget(fieldKeys[k]);
        caption->addStretch();
        if (k == Config::HostName) {
            splitLogin = button("",Sliders,"accent");
            splitLogin->setFixedHeight(24);
            splitLogin->hide();
            caption->addWidget(splitLogin);
            connect(splitLogin,&QPushButton::clicked,this,[this] {
                const auto parts = ValueRules::splitLogin(edits[Config::HostName]->text());
                if (parts.host.isEmpty()) return;
                if (edits[Config::User]->text().isEmpty()) edits[Config::User]->setText(parts.user);
                if (edits[Config::Port]->text().isEmpty()) edits[Config::Port]->setText(parts.port);
                edits[Config::HostName]->setText(parts.host);
            });
        }
        group->addLayout(caption);
        if (k == Config::IdentityFile) {
            identity = editableChoice("hostIdentity");
            edits[k] = identity->lineEdit();
            auto *row = new QHBoxLayout;
            row->setSpacing(8);
            browseIdentity = button("",Folder);
            browseIdentity->setFixedWidth(42);
            row->addWidget(identity,1);
            row->addWidget(browseIdentity);
            group->addLayout(row);
            connect(browseIdentity,&QPushButton::clicked,this,[this] {
                const auto path = pickIdentity(this,locations.at(location));
                if (!path.isEmpty()) identity->setEditText(path);
            });
        } else if (k == Config::ProxyJump) {
            jumpChoices = editableChoice("jumpChoices");
            edits[k] = jumpChoices->lineEdit();
            group->addWidget(jumpChoices);
        } else {
            edits[k] = new QLineEdit;
            if (k == Config::Alias) {
                matchEditor = new MatchEditor(edits[k]);
                group->addWidget(matchEditor);
            } else group->addWidget(edits[k]);
        }
        auto *e = edits[k];
        e->setObjectName(key);
        fieldLabels[k]->setBuddy(e);
        e->setToolTip(key);
        e->setMaxLength(Storage::limit);
        if (k != Config::IdentityFile) {
            auto *warning = fieldErrors[k] = label("","error");
            warning->setWordWrap(true);
            warning->hide();
            group->addWidget(warning);
            group->addStretch();
            restrictDigits(e,ValueRules::forKey(key).digitPattern());
        }
        grid->addWidget(groups[k],r,c,1,span);
        connect(e,&QLineEdit::textChanged,this,[this,k] {
            if (changing || current < 0 || current >= hosts.size()) return;
            checkField(k);
            if (k == Config::User || k == Config::Port) checkField(Config::HostName);
            const auto v = fields();
            formDirty = v != hosts.at(current).values;
            previewBlock();
            updateRow(current,v);
            updateHeading();
            copy->setEnabled(Config::simpleAlias(v[0]));
            updateState();
        });
    };
    field(Config::Alias,0,0,2,"Host");
    field(Config::HostName,1,0,2,"HostName");
    field(Config::User,2,0,1,"User");
    field(Config::Port,2,1,1,"Port");
    field(Config::IdentityFile,3,0,2,"IdentityFile");
    field(Config::ProxyJump,4,0,2,"ProxyJump");
    l->addLayout(grid);
    advanced = new Advanced;
    l->addWidget(advanced);
    connect(advanced,&Advanced::edited,this,&Window::editBlock);
    l->addStretch(1);
    area->setWidget(form);
    connect(copy,&QPushButton::clicked,this,[this] {copyCommand();});
    connect(jump,&QPushButton::clicked,this,[this] {goToSource();});
    connect(removeRule,&QPushButton::clicked,this,[this] {removeHost();});
    return area;
}

QWidget *Window::emptyPanel()
{
    auto *panel = box("panel");
    auto *l = makeLayout<QVBoxLayout>(panel,20,12);
    l->addStretch();
    l->addWidget(new Illustration,0,Qt::AlignCenter);
    emptyTitle = label("","h2");
    l->addWidget(emptyTitle,0,Qt::AlignCenter);
    l->addSpacing(7);
    auto *actions = new QHBoxLayout;
    firstHost = button("",Plus,"primary");
    editSource = button("",Code);
    actions->addStretch();
    actions->addWidget(firstHost);
    actions->addWidget(editSource);
    actions->addStretch();
    l->addLayout(actions);
    l->addStretch();
    connect(firstHost,&QPushButton::clicked,this,[this] {addHost();});
    connect(editSource,&QPushButton::clicked,this,[this] {changeTab(true);});
    return panel;
}


void Window::editPreferences()
{
    if (working || !preferences.edit(this)) return;
    preferences.applyLanguage();
    source->configure(preferences.fontSize,preferences.lineNumbers);
    if (remember && !preferences.save())
        Prompts::warning(this,Desk::tr("Settings"),Desk::tr("Could not save settings."));
}

void Window::changeEvent(QEvent *event)
{
    WindowFrame::changeEvent(event);
    if (event->type() == QEvent::LanguageChange && timer) retranslate();
}

void Window::retranslate()
{
    folderTitle->setText(Desk::tr("Folders"));
    filesTitle->setText(Desk::tr("Files"));
#ifdef Q_OS_WIN
    addFolder->setText(Desk::tr("Add local / WSL folder"));
#else
    addFolder->setText(Desk::tr("Add local folder"));
#endif
    addSsh->setText(Desk::tr("Add SSH folder"));
    settingsButton->setText(Desk::tr("Settings"));
    inspectButton->setText(Desk::tr("Check"));
    inspectButton->setToolTip(Desk::tr("Check this file locally without making an SSH connection."));
    reload->setText(Desk::tr("Reload"));
    reload->setToolTip(Desk::tr("Reload the folder and current file"));
    saveButton->setText(Desk::tr("Save"));
    saveButton->setToolTip(QKeySequence(QKeySequence::Save).toString(QKeySequence::NativeText));
    formTab->setText(Desk::tr("Hosts"));
    matchTab->setText(Desk::tr("Global / Match rules"));
    sourceTab->setText(Desk::tr("Source"));
    noResults->setText(Desk::tr("No matches"));
    firstHost->setText(Desk::tr("Add host"));
    emptyTitle->setText(Desk::tr("No hosts yet"));
    editSource->setText(Desk::tr("Edit source"));
    copy->setText(Desk::tr("Copy command"));
    auto describe = [](QPushButton *button,const QString &text) {
        button->setToolTip(text);
        button->setAccessibleName(text);
    };
    describe(removeDirectory,Desk::tr("Remove from list and keep files on disk"));
    describe(fileButton,Desk::tr("New configuration file"));
    describe(jump,Desk::tr("Show in source"));
    describe(browseIdentity,Desk::tr("Select a private or public key"));
    identity->setAccessibleName(Desk::tr("SSH key"));
    jumpChoices->setAccessibleName(Desk::tr("Jump host"));
    advanced->retranslate();
    matchEditor->retranslate();
    auto field = [this](int index,const QString &title,const QString &example) {
        fieldLabels[index]->setText(title);
        fieldKeys[index]->setVisible(title.compare(fieldKeys[index]->text(),Qt::CaseInsensitive) != 0);
        edits[index]->setAccessibleName(title);
        edits[index]->setPlaceholderText(example);
        checkField(index);
    };
    updateModeLabels();
    splitLogin->setText(Desk::tr("Split address"));
    field(Config::HostName,Desk::tr("Address"),Desk::tr("Host or IP, or paste user@host:port"));
    field(Config::User,Desk::tr("User"),Desk::tr("Default user"));
    field(Config::Port,Desk::tr("Port"),Desk::tr("Default 22"));
    field(Config::IdentityFile,Desk::tr("SSH key"),"~/.ssh/id_ed25519");
    field(Config::ProxyJump,Desk::tr("Jump host"),"user@jump-host:22");
    if (!working) showNotice();
    refreshRail();
    if (!ready) {
        if (!working && !content->isEnabled()) {
            name->setText(Desk::tr("Could not load configuration"));
            footer->setText(Desk::tr("Reload or choose another folder."));
        }
        return;
    }
    // Keep the document, selection, undo history and pending form edits intact.
    for (int i = 0; i < hosts.size(); ++i)
        updateRow(i,i == current && formDirty ? fields() : hosts.at(i).values);
    filterHosts();
    updateHeading();
    updateState();
    updateTitle();
}

void Window::updateModeLabels()
{
    const auto title = conditions ? Desk::tr("Match criteria") : Desk::tr("Alias");
    fieldLabels[0]->setText(title);
    fieldKeys[0]->setText(conditions ? "Match" : "Host");
    edits[0]->setAccessibleName(title);
    edits[0]->setPlaceholderText(conditions ? "host *.example.com user deploy" : Desk::tr("dev-server or *.example.com"));
    search->setPlaceholderText(conditions ? Desk::tr("Search conditions") : Desk::tr("Search hosts or users"));
    createHost->setText(conditions ? Desk::tr("Add Match rule") : Desk::tr("Add host"));
    createHost->setToolTip(QKeySequence(QKeySequence::New).toString(QKeySequence::NativeText));
    removeRule->setAccessibleName(conditions ? Desk::tr("Delete Match block") : Desk::tr("Delete host rule"));
    removeRule->setToolTip(removeRule->accessibleName());
}

void Window::loadSettings()
{
    QSettings settings;
    const auto json = QJsonDocument::fromJson(settings.value("folders").toByteArray()).array();
    for (const auto &entry : json) {
        const auto loc = Location::fromJson(entry.toObject());
        if (loc.valid() && !locations.contains(loc)) locations << loc;
    }
}

void Window::storeSettings()
{
    if (!remember) return;
    QJsonArray array;
    for (int i = 1; i < locations.size(); ++i) array.append(locations.at(i).toJson());
    QSettings settings;
    settings.setValue("folders",QJsonDocument(array).toJson(QJsonDocument::Compact));
    settings.sync();
    if (settings.status() != QSettings::NoError) showNotice(Desk::tr("Could not save the folder list."));
}

void Window::refreshRail()
{
    QSignalBlocker a(places), b(documents);
    places->clear();
    for (int i = 0; i < locations.size(); ++i) {
        const auto &loc = locations.at(i);
        const auto symbol = loc.type == Location::Wsl ? Terminal : loc.type == Location::Remote ? Server
                          : loc.isHome() ? Monitor : Folder;
        auto detail = loc.isHome() ? QString("~/.ssh") :
                      loc.type == Location::Local ? QDir::toNativeSeparators(loc.path) : loc.path;
        if (loc.type == Location::Wsl) detail.prepend("WSL  ·  ");
        if (loc.type == Location::Remote) detail.prepend("SSH  ·  ");
        auto tip = loc.displayPath();
        if (loc.type == Location::Remote) {
            if (!loc.sshConfig.isEmpty()) tip += "\n" + Desk::tr("Config file") + "  " + loc.sshConfig;
            if (!loc.identity.isEmpty()) tip += "\n" + Desk::tr("SSH key") + "  " + loc.identity;
            tip += "\n" + Desk::tr("Right-click to edit connection");
        }
        row(places,loc.label(),detail,symbol)->setToolTip(tip.toHtmlEscaped());
    }
    places->setCurrentRow(location);
    removeDirectory->setVisible(location != 0);
    documents->clear();
    for (const auto &f : files) row(documents,f,{},File)->setToolTip(f);
    documents->setCurrentRow(int(files.indexOf(file)));
    fileButton->setEnabled(ready);
}

void Window::addRemote(int replace)
{
    if (working) return;
    guard([this,replace] {
        const auto &source = locations.at(location);
        QString currentFile,alias;
        if (ready && saved.exists && source.type != Location::Remote) {
            currentFile = QDir::toNativeSeparators(QDir(source.displayPath()).filePath(file));
            if (!conditions && current >= 0 && current < hosts.size() && Config::simpleAlias(hosts.at(current).values[0]))
                alias = hosts.at(current).values[0];
        }
        RemoteDialog dialog(this,currentFile,alias,locations.value(replace));
        if (dialog.exec() != QDialog::Accepted) return;
        const auto target = dialog.location();
        if (replace > 0 && replace < locations.size() && !(locations.at(replace) == target)) {
            if (locations.contains(target)) locations.removeAt(replace);
            else locations[replace] = target;
            storeSettings();
        }
        showDirectory(target,dialog.listing());
    });
}

void Window::forget()
{
    if (!location) return;
    if (!Prompts::removeFolder(this,locations.at(location).displayPath())) return;
    guard([this] {
        locations.removeAt(location);
        location = 0;
        ready = false;
        file.clear();
        files.clear();
        saved = {};
        changing = true;
        editor->clear();
        changing = false;
        storeSettings();
        refreshRail();
        openLocation(locations.first());
    });
}

void Window::newFile()
{
    const auto value = Prompts::newFile(this,files);
    if (value.isEmpty()) return;
    if (files.contains(value)) {
        if (file != value) guard([this,value] {chooseFile(value);});
        else showNotice(Desk::tr("This file is already open"));
        return;
    }
    guard([this,value] {
        if (!saved.exists) files.removeAll(file);
        files << value;
        present(value,{},true);
    });
}

void Window::run(const QString &message, std::function<Result()> task, std::function<void(Result)> done)
{
    if (working) return;
    working = true;
    timer->stop();
    notice->setText(message);
    rail->setEnabled(false);
    workspace->setEnabled(false);
    auto *watcher = new QFutureWatcher<Result>(this);
    connect(watcher,&QFutureWatcher<Result>::finished,this,[this,watcher,done=std::move(done)] {
        const auto result = watcher->result();
        watcher->deleteLater();
        working = false;
        rail->setEnabled(true);
        workspace->setEnabled(true);
        showNotice();
        if (!result.ok()) {
            if (!ready) {
                name->setText(Desk::tr("Could not load configuration"));
                badge->hide();
                content->setEnabled(false);
                formTab->setEnabled(false);
                matchTab->setEnabled(false);
                sourceTab->setEnabled(false);
                saveButton->setEnabled(false);
                inspectButton->setEnabled(false);
                footer->setText(Desk::tr("Reload or choose another folder."));
            }
            Prompts::warning(this,Desk::tr("Operation failed"),result.error);
            return;
        }
        done(result);
    });
    watcher->setFuture(QtConcurrent::run(std::move(task)));
}

void Window::openLocation(const Location &loc, QString preferred)
{
    const auto target = loc;
    run(target.type == Location::Remote ? Desk::tr("Connecting via SSH…") : Desk::tr("Reading folder…"),
        [target,preferred] {return Storage::openDirectory(target,preferred);},
        [this,target,preferred](const Result &result) {showDirectory(target,result,preferred);});
}

void Window::showDirectory(const Location &target, const Result &result, const QString &preferred)
{
    if (!locations.contains(target)) {
        locations << target;
        storeSettings();
    }
    location = int(locations.indexOf(target));
    files = result.files;
    folderKeys = result.identities;
    present(result.selectedName(preferred),result.file);
}

void Window::chooseFile(const QString &next)
{
    const auto loc = locations.at(location);
    run(Desk::tr("Reading file…"),[loc,next] {return Storage::load(loc,next);},[this,next](const Result &r) {
        if (!saved.exists) files.removeAll(file);
        present(next,r.file);
    });
}

void Window::present(const QString &next, const Snapshot &value, bool create)
{
    ready = true;
    creating = create;
    saved = value;
    file = next;
    current = -1;
    formDirty = false;
    changing = true;
    raw = false;
    conditions = false;
    lastHost = lastMatch = 0;
    updateModeLabels();
    documentLoaded = false;
    initialLines = int(saved.bytes.count('\n')) + 1;
    editor->clear();
    editor->document()->setModified(false);
    search->clear();
    changing = false;
    content->setEnabled(true);
    formTab->setEnabled(true);
    matchTab->setEnabled(true);
    sourceTab->setEnabled(true);
    inspectButton->setEnabled(true);
    badge->show();
    refreshRail();
    updateTitle();
    repaintList(0);
    changeTab(false,false);
    if (preferences.sourceFirst || (hosts.isEmpty() && !saved.bytes.trimmed().isEmpty())) changeTab(true,false);
    updateState();
    QTimer::singleShot(0,this,[this] {updateTitle();});
}

bool Window::modified() const
{
    return ready && (creating || formDirty || editor->document()->isModified());
}

void Window::guard(Action action)
{
    if (working) return;
    if (!modified()) {action(); return;}
    switch (Prompts::unsaved(this,file)) {
    case Prompts::SaveChoice::Save: save(std::move(action)); break;
    case Prompts::SaveChoice::Discard: action(); break;
    case Prompts::SaveChoice::Cancel: break;
    }
}

void Window::closeEvent(QCloseEvent *event)
{
    if (working) {event->ignore(); return;}
    if (!modified()) {event->accept(); return;}
    event->ignore();
    guard([this] {
        ready = false;
        QTimer::singleShot(0,this,[this] {close();});
    });
}

void Window::save(Action then)
{
    if (!ready || working) return;
    if (!raw && formDirty && current >= 0 && current < hosts.size()) {
        const auto values = fields();
        for (int i = 0; i < Config::Count; ++i) {
            if (values[i] == hosts.at(current).values[i] || !groups[i]->isVisible() ||
                !fieldErrors[i] || fieldErrors[i]->isHidden()) continue;
            if (i == Config::Alias) matchEditor->focusInput();
            else { edits[i]->setFocus(); edits[i]->selectAll(); }
            return;
        }
    }
    commitForm();
    const QString contentText = text();
    int line = 0;
    const auto problem = Config::check(contentText,saved.text(),&line);
    if (!problem.isEmpty()) {
        // Leave the user at the invalid control when the error is in this form.
        if (!raw && current >= 0 && current < hosts.size()) {
            for (int i = 0; i < Config::Count; ++i) {
                if (hosts.at(current).lines[i]+1 != line || !groups[i]->isVisible() ||
                    !fieldErrors[i] || fieldErrors[i]->isHidden()) continue;
                if (i == Config::Alias) matchEditor->focusInput();
                else { edits[i]->setFocus(); edits[i]->selectAll(); }
                return;
            }
        }
        Prompts::warning(this,Desk::tr("Check configuration"),problem);
        selectLine(line);
        return;
    }
    const auto before = saved;
    const auto bytes = before.encode(contentText);
    const auto loc = locations.at(location);
    const auto target = file;
    if (before.exists && bytes == before.bytes) {
        editor->document()->setModified(false);
        updateState();
        if (then) then();
        return;
    }
    run(Desk::tr("Saving…"),[loc,target,before,bytes] {return Storage::save(loc,target,before,bytes);},
        [this,then=std::move(then)](const Result &r) {
            creating = false;
            saved = r.file;
            editor->document()->setModified(false);
            if (!raw && current >= 0) showHost(current);
            updateState();
            showNotice(Desk::tr("Saved %1").arg(file));
            if (then) then();
        });
}

void Window::showNotice(const QString &message)
{
    notice->setText(message);
    if (!message.isEmpty()) timer->start(4200);
}

void Window::updateState()
{
    if (!ready) return;
    const bool dirty = modified();
    setWindowTitle((dirty ? "* " : "") + file + "  ·  " + locations.at(location).label() + "  —  SSH Desk");
    saveButton->setEnabled(dirty || !saved.exists);
    badge->setText(dirty ? Desk::tr("Unsaved") : saved.exists ? Desk::tr("Saved") : Desk::tr("New"));
    mark(badge,dirty);
    if (raw && editor->document()->isModified()) formTab->setText(Desk::tr("Hosts"));
    if (file != "config")
        footer->setText(Desk::tr("Use Include to load this file from your main config."));
    else if (!saved.exists)
        footer->setText(Desk::tr("Saving will create this file."));
    else if (locations.at(location).type == Location::Local && !locations.at(location).isHome())
        footer->setText(Desk::tr("Use ssh -F to select a custom config."));
    else footer->clear();
    const int lines = documentLoaded ? editor->blockCount() : initialLines;
    stats->setText((lines == 1 ? Desk::tr("1 line") : Desk::tr("%1 lines").arg(lines))
                   + "     UTF-8     " + (saved.bytes.contains("\r\n") ? "CRLF" : "LF"));
}

void Window::updateTitle()
{
    if (!ready) return;
    const auto dir = locations.at(location).displayPath();
    path->setToolTip(dir.toHtmlEscaped());
    path->setText(path->fontMetrics().elidedText(dir,Qt::ElideMiddle,qMax(130,workspace->width()-54)));
    name->setText(name->fontMetrics().elidedText(file,Qt::ElideMiddle,qMax(110,workspace->width()-390)));
    name->setToolTip(file);
}

void Window::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    updateTitle();
    updateHeading();
}

void Window::updateHeading()
{
    if (current < 0 || current >= hosts.size()) return;
    // Keep long conditions in the selectable preview. The header locates the
    // same rule in the source even when several rules start with one host.
    QString title = edits[0]->text();
    if (conditions) title = current == 0 ? Desk::tr("Global")
        : Desk::tr("Match rule · Line %1").arg(hosts.at(current).begin+1);
    heading->setText(heading->fontMetrics().elidedText(title,Qt::ElideMiddle,qMax(100,heading->width())));
    heading->setToolTip(title.toHtmlEscaped());
}


void Window::changeTab(bool source, bool focus, bool other)
{
    if (!ready) return;
    if (!raw) commitForm();
    if (source) ensureDocument();
    if (!source && (raw || other != conditions)) {
        const bool switched = conditions != other;
        if (switched) {
            (conditions ? lastMatch : lastHost) = current;
            conditions = other;
            search->clear();
            updateModeLabels();
        }
        repaintList(switched ? (conditions ? lastMatch : lastHost) : current,
                    raw ? editor->textCursor().blockNumber() : -1);
    }
    raw = source;
    formTab->setChecked(!source && !conditions);
    matchTab->setChecked(!source && conditions);
    sourceTab->setChecked(source);
    pages->setCurrentIndex(source ? 1 : 0);
    if (focus && source) editor->setFocus();
    if (focus && !source && current >= 0) {
        if (conditions && !current) entries->setFocus();
        else matchEditor->focusInput();
    }
    updateState();
}

QString Window::text() const
{
    return documentLoaded ? editor->toPlainText() : saved.text();
}

void Window::ensureDocument()
{
    if (documentLoaded) return;
    changing = true;
    editor->setPlainText(saved.text());
    editor->document()->setModified(false);
    documentLoaded = true;
    changing = false;
}

void Window::parseBlocks(const QString &value)
{
    parsedText = value;
    hosts = Config::hosts(value,conditions,&identityPaths);
    for (auto &path : identityPaths) path = Config::identityPath(path);
    identityPaths << folderKeys << "none";
    identityPaths.removeDuplicates();
    setChoices(identity,identityPaths);
    hostAliases.clear();
    if (!conditions) {
        for (const auto &host : std::as_const(hosts)) {
            for (const auto &alias : host.values[0].simplified().split(' ',Qt::SkipEmptyParts))
                if (Config::simpleAlias(alias)) hostAliases << alias;
        }
        hostAliases.removeDuplicates();
    }
}

void Window::repaintList(int selection, int cursorLine)
{
    changing = true;
    parseBlocks(text());
    entries->clear();
    current = -1;
    for (int i = 0; i < hosts.size(); ++i) {
        if (cursorLine >= 0 && hosts.at(i).begin <= cursorLine && cursorLine < hosts.at(i).end) selection = i;
        row(entries,{}, {},conditions ? (i == 0 ? File : Sliders) : Terminal);
        updateRow(i,hosts.at(i).values);
    }
    hostPages->setCurrentIndex(hosts.isEmpty() ? 0 : 1);
    const int selected = hosts.isEmpty() ? -1 : qBound(0,selection,int(hosts.size())-1);
    entries->setCurrentRow(selected);
    showHost(selected);
    filterHosts();
    changing = false;
}

void Window::updateRow(int index, const Config::Values &v)
{
    auto *item = entries->item(index);
    if (!item) return;
    if (conditions) {
        item->setText(index ? v[0] : Desk::tr("Global"));
        item->setData(Detail,index ? "Match" : Desk::tr("Applies to all connections"));
        item->setToolTip(item->text().toHtmlEscaped());
        return;
    }
    const auto alias = v[0].isEmpty() ? Desk::tr("Unnamed host") : v[0];
    QString detail = v[Config::HostName];
    if (detail.isEmpty() && Config::simpleAlias(alias)) detail = alias;
    if (!detail.isEmpty()) {
        if (detail.contains(':') && !detail.startsWith('[') && !v[Config::Port].isEmpty())
            detail = "[" + detail + "]";
        if (!v[Config::User].isEmpty()) detail.prepend(v[Config::User] + '@');
        if (!v[Config::Port].isEmpty()) detail += ':' + v[Config::Port];
    } else detail = Desk::tr("Pattern");
    item->setText(alias);
    item->setToolTip((alias + "\n" + detail).toHtmlEscaped());
    item->setData(Detail,detail);
}

void Window::filterHosts()
{
    const auto term = search->text().trimmed();
    int count = 0, first = -1;
    for (int i = 0; i < entries->count(); ++i) {
        auto *item = entries->item(i);
        const bool found = item->text().contains(term,Qt::CaseInsensitive)
            || item->data(Detail).toString().contains(term,Qt::CaseInsensitive);
        item->setHidden(!found);
        if (found) {
            if (first < 0) first = i;
            ++count;
        }
    }
    // Editing a hidden selection could change global options by mistake.
    formArea->setEnabled(count > 0);
    if (first >= 0 && (!entries->currentItem() || entries->currentItem()->isHidden())) {
        entries->setCurrentRow(first);
        if (changing && current != first) showHost(first);
    }
    noResults->setVisible(count == 0);
    entries->setVisible(count != 0);
    formTab->setText(conditions ? Desk::tr("Hosts") : Desk::tr("Hosts  %1").arg(entries->count()));
}

void Window::checkField(int index)
{
    auto *warning = fieldErrors[index];
    if (!warning) return;
    auto *edit = edits[index];
    const auto rule = ValueRules::forKey(fieldKeys[index]->text());
    const QString value = edit->text().trimmed();
    QString problem = value.isEmpty() && index != Config::Alias ? QString() : rule.error(value);
    if (index == Config::HostName) {
        const auto login = problem.isEmpty() ? ValueRules::Login{} : ValueRules::splitLogin(value);
        const auto user = edits[Config::User]->text().trimmed(), port = edits[Config::Port]->text().trimmed();
        const bool conflict = (!login.user.isEmpty() && !user.isEmpty() && user != login.user)
                           || (!login.port.isEmpty() && !port.isEmpty() && port != login.port);
        splitLogin->setVisible(!login.host.isEmpty() && !conflict);
        if (!login.host.isEmpty()) problem = conflict ?
            Desk::tr("The pasted login differs from the user or port below. Clear the conflicting field to split it.") :
            Desk::tr("Use Split address to fill the host, user and port.");
    }
    if (index == Config::ProxyJump) markInvalid(jumpChoices,!problem.isEmpty());
    markInvalid(edit,!problem.isEmpty());
    edit->setToolTip(problem.isEmpty() ? rule.hint : problem);
    edit->setAccessibleDescription(edit->toolTip());
    warning->setText(problem);
    warning->setVisible(!problem.isEmpty());
}

void Window::showHost(int index)
{
    const bool keepConditions = conditions && index > 0 && current == index && index < hosts.size()
        && edits[0]->text().trimmed() == hosts.at(index).values[Config::Alias];
    current = index;
    formDirty = false;
    if (index < 0 || index >= hosts.size()) return;
    const auto &host = hosts.at(index);
    const bool global = conditions && index == 0;
    auto aliases = hostAliases;
    for (const auto &alias : host.values[0].simplified().split(' ',Qt::SkipEmptyParts)) aliases.removeAll(alias);
    advanced->setAliases(aliases);
    setChoices(jumpChoices,aliases);
    for (int i = 0; i < Config::Count; ++i) {
        groups[i]->setVisible(!conditions || (!global && i == 0));
        if (i == Config::Alias && keepConditions) continue;
        const QSignalBlocker block(edits[i]);
        if (i == Config::IdentityFile) identity->setCurrentIndex(-1);
        if (i == Config::ProxyJump) jumpChoices->setCurrentIndex(-1);
        edits[i]->setText(i == Config::IdentityFile ? Config::identityPath(host.values[i]) : host.values[i]);
        checkField(i);
    }
    checkField(Config::HostName);
    if (!keepConditions) matchEditor->load(conditions && !global);
    updateHeading();
    copy->setVisible(!conditions);
    copy->setEnabled(Config::simpleAlias(host.values[Config::Alias]));
    removeRule->setVisible(!global);
    browseIdentity->setVisible(locations.at(location).type != Location::Remote);
    previewBlock();
}

void Window::previewBlock()
{
    // Advanced and the short form project the same working copy. A pending
    // basic edit and a new repeated directive must both survive the next edit.
    auto ref = hosts.at(current);
    auto part = parsedText.mid(ref.offset,ref.limit-ref.offset);
    if (formDirty) {
        ref.offset = 0;
        ref.limit = int(part.size());
        part = Config::edit(part,ref,fields());
    }
    advanced->setBlock(part,ref.begin < 0,locations.at(location),identityPaths);
}

void Window::editBlock(const QString &value)
{
    if (raw || current < 0 || current >= hosts.size()) return;
    const auto &old = hosts.at(current);
    QString next = parsedText;
    next.replace(old.offset,old.limit-old.offset,value);
    formDirty = false;
    replaceText(next);
    parseBlocks(next);
    showHost(current);
    updateRow(current,hosts.at(current).values);
}

Config::Values Window::fields() const
{
    Config::Values v;
    for (int i = 0; i < Config::Count; ++i) v[i] = edits[i]->text().trimmed();
    // Preserve the original quotes when another field was edited.
    if (current >= 0 && current < hosts.size()) {
        const auto &stored = hosts.at(current).values[Config::IdentityFile];
        if (v[Config::IdentityFile] == Config::identityPath(stored)) v[Config::IdentityFile] = stored;
    }
    return v;
}

void Window::commitForm()
{
    if (raw || !formDirty || current < 0 || current >= hosts.size()) return;
    const auto next = Config::edit(text(),hosts.at(current),fields());
    formDirty = false;
    replaceText(next);
    parseBlocks(next);
    if (current < hosts.size()) {
        updateRow(current,hosts.at(current).values);
        showHost(current);
    }
}

void Window::replaceText(const QString &text)
{
    ensureDocument();
    const auto previous = editor->toPlainText();
    if (previous == text) return;
    // Keep only the changed span in the undo history. Boundaries must not
    // split UTF-16 surrogate pairs shared by two different characters.
    const int shorter = int(qMin(previous.size(),text.size()));
    int first = 0, tail = 0;
    while (first < shorter && previous.at(first) == text.at(first)) ++first;
    if (first && previous.at(first-1).isHighSurrogate()) --first;
    while (tail < shorter-first && previous.at(previous.size()-tail-1) == text.at(text.size()-tail-1))
        ++tail;
    if (tail && previous.at(previous.size()-tail).isLowSurrogate()) --tail;
    changing = true;
    QTextCursor cursor(editor->document());
    cursor.beginEditBlock();
    cursor.setPosition(first);
    cursor.setPosition(int(previous.size())-tail,QTextCursor::KeepAnchor);
    cursor.insertText(text.mid(first,text.size()-first-tail));
    cursor.endEditBlock();
    changing = false;
    updateState();
}

void Window::addHost(bool match)
{
    if (!ready || working) return;
    if (raw || conditions != match) changeTab(false,false,match);
    commitForm();
    QString alias = match ? "host" : "new-host";
    int n = 2;
    while (!match && std::any_of(hosts.cbegin(),hosts.cend(),[&](const Config::Host &host) {
        return host.values[0].compare(alias,Qt::CaseInsensitive) == 0;
    })) alias = "new-host-" + QString::number(n++);
    search->clear();
    replaceText(Config::insert(text(),alias,match));
    repaintList(match ? 1 : 0);
    matchEditor->focusInput();
}

void Window::removeHost()
{
    if (current < 0 || current >= hosts.size()) return;
    if (conditions) {
        if (!current || !Prompts::deleteMatch(this,edits[0]->text())) return;
    } else if (!Prompts::deleteHost(this,edits[0]->text())) return;
    formDirty = false;
    replaceText(Config::remove(text(),hosts.at(current)));
    repaintList(current);
}

void Window::selectLine(int number)
{
    changeTab(true);
    QTextCursor cursor(editor->document()->findBlockByNumber(qMax(0,number-1)));
    cursor.select(QTextCursor::LineUnderCursor);
    editor->setTextCursor(cursor);
    editor->centerCursor();
}

void Window::inspectFile()
{
    if (working || !ready) return;
    commitForm();
    const auto issues = Config::inspect(text());
    DialogFrame dialog(this,Desk::tr("Offline check"),Check);
    dialog.setObjectName("inspection");
    dialog.setMinimumWidth(540);
    auto *body = dialog.body();
    body->setSpacing(12);
    const auto errors = std::count_if(issues.cbegin(),issues.cend(),[](const auto &i){ return !i.warning; });
    auto *summary = label(issues.isEmpty() ? Desk::tr("No syntax issues found") :
        Desk::tr("%1 errors, %2 suggestions").arg(errors).arg(issues.size()-errors),"h2");
    body->addWidget(summary);
    auto *scope = label(Desk::tr("Current file only. No SSH connection, command execution or Include expansion."),"sub");
    scope->setWordWrap(true);
    body->addWidget(scope);
    auto *list = new QListWidget;
    list->setObjectName("issueList");
    list->setWordWrap(true);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    list->setMinimumHeight(135);
    int firstError = -1;
    for (const auto &issue : issues) {
        auto *item = new QListWidgetItem(list);
        const auto type = issue.warning ? Desk::tr("Suggestion") : Desk::tr("Error");
        const auto title = type + "   ·   " + Desk::tr("Line %1").arg(issue.line) + "    " + issue.key;
        item->setIcon(icon(Info,issue.warning ? tone("#9c6614","#edc26c") : tone("#c53947","#ff8894")));
        item->setText(title + "\n" + issue.message);
        item->setToolTip(issue.message.toHtmlEscaped());
        item->setData(Qt::UserRole,issue.line);
        if (firstError == -1 && !issue.warning) firstError = list->count()-1;
    }
    body->addWidget(list,1);
    list->setVisible(!issues.isEmpty());
    auto *actions = new QHBoxLayout;
    actions->addStretch();
    auto *close = button(Desk::tr("Close"),Close,issues.isEmpty() ? "primary" : "quiet");
    connect(close,&QPushButton::clicked,&dialog,&QDialog::reject);
    actions->addWidget(close);
    if (!issues.isEmpty()) {
        list->setCurrentRow(qMax(0,firstError));
        auto *locate = button(Desk::tr("Go to line"),Code,"primary");
        actions->addWidget(locate);
        locate->setDefault(true);
        connect(list,&QListWidget::itemActivated,&dialog,&QDialog::accept);
        connect(locate,&QPushButton::clicked,&dialog,&QDialog::accept);
        list->setFocus();
    }
    body->addLayout(actions);
    if (!issues.isEmpty()) dialog.resize(600,qBound(340,230+int(issues.size())*62,518));
    if (dialog.exec() == QDialog::Accepted && list->currentItem())
        selectLine(list->currentItem()->data(Qt::UserRole).toInt());
}

void Window::goToSource()
{
    commitForm();
    if (current < 0 || current >= hosts.size()) return;
    const int lineno = qMax(0,hosts.at(current).begin);
    changeTab(true);
    editor->setTextCursor(QTextCursor(editor->document()->findBlockByNumber(lineno)));
    editor->centerCursor();
}

void Window::copyCommand()
{
    const auto &loc = locations.at(location);
    const auto alias = fields()[0];
    const bool standard = (loc.isHome() || loc.path == "~/.ssh") && file == "config";
    QString path = loc.path + '/' + file;
    if (loc.type == Location::Local) path = QDir::toNativeSeparators(path);
    auto command = Config::command(path,alias,standard);
    if (command.isEmpty() && loc.type != Location::Local && path.startsWith("~/") &&
        !path.contains('"') && !path.contains('$') && !path.contains(QChar(96)) &&
        !path.contains('\\') && Config::simpleAlias(alias))
        command = "ssh -F \"$HOME/" + path.mid(2) + "\" " + alias;
    if (command.isEmpty()) { showNotice(Desk::tr("Specify the destination in a terminal for this rule.")); return; }
    QApplication::clipboard()->setText(command);
    showNotice(loc.type == Location::Local ? Desk::tr("Command copied") : Desk::tr("Copied. Run the command in a terminal on %1.").arg(loc.type == Location::Wsl ? "WSL " + loc.endpoint : loc.endpoint));
}
