// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#include "preferences.h"
#include "design.h"
#include "frame.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QGridLayout>
#include <QLabel>
#include <QLibraryInfo>
#include <QLocale>
#include <QPushButton>
#include <QSettings>
#include <QTranslator>
#include <QVBoxLayout>

namespace {
constexpr int minFont = 11, maxFont = 26;
}

Preferences Preferences::load()
{
    Preferences p;
    QSettings settings;
    const auto language = settings.value("ui/language").toString();
    if (language == "zh_CN" || language == "en") p.language = language;
    const auto theme = settings.value("ui/theme").toString();
    if (theme == "dark" || theme == "light") p.theme = theme;
    p.sourceFirst = settings.value("editor/sourceFirst",false).toBool();
    p.lineNumbers = settings.value("editor/lineNumbers",true).toBool();
    const int size = settings.value("editor/fontSize",p.fontSize).toInt();
    if (size >= minFont && size <= maxFont) p.fontSize = size;
    return p;
}

bool Preferences::save() const
{
    QSettings settings;
    settings.setValue("ui/language",language);
    settings.setValue("ui/theme",theme);
    settings.setValue("editor/sourceFirst",sourceFirst);
    settings.setValue("editor/lineNumbers",lineNumbers);
    settings.setValue("editor/fontSize",fontSize);
    settings.sync();
    return settings.status() == QSettings::NoError;
}

void Preferences::applyLanguage() const
{
    const auto systemLanguage = QLocale::system().uiLanguages().value(0);
    const bool chinese = language == "zh_CN" || (language == "system" &&
                         QLocale(systemLanguage).language() == QLocale::Chinese);
    static QTranslator *appText = nullptr;
    static QTranslator *qtText = nullptr;
    if (chinese == bool(appText)) return;
    if (!chinese) {
        for (auto *translator : {appText,qtText}) {
            QCoreApplication::removeTranslator(translator);
            delete translator;
        }
        appText = qtText = nullptr;
        return;
    }
    qtText = new QTranslator(qApp);
    if (qtText->load("qtbase_zh_CN",QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        QCoreApplication::installTranslator(qtText);
    appText = new QTranslator(qApp);
    if (appText->load(":/desk/i18n/sshdesk_zh_CN.qm"))
        QCoreApplication::installTranslator(appText);
}

bool Preferences::edit(QWidget *parent)
{
    using namespace Design;
    DialogFrame dialog(parent,Desk::tr("Settings"),Settings);
    dialog.setObjectName("preferences");
    dialog.setMinimumWidth(490);
    auto *outer = dialog.body();
    outer->setSpacing(17);

    auto *panel = new QWidget;
    panel->setObjectName("panel");
    panel->setAttribute(Qt::WA_StyledBackground);
    auto *grid = new QGridLayout(panel);
    grid->setContentsMargins(17,16,17,16);
    grid->setHorizontalSpacing(24);
    grid->setVerticalSpacing(13);
    grid->setColumnStretch(1,1);
    auto option = [grid](int row, const QString &id, const QString &title) {
        auto *c = choice();
        c->setObjectName(id);
        c->setAccessibleName(title);
        auto *caption = label(title,"field");
        caption->setBuddy(c);
        grid->addWidget(caption,row,0);
        grid->addWidget(c,row,1);
        return c;
    };
    auto *themes = new QButtonGroup(&dialog);
    auto *selector = new QWidget;
    selector->setObjectName("themeSelector");
    selector->setAttribute(Qt::WA_StyledBackground);
    auto *choices = new QHBoxLayout(selector);
    choices->setContentsMargins(3,3,3,3);
    choices->setSpacing(2);
    auto addMode = [&](const QString &mode, const QString &title, Icon symbol) {
        auto *b = button(title,symbol,"themeOption");
        b->setProperty("theme",mode);
        b->setCheckable(true);
        b->setFixedHeight(33);
        themes->addButton(b);
        choices->addWidget(b,1);
        QObject::connect(b,&QPushButton::toggled,&dialog,[mode](bool checked) {
            if (checked) setTheme(mode);
        });
    };
    addMode("light",Desk::tr("Light"),Sun);
    addMode("dark",Desk::tr("Dark"),Moon);
    addMode("system",Desk::tr("System"),Monitor);
    grid->addWidget(label(Desk::tr("Theme"),"field"),0,0);
    grid->addWidget(selector,0,1);
    auto *lang = option(1,"uiLanguage",Desk::tr("Language"));
    lang->addItem(Desk::tr("System default"),"system");
    lang->addItem("简体中文","zh_CN");
    lang->addItem("English","en");
    auto *view = option(2,"defaultView",Desk::tr("Default view"));
    view->addItem(Desk::tr("Hosts"));
    view->addItem(Desk::tr("Source"));
    auto *size = option(3,"sourceFont",Desk::tr("Source font size"));
    for (int n = minFont; n <= maxFont; ++n) size->addItem(QString::number(n)+" px",n);
    size->setMaxVisibleItems(7);
    auto *numbers = new QCheckBox(Desk::tr("Show line numbers"));
    numbers->setObjectName("lineNumbers");
    grid->addWidget(numbers,4,1);
    outer->addWidget(panel);
    auto fill = [=](const Preferences &p) {
        for (auto *b : themes->buttons())
            if (b->property("theme").toString() == p.theme) b->setChecked(true);
        lang->setCurrentIndex(lang->findData(p.language));
        view->setCurrentIndex(p.sourceFirst ? 1 : 0);
        size->setCurrentIndex(size->findData(p.fontSize));
        numbers->setChecked(p.lineNumbers);
    };
    fill(*this);

    auto *actions = new QHBoxLayout;
    auto *reset = button(Desk::tr("Reset"),Refresh,"quiet");
    auto *cancel = button(Desk::tr("Cancel"),Close,"quiet");
    auto *apply = button(Desk::tr("Apply"),Check,"primary");
    apply->setDefault(true);
    actions->addWidget(reset);
    actions->addStretch();
    actions->addWidget(cancel);
    actions->addWidget(apply);
    outer->addLayout(actions);
    QObject::connect(reset,&QPushButton::clicked,&dialog,[fill] {fill(Preferences{});});
    QObject::connect(cancel,&QPushButton::clicked,&dialog,&QDialog::reject);
    QObject::connect(apply,&QPushButton::clicked,&dialog,&QDialog::accept);
    if (dialog.exec() != QDialog::Accepted) {
        setTheme(theme);
        return false;
    }
    theme = themes->checkedButton()->property("theme").toString();
    language = lang->currentData().toString();
    sourceFirst = view->currentIndex() == 1;
    fontSize = size->currentData().toInt();
    lineNumbers = numbers->isChecked();
    return true;
}
