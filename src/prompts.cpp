// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#include "prompts.h"

#include "frame.h"
#include "preferences.h"
#include "storage.h"

#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>
#include <QWindow>

namespace Prompts {
using namespace Design;
namespace {
class Prompt final : public DialogFrame {
public:
    Prompt(QWidget *parent, const QString &title, Icon glyph, const QString &message = {})
        : DialogFrame(parent,title,glyph)
    {
        setMinimumWidth(436);
        body()->setSpacing(17);
        if (message.isEmpty()) return;
        // A path, alias or SSH error may be long and can contain literal markup.
        // Keep it selectable without letting it push the actions off-screen.
        bool scroll = message.size() > 180 || message.count('\n') > 3;
        if (!scroll) {
            const auto metrics = fontMetrics();
            for (const auto word : QStringView(message).tokenize(u' ')) {
                if (metrics.horizontalAdvance(word.toString()) > minimumWidth()-52) {
                    scroll = true;
                    break;
                }
            }
        }
        if (scroll) {
            auto *details = new QPlainTextEdit;
            details->setReadOnly(true);
            details->setPlainText(message);
            details->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
            details->setMinimumHeight(100);
            details->setObjectName("promptDetails");
            body()->addWidget(details,1);
        } else {
            auto *text = label(message,"promptMessage");
            text->setTextInteractionFlags(Qt::TextSelectableByMouse);
            text->setWordWrap(true);
            text->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
            text->setMinimumHeight(32);
            body()->addWidget(text,1);
        }
    }

    QHBoxLayout *addActions()
    {
        auto *row = new QHBoxLayout;
        row->setSpacing(10);
        body()->addLayout(row);
        return row;
    }

    QPushButton *cancel(QHBoxLayout *row)
    {
        auto *b = button(Desk::tr("Cancel"),Close,"quiet");
        row->addWidget(b);
        connect(b,&QPushButton::clicked,this,&QDialog::reject);
        return b;
    }
};

bool confirm(Prompt &dialog, const QString &action, Icon glyph)
{
    auto *row = dialog.addActions();
    row->addStretch();
    auto *cancel = dialog.cancel(row);
    cancel->setDefault(true);
    cancel->setFocus();
    auto *remove = button(action,glyph,"destructive");
    row->addWidget(remove);
    QObject::connect(remove,&QPushButton::clicked,&dialog,&QDialog::accept);
    return dialog.exec() == QDialog::Accepted;
}

QString fileName(const QString &input)
{
    auto name = input.trimmed();
    if (!name.isEmpty() && name != "config" && !name.contains('.')) name += ".conf";
    return name;
}
}

QString newFile(QWidget *parent, const QStringList &files)
{
    Prompt dialog(parent,Desk::tr("New configuration file"),File);
    dialog.setObjectName("newFilePrompt");
    auto *fields = new QVBoxLayout;
    fields->setSpacing(7);
    auto *caption = label(Desk::tr("File name (config or *.conf)"),"field");
    auto *input = new QLineEdit(files.contains("config") ? "hosts.conf" : "config");
    input->setObjectName("newFileName");
    input->setAccessibleName(caption->text());
    input->setClearButtonEnabled(true);
    caption->setBuddy(input);
    auto *error = label(Desk::tr("Enter config or a .conf file name without a path."),"error");
    error->setWordWrap(true);
    error->hide();
    fields->addWidget(caption);
    fields->addWidget(input);
    fields->addWidget(error);
    fields->addStretch();
    dialog.body()->addLayout(fields,1);
    auto *row = dialog.addActions();
    row->addStretch();
    dialog.cancel(row);
    auto *submit = button("",Check,"primary");
    submit->setDefault(true);
    row->addWidget(submit);
    auto invalid = [=](bool show) {
        error->setVisible(show);
        markInvalid(input,show);
    };
    auto update = [=,&files] {
        invalid(false);
        const auto name = fileName(input->text());
        submit->setText(files.contains(name) ? Desk::tr("Open") : Desk::tr("Create"));
        submit->setEnabled(!name.isEmpty());
    };
    QObject::connect(input,&QLineEdit::textChanged,&dialog,update);
    QObject::connect(submit,&QPushButton::clicked,&dialog,[&] {
        if (Storage::validName(fileName(input->text()))) {
            dialog.accept();
        } else {
            invalid(true);
            input->setFocus();
        }
    });
    update();
    input->setFocus();
    input->selectAll();
    return dialog.exec() == QDialog::Accepted ? fileName(input->text()) : QString();
}

bool deleteHost(QWidget *parent, const QString &alias)
{
    Prompt dialog(parent,Desk::tr("Delete host"),Trash,
                  Desk::tr("Remove the entire Host block for “%1”? Changes take effect when saved.").arg(alias));
    dialog.setObjectName("deleteHostPrompt");
    return confirm(dialog,Desk::tr("Delete"),Trash);
}

bool deleteMatch(QWidget *parent, const QString &pattern)
{
    Prompt dialog(parent,Desk::tr("Delete Match block"),Trash,
                  Desk::tr("Remove the entire Match block for “%1”?").arg(pattern));
    return confirm(dialog,Desk::tr("Delete"),Trash);
}

bool deleteOption(QWidget *parent, const QString &key)
{
    Prompt dialog(parent,Desk::tr("Delete option"),Trash,
                  Desk::tr("Remove this %1 entry?").arg(key));
    return confirm(dialog,Desk::tr("Delete"),Trash);
}

bool removeFolder(QWidget *parent, const QString &folder)
{
    Prompt dialog(parent,Desk::tr("Remove folder"),Folder,
                  Desk::tr("Remove “%1” from the list? Files on disk will be kept.").arg(folder));
    dialog.setObjectName("removeFolderPrompt");
    return confirm(dialog,Desk::tr("Remove"),Folder);
}

SaveChoice unsaved(QWidget *parent, const QString &file)
{
    Prompt dialog(parent,Desk::tr("Unsaved changes"),Save,Desk::tr("Save changes to %1?").arg(file));
    dialog.setObjectName("unsavedPrompt");
    auto *row = dialog.addActions();
    auto *discard = button(Desk::tr("Discard"),Back,"danger");
    row->addWidget(discard);
    row->addStretch();
    dialog.cancel(row);
    auto *save = button(Desk::tr("Save"),Save,"primary");
    save->setDefault(true);
    save->setFocus();
    row->addWidget(save);
    SaveChoice answer = SaveChoice::Cancel;
    QObject::connect(save,&QPushButton::clicked,&dialog,[&] {
        answer = SaveChoice::Save;
        dialog.accept();
    });
    QObject::connect(discard,&QPushButton::clicked,&dialog,[&] {
        answer = SaveChoice::Discard;
        dialog.accept();
    });
    return dialog.exec() == QDialog::Accepted ? answer : SaveChoice::Cancel;
}

void warning(QWidget *parent, const QString &title, const QString &message, QWindow *nativeOwner)
{
    Prompt dialog(parent,title,Info,message);
    dialog.setObjectName("warningPrompt");
    auto *row = dialog.addActions();
    row->addStretch();
    auto *ok = button(Desk::tr("OK"),Check,"primary");
    row->addWidget(ok);
    ok->setDefault(true);
    ok->setFocus();
    QObject::connect(ok,&QPushButton::clicked,&dialog,&QDialog::accept);
    if (nativeOwner) {
        dialog.winId();
        dialog.windowHandle()->setTransientParent(nativeOwner);
    }
    dialog.exec();
}
}
