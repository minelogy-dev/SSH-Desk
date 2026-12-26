// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#pragma once

#include "config.h"
#include "storage.h"
#include "frame.h"
#include "preferences.h"
namespace Design { class Source; }
#include <functional>

class Advanced;
class MatchEditor;
class QComboBox;
class QListWidget;
class QLineEdit;
class QLabel;
class QPushButton;
class QPlainTextEdit;
class QStackedWidget;
class QTimer;

class Window : public WindowFrame {
public:
    explicit Window(const Location &initial = Location::home(), bool remember = true);
    void openLocation(const Location &loc, QString preferred = {});
    bool busy() const { return working; }
    bool modified() const;

protected:
    void changeEvent(QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private:
    using Action = std::function<void()>;
    QWidget *buildTitleBar();
    void buildRail();
    QWidget *buildWorkspace();
    QWidget *buildHosts();
    QWidget *buildForm();
    QWidget *emptyPanel();
    void loadSettings();
    void retranslate();
    void editPreferences();
    void updateModeLabels();
    void parseBlocks(const QString &text);
    void previewBlock();
    void editBlock(const QString &block);
    void storeSettings();
    void refreshRail();
    void addRemote(int replace = -1);
    void showDirectory(const Location &target, const Result &result, const QString &preferred = {});
    void forget();
    void newFile();
    void chooseFile(const QString &name);
    void present(const QString &name, const Snapshot &file, bool create = false);
    void run(const QString &message, std::function<Result()> task, std::function<void(Result)> done);
    void guard(Action action);
    void save(Action then = {});
    void showNotice(const QString &message = {});
    void updateState();
    void updateTitle();
    void updateHeading();
    void changeTab(bool source, bool focus = true, bool conditions = false);
    void repaintList(int selection, int cursorLine = -1);
    QString text() const;
    void ensureDocument();
    void updateRow(int index, const Config::Values &v);
    void filterHosts();
    void showHost(int index);
    void commitForm();
    void checkField(int index);
    Config::Values fields() const;
    void replaceText(const QString &text);
    void addHost(bool match = false);
    void removeHost();
    void goToSource();
    void selectLine(int number);
    void inspectFile();
    void copyCommand();
    void resizeEvent(QResizeEvent *event) override;

    Preferences preferences;
    bool remember = true;
    bool working = false;
    bool creating = false;
    bool ready = false;
    bool raw = false;
    bool conditions = false;
    int lastHost = 0, lastMatch = 0;
    bool documentLoaded = false;
    int initialLines = 1;
    bool formDirty = false;
    bool changing = false;
    QVector<Location> locations;
    int location = 0;
    QStringList files, folderKeys, identityPaths, hostAliases;
    QString parsedText;
    QString file;
    Snapshot saved;
    QVector<Config::Host> hosts;
    int current = -1;

    QWidget *rail = nullptr;
    QWidget *workspace = nullptr;
    QWidget *content = nullptr;
    QWidget *formArea = nullptr;
    QListWidget *places = nullptr;
    QListWidget *documents = nullptr;
    QListWidget *entries = nullptr;
    QLabel *name = nullptr;
    QLabel *path = nullptr;
    QLabel *badge = nullptr;
    QLabel *footer = nullptr;
    QLabel *stats = nullptr;
    QLabel *heading = nullptr;
    QComboBox *identity = nullptr;
    QComboBox *jumpChoices = nullptr;
    QPushButton *browseIdentity = nullptr;
    QPushButton *splitLogin = nullptr;
    Advanced *advanced = nullptr;
    MatchEditor *matchEditor = nullptr;
    std::array<QWidget *, Config::Count> groups{};
    QLabel *notice = nullptr;
    QLabel *noResults = nullptr;
    QTimer *timer = nullptr;
    QLineEdit *search = nullptr;
    QStackedWidget *pages = nullptr;
    QStackedWidget *hostPages = nullptr;
    Design::Source *source = nullptr;
    QPlainTextEdit *editor = nullptr;
    QLabel *folderTitle = nullptr;
    QLabel *filesTitle = nullptr;
    QLabel *emptyTitle = nullptr;
    QPushButton *settingsButton = nullptr;
    QPushButton *addFolder = nullptr;
    QPushButton *addSsh = nullptr;
    QPushButton *reload = nullptr;
    QPushButton *inspectButton = nullptr;
    QPushButton *createHost = nullptr;
    QPushButton *firstHost = nullptr;
    QPushButton *editSource = nullptr;
    QPushButton *jump = nullptr;
    QPushButton *removeRule = nullptr;
    std::array<QLabel *, Config::Count> fieldLabels{};
    std::array<QLabel *, Config::Count> fieldKeys{};
    std::array<QLabel *, Config::Count> fieldErrors{};
    QPushButton *saveButton = nullptr;
    QPushButton *removeDirectory = nullptr;
    QPushButton *fileButton = nullptr;
    QPushButton *formTab = nullptr;
    QPushButton *matchTab = nullptr;
    QPushButton *sourceTab = nullptr;
    QPushButton *copy = nullptr;
    std::array<QLineEdit *, Config::Count> edits{};
};
