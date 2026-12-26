// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#pragma once

#include <QMainWindow>
#include <QDialog>
#include "design.h"

class QAbstractButton;
class QVBoxLayout;

// A modal keeps its own accept/reject behavior, with a draggable caption
// and a single close action shared by all application-owned dialogs.
class DialogFrame : public QDialog {
public:
    DialogFrame(QWidget *parent, const QString &title, Design::Icon glyph);
    QVBoxLayout *body() const { return contents; }

protected:
    QAbstractButton *closeButton;
#ifdef Q_OS_WIN
    void showEvent(QShowEvent *event) override;
    bool nativeEvent(const QByteArray &type, void *message, qintptr *result) override;
#endif
private:
    QWidget *bar;
    QVBoxLayout *contents;
};

// Client-side decorations. Let the window manager perform moves, resizes
// and maximize/restore so multi-monitor coordinates stay native.
class WindowFrame : public QMainWindow {
public:
    WindowFrame();

protected:
    QWidget *titleBar(QWidget *brand, QWidget *caption);
    void changeEvent(QEvent *event) override;
#ifdef Q_OS_WIN
    void showEvent(QShowEvent *event) override;
    bool nativeEvent(const QByteArray &type, void *message, qintptr *result) override;
#endif

private:
    void toggleMaximized();
    void refreshControls();
    QWidget *bar = nullptr;
    QAbstractButton *maximizeButton = nullptr;
    QAbstractButton *minimizeButton = nullptr;
    QAbstractButton *closeButton = nullptr;
};
