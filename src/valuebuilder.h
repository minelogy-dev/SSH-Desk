// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#pragma once

#include "values.h"
#include <QWidget>

class QComboBox;
class QLineEdit;
class QGridLayout;

// A reversible view of common OpenSSH values. The raw editor remains the
// single source of truth. Unsupported expressions stay in the raw editor.
class ValueBuilder final : public QWidget {
public:
    static bool supports(ValueRules::Form kind);
    explicit ValueBuilder(ValueRules::Form kind, QComboBox *editor, const QStringList &aliases);
    bool load(const QString &text);
    void focusFirst();

private:
    QLineEdit *field(const QString &id, const QString &title, const QString &example,
                     int row, int column, bool numeric = false);
    void compose();
    ValueRules::Form form;
    QComboBox *raw;
    QGridLayout *grid;
    QLineEdit *local = nullptr, *port = nullptr, *target = nullptr, *targetPort = nullptr;
    QComboBox *units = nullptr, *jump = nullptr;
};
