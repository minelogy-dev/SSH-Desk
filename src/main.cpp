// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#include "window.h"
#include "design.h"

#include <QApplication>
#include <QTextStream>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName("SshDesk");
    QApplication::setApplicationName("SshDesk");
    QApplication::setApplicationDisplayName("SSH Desk");
    QApplication::setApplicationVersion("1.9.0");
    if (app.arguments().contains("--version")) {
        QTextStream(stdout) << app.applicationDisplayName() << ' '
                            << app.applicationVersion() << Qt::endl;
        return 0;
    }
    Design::install(app);
    Window window;
    window.show();
    return app.exec();
}
