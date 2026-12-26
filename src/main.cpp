#include "window.h"
#include "design.h"

#include <QApplication>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName("SshDesk");
    QApplication::setApplicationName("SshDesk");
    QApplication::setApplicationDisplayName("SSH Desk");
    QApplication::setApplicationVersion("1.9.0");
    Design::install(app);
    Window window;
    window.show();
    return app.exec();
}
