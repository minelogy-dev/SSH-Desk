#pragma once
#include <QString>
class QWidget;

// An empty result means cancellation.
QString pickDirectory(QWidget *parent, const QString &start = {});
enum class ClientFile { Config, Identity };
QString pickClientFile(QWidget *parent, const QString &start, ClientFile type);

struct Location;
QString pickIdentity(QWidget *parent, const Location &folder);
