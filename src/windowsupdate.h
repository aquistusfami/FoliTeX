#pragma once

#include <QUrl>
#include <QString>

class QMainWindow;
class QMenu;

namespace WindowsUpdate
{
struct Release
{
    QUrl url;
    QByteArray sha256;
    qint64 size = 0;
};

Release parseRelease(const QByteArray &json, const QString &currentVersion);
bool downloadLocationAllowed(const QUrl &url);
QString stagePackage(const QString &file, const QString &destination);
QString testSecureStaging(const QString &parent, QString &stagingPath);
void attach(QMainWindow &window, QMenu &helpMenu);
}
