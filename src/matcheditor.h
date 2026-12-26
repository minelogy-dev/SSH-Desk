// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#pragma once

#include "values.h"
#include <QWidget>

class QLineEdit;
class QLabel;
class QPushButton;
class QVBoxLayout;
class MatchRow;

// The same line edit backs Host and Match. Only the latter gets a structured
// view, so existing navigation, unsaved changes and source undo stay shared.
class MatchEditor final : public QWidget {
public:
    explicit MatchEditor(QLineEdit *line);
    void load(bool showConditions);
    void retranslate();
    void focusInput();

private:
    void showMode(bool asFields);
    void addRow(const ValueRules::Criterion &term);
    void compose();
    void refresh();

    QLineEdit *raw;
    QPushButton *mode;
    QPushButton *add;
    QWidget *panel;
    QVBoxLayout *rows;
    QList<MatchRow *> items;
    QLabel *help;
    QLabel *preview;
    bool active = false;
    bool guided = false;
    bool writing = false;
};
