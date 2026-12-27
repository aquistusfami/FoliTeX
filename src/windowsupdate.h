#pragma once

#include <QUrl>
#include <QString>
#include <functional>

class QMainWindow;
class QMenu;

namespace WindowsUpdate
{
struct Release
{
    QUrl url, signatureUrl;
    QString version;
    QByteArray sha256;
    qint64 size = 0;
};

Release parseRelease(const QByteArray &json, const QString &currentVersion);
bool signatureValid(const Release &release, const QByteArray &signature, const QByteArray &publicKey); // hexadecimal
void removeOldUpdates(const QString &parent); // staging folders of earlier updates that nothing uses any more
bool downloadLocationAllowed(const QUrl &url);
QString stagePackage(const QString &file, const QString &destination);
QString testSecureStaging(const QString &parent, QString &stagingPath);
void attach(QMainWindow &window, QMenu &helpMenu, std::function<void(const QString &)> notify);
}
