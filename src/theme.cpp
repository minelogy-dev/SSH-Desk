// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#include "design.h"

#include <QApplication>
#include <QStyleHints>
#include <QPalette>

namespace Design {
namespace {
QString selectedMode;
bool dark = false;
bool systemDark = false;

// Use the same colors in Qt's native paint paths, our custom painters and
// the stylesheet. Resolve the stylesheet only on an actual appearance change.
void repaintTheme()
{
    QPalette palette;
    const auto canvas = tone("#f5f7fa","#101722");
    const auto surface = tone("#ffffff","#192432");
    const auto input = tone("#ffffff","#121c29");
    const auto text = tone("#1a3246","#e5edf6");
    const auto subdued = tone("#5e7488","#a5b7c9");
    const auto border = tone("#d6e0e8","#36485b");
    const auto accent = tone("#08786d","#64dfc5");
    const auto focus = tone("#0a9988","#45c9b3");
    const auto hover = tone("#eff5f8","#263749");
    const auto active = tone("#e6f6f1","#183f40");
    const auto muted = tone("#8799aa","#8094aa");
    const auto primary = tone("#087f74","#57d6bf");
    const auto onPrimary = tone("#ffffff","#092925");
    palette.setColor(QPalette::Window, QColor(canvas));
    palette.setColor(QPalette::Base, QColor(surface));
    palette.setColor(QPalette::AlternateBase, QColor(hover));
    palette.setColor(QPalette::Button, QColor(surface));
    palette.setColor(QPalette::Light, QColor(tone("#ffffff","#46586c")));
    palette.setColor(QPalette::Midlight, QColor(hover));
    palette.setColor(QPalette::Mid, QColor(border));
    palette.setColor(QPalette::Dark, QColor(tone("#9fb2c5","#0d1521")));
    palette.setColor(QPalette::Shadow, QColor(tone("#6e8093","#060c12")));
    for (auto role : {QPalette::WindowText,QPalette::Text,QPalette::ButtonText}) {
        palette.setColor(role,QColor(text));
        palette.setColor(QPalette::Disabled,role,QColor(muted));
    }
    palette.setColor(QPalette::Highlight,QColor("#087f74"));
    palette.setColor(QPalette::HighlightedText,Qt::white);
    palette.setColor(QPalette::Link,QColor(accent));
    palette.setColor(QPalette::PlaceholderText,QColor(muted));
    palette.setColor(QPalette::ToolTipBase,QColor("#23394e"));
    palette.setColor(QPalette::ToolTipText,Qt::white);
    qApp->setPalette(palette);

    QString sheet = QStringLiteral(R"css(
        QToolTip {color:white; background:#23394e; padding:5px; border:0;}
        QDialog[customFrame="true"] {background:@canvas; border:1px solid @frame;}
        QWidget#rail {background:@rail;}
        QWidget#railLine {background:#2a4056;}
        QWidget#header, QWidget#white, QWidget#panel {background:@surface;}
        QWidget#panel {border:1px solid @line; border-radius:12px;}
        QWidget#line {background:@line;}
        QLabel {color:@text; border:0; background:transparent;}
        QLabel#logo {font-size:22px; font-weight:700; color:white;}
        QLabel#section {font-weight:600; font-size:13px; color:#9fb5c9;}
        QCheckBox {color:@text; spacing:8px;}
        QLabel#h1 {font-size:24px; font-weight:700;}
        QLabel#h2 {font-size:18px; font-weight:650;}
        QLabel#sub {font-size:13px; color:@subdued;}
        QLabel#field {font-size:13px; font-weight:600;}
        QLabel#hint, QLabel#remoteHint {font-size:12px; color:@subdued;}
        QLabel#valuePreview {color:@accent; background:@active; padding:10px; border-radius:7px; font-weight:550;}
        QLabel#badge {color:@accent; background:@active; border-radius:6px; padding:4px 9px; font-size:12px;}
        QLabel#unsaved {color:@warning; background:@pending; border-radius:6px; padding:4px 9px; font-size:12px;}
        QLabel#error, QLabel#remoteError {color:@danger; font-size:13px;}
        QPushButton {border:1px solid @border; padding:0 13px; border-radius:7px; background:@surface;
                     font-weight:550; color:@text;}
        QPushButton:hover {background:@hover; border-color:@muted;}
        QPushButton:pressed {background:@line;}
        QPushButton:focus {border-color:@focus;}
        QPushButton:disabled {color:@muted; background:@canvas; border-color:@line;}
        QPushButton#primary {color:@onPrimary; background:@primary; border:1px solid @primary; padding:0 17px;}
        QPushButton#primary:hover {background:@primaryHover;}
        QPushButton#primary:pressed {background:@primaryPressed;}
        QPushButton#primary:disabled {color:@offText; background:@offFill; border-color:@offFill;}
        QPushButton#quiet, QPushButton#danger, QPushButton#accent {background:transparent; border:0; padding:0 7px;}
        QPushButton#quiet {color:@subdued;}
        QPushButton#quiet:hover {background:@hover;}
        QPushButton#danger {color:@danger;}
        QPushButton#danger:hover {background:@dangerHover;}
        QPushButton#accent {color:@accent;}
        QPushButton#accent:hover {background:@active;}
        QPushButton#railAdd, QPushButton#railQuiet {background:transparent; color:#dce7f2; border:0; padding:0 5px;}
        QPushButton#railAdd {border:1px solid #405970; background:#213951; padding:0 10px;}
        QPushButton#railSettings {background:transparent; color:#dce7f2; border:0; text-align:left; padding-left:12px;}
        QPushButton#railQuiet:hover, QPushButton#railAdd:hover, QPushButton#railSettings:hover {background:#2c4760;}
        QPushButton#tab {color:@subdued; border:0; border-radius:0; border-bottom:3px solid transparent;
                         padding:0 4px; background:transparent;}
        QPushButton#tab:hover {color:@accent;}
        QPushButton#tab:checked {color:@accent; border-bottom:3px solid @focus; font-weight:650;}
        QWidget#themeSelector {background:@track; border-radius:8px;}
        QPushButton#themeOption {background:transparent; border:1px solid transparent; color:@subdued;
                                 padding:0 6px; border-radius:6px; font-size:13px;}
        QPushButton#themeOption:hover {background:@hover; color:@text;}
        QPushButton#themeOption:checked {background:@active; color:@accent; border-color:@focus; font-weight:600;}
        QPushButton#themeOption:focus {border-color:@accent;}
        QLineEdit, QComboBox {background:@input; border:1px solid @border; border-radius:7px;
                              padding:5px 10px; min-height:26px; selection-background-color:#087f74;
                              selection-color:white; color:@text;}
        QLineEdit:disabled, QComboBox:disabled {color:@muted;}
        QLineEdit:focus, QComboBox:focus {border:1px solid @focus;}
        QComboBox QLineEdit {border:0; padding:0; min-height:20px; background:transparent;}
        QComboBox::drop-down {border:0; width:28px; background:transparent;}
        QComboBox QAbstractItemView {background:@surface; color:@text; border:1px solid @border; outline:0; padding:3px;}
        QComboBox QAbstractItemView::item {padding:6px; min-height:22px;}
        QComboBox QAbstractItemView::item:selected {color:@accent; background:@active;}
        QLineEdit[invalid="true"], QComboBox[invalid="true"] {border:1px solid @danger;}
        QLineEdit#search {min-height:24px; background:@search;}
        QListWidget, QPlainTextEdit, QScrollArea {border:0; background:transparent; outline:none;}
        QListWidget#issueList {background:@input; border:1px solid @border; border-radius:8px; padding:5px;}
        QListWidget#issueList::item {color:@text; padding:10px; border-radius:5px;}
        QListWidget#issueList::item:hover {background:@hover;}
        QListWidget#issueList::item:selected {background:@active; color:@accent;}
        QPlainTextEdit {color:@text; selection-background-color:#087f74; selection-color:white;}
        QScrollArea > QWidget > QWidget {background:transparent;}
        QScrollBar:vertical {width:9px; margin:0px; background:transparent;}
        QScrollBar::handle:vertical {min-height:27px; background:rgba(128,151,171,120); border-radius:4px;}
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {height:0;}
        QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {background:transparent;}
        QMenu {background:@surface; color:@text; border:1px solid @border; padding:5px;}
        QMenu::item {padding:8px 22px; border-radius:4px;}
        QMenu::item:selected {background:@active; color:@accent;}
        QPlainTextEdit#promptDetails {background:@input; border:1px solid @border; border-radius:7px; padding:7px;}
        QPushButton#destructive {color:@removeInk; background:@removeFill; border:1px solid @removeFill; padding:0 17px;}
        QPushButton#destructive:hover {background:@removeHover; border-color:@removeHover;}
        QPushButton#destructive:pressed {background:@removeDown; border-color:@removeDown;}
    )css");
    const struct { const char *token; const char *color; } values[] = {
        {"@canvas",canvas}, {"@surface",surface}, {"@input",input}, {"@text",text},
        {"@subdued",subdued}, {"@border",border}, {"@accent",accent}, {"@focus",focus},
        {"@hover",hover}, {"@active",active}, {"@muted",muted}, {"@onPrimary",onPrimary},
        {"@primaryHover",tone("#066e65","#77e7d2")}, {"@primaryPressed",tone("#075b55","#39baa7")},
        {"@primary",primary}, {"@offText",tone("#ffffff","#a1c8c4")}, {"@offFill",tone("#86b9b2","#28494b")},
        {"@frame",tone("#c8d4e0","#425467")}, {"@rail",tone("#14283e","#0c1420")},
        {"@line",tone("#dfe6ed","#2e3e50")}, {"@warning",tone("#95570c","#ffc878")},
        {"@pending",tone("#fff1d6","#49341d")}, {"@dangerHover",tone("#fdf0ef","#492634")},
        {"@danger",tone("#b2404b","#ff8894")}, {"@search",tone("#f8fafc","#121c29")},
        {"@removeInk",tone("#ffffff","#39121a")}, {"@removeFill",tone("#b73848","#ff8894")},
        {"@removeHover",tone("#a3293c","#ffa4ac")}, {"@removeDown",tone("#922135","#ed707e")},
        {"@track",tone("#f1f5f8","#101a28")}
    };
    for (const auto &value : values) sheet.replace(QLatin1String(value.token),QLatin1String(value.color));
    qApp->setStyleSheet(sheet);
}
}

bool isDark() { return dark; }

void setTheme(const QString &mode)
{
    const bool next = mode == "dark" || (mode == "system" && systemDark);
    const bool changed = selectedMode.isEmpty() || next != dark;
    selectedMode = mode;
    if (!changed) return;
    dark = next;
    repaintTheme();
}

void installTheme(QApplication &app)
{
    systemDark = app.palette().color(QPalette::Window).lightness() < 128;
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    auto *hints = app.styleHints();
    if (hints->colorScheme() != Qt::ColorScheme::Unknown)
        systemDark = hints->colorScheme() == Qt::ColorScheme::Dark;
    // The platform finishes refreshing its palette after emitting the hint.
    QObject::connect(hints,&QStyleHints::colorSchemeChanged,&app,[](Qt::ColorScheme scheme) {
        if (scheme == Qt::ColorScheme::Unknown) return;
        systemDark = scheme == Qt::ColorScheme::Dark;
        if (selectedMode == "system") setTheme("system");
    },Qt::QueuedConnection);
#endif
    setTheme("system");
}
}
