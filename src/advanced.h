// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#pragma once

#include "config.h"
#include "storage.h"
#include <QWidget>

class QListWidget;
class QLineEdit;
class QPushButton;
class QLabel;

class Advanced final : public QWidget {
    Q_OBJECT
public:
    Advanced();
    void setBlock(const QString &text, bool global,
                  const Location &folder, const QStringList &keys);
    void retranslate();
    void setAliases(const QStringList &values) { aliases = values; }

signals:
    void edited(const QString &text);

private:
    void edit(int index, const QString &suggestion = {});
    void filter();
    void refreshTitle();
    void contextMenu(const QPoint &pos);
    void remove(int index);

    Config::Block block{QString()};
    Location folder;
    QStringList keys, aliases;
    bool global = false;
    QPushButton *toggle;
    QPushButton *add;
    QLabel *count;
    QListWidget *configured;
    QWidget *catalog;
    QLineEdit *search;
    QListWidget *choices;
    QLabel *noMatches;
};
