// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#pragma once
#include <QIcon>
#include <QWidget>
class QApplication;
class QPushButton;
class QLabel;
class QPlainTextEdit;
class QComboBox;
class QLineEdit;
namespace Design {
enum Icon {
    Logo, Folder, Monitor, Terminal, Server, File, Plus, Refresh, Save, Code, Card,
    Trash, Copy, Search, Back, Arrow, Menu, Close, Check, AddFolder, Key, Link, Info, Edit, Settings,
    Sun, Moon, Up, Down, Sliders, Help
};
QIcon icon(Icon glyph, const QString &color = {});
void install(QApplication &app);
void installTheme(QApplication &app);
void setTheme(const QString &mode);
bool isDark();
inline const char *tone(const char *light, const char *dark) { return isDark() ? dark : light; }
QPushButton *button(const QString &text, Icon glyph, const QString &style = "normal",
                    const QString &tip = {});
QLabel *label(const QString &text, const QString &style = "body");
QWidget *line(bool vertical = false);
void restrictDigits(QLineEdit *input, const QString &pattern);
void markInvalid(QWidget *widget, bool invalid);
QComboBox *choice();
QComboBox *editableChoice(const QString &id);
void setChoices(QComboBox *box, const QStringList &items);
class SourceEdit;
class Source : public QWidget {
public:
    Source();
    QPlainTextEdit *editor() const;
    void configure(int fontSize, bool lineNumbers);
private:
    SourceEdit *edit;
};
}
