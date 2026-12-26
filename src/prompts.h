// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#pragma once

#include <QStringList>

class QWidget;
class QWindow;

namespace Prompts {
enum class SaveChoice { Cancel, Discard, Save };

QString newFile(QWidget *parent, const QStringList &files);
bool deleteHost(QWidget *parent, const QString &alias);
bool deleteMatch(QWidget *parent, const QString &pattern);
bool deleteOption(QWidget *parent, const QString &key);
bool removeFolder(QWidget *parent, const QString &folder);
SaveChoice unsaved(QWidget *parent, const QString &file);
void warning(QWidget *parent, const QString &title, const QString &message, QWindow *nativeOwner = nullptr);
}
