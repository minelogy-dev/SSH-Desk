// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#pragma once

#include <QCoreApplication>
#include <QString>

class QWidget;

// One translation context for the shared OpenSSH vocabulary.
class Desk {
    Q_DECLARE_TR_FUNCTIONS(Desk)
};

struct Preferences {
    QString language = "system";
    QString theme = "system";
    bool sourceFirst = false;
    int fontSize = 15;
    bool lineNumbers = true;

    static Preferences load();
    bool save() const;
    bool edit(QWidget *parent);
    void applyLanguage() const;
};
