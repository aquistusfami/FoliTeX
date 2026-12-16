#pragma once
#include "editor.h"
#include <QTcpServer>
#include <QTcpSocket>
#include <QPointer>
#include <QTimer>

class LiveSession : public QObject
{
    Q_OBJECT
public:
    explicit LiveSession(QObject *parent = nullptr);
    QString host(Editor *editor);
    bool join(const QString &invite);
    void stop(const QString &reason = "Sharing stopped");
    Editor *editor() const { return m_editor; }
    bool active() const { return m_server.isListening() || m_peer; }
    void attach(Editor *editor);

signals:
    void incoming(const QString &text, bool typst);
    void changed(const QString &status);

private:
    void watch(QTcpSocket *peer);
    void receive();
    void flush();
    void send(const QString &op, const QString &text = {});
    QTcpServer m_server;
    QPointer<QTcpSocket> m_peer;
    QPointer<Editor> m_editor;
    QTimer m_delay;
    QString m_token, m_base, m_sent;
    bool m_host = false, m_waiting = false, m_ready = false, m_requested = false;
};
