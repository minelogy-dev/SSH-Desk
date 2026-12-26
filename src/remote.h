// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#pragma once

#include "storage.h"
#include "frame.h"

class QVBoxLayout;
class QComboBox;
class QLineEdit;
class QLabel;
class QPushButton;

class RemoteDialog final : public DialogFrame {
public:
    explicit RemoteDialog(QWidget *parent, const QString &currentFile, const QString &currentAlias,
                          const Location &existing = {});
    Location location() const { return target; }
    const Result &listing() const { return opened; }
    void reject() override;

private:
    QLineEdit *fileRow(QVBoxLayout *layout, bool config);
    void updateAliases();
    void updateHint();
    bool checkDestination(bool required = false);
    void connectNow();
    void setBusy(bool busy);

    QString availableFile;
    QString availableAlias;
    bool editing = false;
    bool connecting = false;
    Location target;
    Result opened;
    QComboBox *address = nullptr;
    QLineEdit *port = nullptr;
    QLineEdit *directory = nullptr;
    QLineEdit *configPath = nullptr;
    QComboBox *identities = nullptr;
    QLineEdit *keyPath = nullptr;
    QLabel *hint = nullptr;
    QLabel *error = nullptr;
    QLabel *count = nullptr;
    QPushButton *submit = nullptr;
    QPushButton *split = nullptr;
    QPushButton *cancel = nullptr;
    QWidget *form = nullptr;
};
