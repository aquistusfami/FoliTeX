#include "live.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>
#include <QRegularExpression>

namespace
{
constexpr int maxChars = 512 * 1024;
constexpr int maxFrame = 4 * 1024 * 1024;

QString source(Editor *editor)
{
    return editor->document()->toRawText().replace(QChar::ParagraphSeparator, '\n');
}

struct Edit { int first, end; QString inserted; };

Edit difference(const QString &base, const QString &next)
{
    int first = 0, tail = 0, limit = int(std::min(base.size(), next.size()));
    while (first < limit && base[first] == next[first]) ++first;
    while (tail < limit - first && base[base.size()-1-tail] == next[next.size()-1-tail]) ++tail;
    if (first && base[first - 1].isHighSurrogate()) --first;
    if (tail && base[base.size() - tail].isLowSurrogate()) --tail;
    return {first, int(base.size()) - tail, next.mid(first, next.size() - first - tail)};
}

// One contiguous change per side per round. Never guess which overlapping replacement wins.
bool merge(const QString &base, const QString &host, const QString &guest, QString &result)
{
    if (host == base) { result = guest; return true; }
    if (guest == base || host == guest) { result = host; return true; }
    auto a = difference(base, host), b = difference(base, guest);
    if (b.end <= a.first && a.end > b.first) std::swap(a, b);
    if (a.end > b.first) return false;
    result = base;
    result.replace(b.first, b.end - b.first, b.inserted);
    result.replace(a.first, a.end - a.first, a.inserted);
    return result.size() <= maxChars;
}

void apply(Editor *editor, const QString &current, const QString &next)
{
    if (current == next) return;
    const auto edit = difference(current, next);
    auto cursor = editor->textCursor(); // undo returns to where it stands now
    cursor.beginEditBlock();
    cursor.setPosition(edit.first);
    cursor.setPosition(edit.end, QTextCursor::KeepAnchor);
    cursor.insertText(edit.inserted);
    cursor.endEditBlock();
}
}

LiveSession::LiveSession(QObject *parent) : QObject(parent)
{
    m_delay.setSingleShot(true);
    m_delay.setInterval(65);
    connect(&m_delay, &QTimer::timeout, this, &LiveSession::flush);
    connect(&m_server, &QTcpServer::newConnection, this, [this]
    {
        while (auto *peer = m_server.nextPendingConnection())
        {
            if (m_peer) { peer->abort(); peer->deleteLater(); continue; }
            watch(peer);
        }
    });
}

void LiveSession::attach(Editor *editor)
{
    m_editor = editor;
    connect(editor, &QObject::destroyed, this, [this] { stop(); });
    connect(editor, &QTextEdit::textChanged, this, [this]
    {
        if (m_ready && !m_delay.isActive()) m_delay.start();
    });
}

QString LiveSession::host(Editor *editor)
{
    if (active() || !editor || source(editor).size() > maxChars || !m_server.listen(QHostAddress::LocalHost)) return {};
    m_host = true;
    m_token = QUuid::createUuid().toString(QUuid::Id128);
    attach(editor);
    emit changed("Waiting for a collaborator");
    return QString::number(m_server.serverPort()) + ":" + m_token;
}

bool LiveSession::join(const QString &invite)
{
    static const QRegularExpression pattern("^([0-9]{1,5}):([a-f0-9]{32})$");
    const auto match = pattern.match(invite.trimmed());
    const quint16 port = match.captured(1).toUShort();
    if (active() || !port) return false;
    m_host = false;
    m_token = match.captured(2);
    watch(new QTcpSocket(this));
    connect(m_peer, &QTcpSocket::connected, this, [this] { send("join", m_token); });
    emit changed("Connecting to shared document…");
    m_peer->connectToHost(QHostAddress::LocalHost, port);
    return true;
}

void LiveSession::stop(const QString &reason)
{
    m_delay.stop();
    m_server.close();
    if (m_peer)
    {
        m_peer->disconnect(this);
        m_peer->disconnectFromHost();
        m_peer->deleteLater();
        m_peer = nullptr;
    }
    if (m_editor) m_editor->disconnect(this);
    m_editor = nullptr;
    m_token.clear();
    m_base.clear();
    m_sent.clear();
    m_ready = m_waiting = m_requested = false;
    emit changed(reason);
}

void LiveSession::watch(QTcpSocket *peer)
{
    m_peer = peer;
    peer->setReadBufferSize(maxFrame);
    auto dropped = [this, peer]
    {
        if (m_host && !m_ready)
        {
            peer->disconnect(this);
            peer->abort();
            peer->deleteLater();
            m_peer = nullptr;
        }
        else stop("Session disconnected · Your local copy is preserved");
    };
    connect(peer, &QTcpSocket::disconnected, this, dropped);
    connect(peer, &QTcpSocket::errorOccurred, this, dropped);
    connect(peer, &QTcpSocket::readyRead, this, &LiveSession::receive);
    QTimer::singleShot(10000, peer, [this, peer, dropped] { if (peer == m_peer && !m_ready) dropped(); });
}

void LiveSession::send(const QString &op, const QString &text)
{
    if (!m_peer) return;
    QJsonObject packet{{"op", op}, {"text", text}};
    if (op == "open") packet["typst"] = m_editor->typst();
    if (text.size() > maxChars || m_peer->bytesToWrite() > maxFrame)
    { stop("Sharing stopped · Document or send queue too large"); return; }
    m_peer->write(QJsonDocument(packet).toJson(QJsonDocument::Compact) + '\n');
}

void LiveSession::flush()
{
    if (!m_ready || !m_editor || m_waiting) return;
    const QString text = source(m_editor);
    if (text == m_base && !m_requested) return;
    m_waiting = true;
    m_requested = false;
    if (m_host) { m_sent = text; send("round", text); }
    else send("changed");
}

void LiveSession::receive()
{
    const QString conflict = "Overlapping edits · Session stopped, both copies preserved separately";
    while (m_peer && m_peer->canReadLine())
    {
        const auto packet = QJsonDocument::fromJson(m_peer->readLine()).object();
        const QString op = packet["op"].toString(), text = packet["text"].toString();
        if (!m_ready && m_host)
        {
            if (op != "join" || text != m_token) { m_peer->abort(); return; }
            m_server.close();
            m_ready = true;
            m_base = source(m_editor);
            send("open", m_base);
            if (m_ready) emit changed("Live · One collaborator connected");
            continue;
        }
        if (!packet["text"].isString() || text.size() > maxChars || text.contains('\r')
            || text.contains(QChar::ParagraphSeparator) || text.contains(QChar::LineSeparator))
        { stop("Invalid collaboration message"); return; }
        if (!m_ready && !m_host && op == "open")
        {
            m_base = text;
            emit incoming(text, packet["typst"].toBool());
            if (!m_editor) { stop(); return; }
            m_ready = true;
            emit changed("Live · Editing a shared copy");
            continue;
        }
        if (!m_ready || !m_editor) { stop("Invalid invitation"); return; }
        if (op == "conflict") { stop(conflict); return; }
        if (m_host && op == "changed") { m_requested = true; flush(); continue; }
        if ((m_host && (op != "reply" || !m_waiting)) || (!m_host && op != "round"))
        { stop("Invalid collaboration message"); return; }

        // Only one round is in flight. The host may have typed more since sending it.
        const QString current = source(m_editor);
        QString agreed, next;
        if (!merge(m_base, m_host ? m_sent : text, m_host ? text : current, agreed)
            || (m_host && !merge(m_sent, current, agreed, next)))
        {
            send("conflict");
            stop(conflict);
            return;
        }
        if (!m_host)
        {
            send("reply", current);
            if (!m_ready) return;
            next = agreed;
        }
        m_waiting = false;
        m_base = agreed;
        apply(m_editor, current, next);
        if (m_host) flush();
    }
    if (m_peer && m_peer->bytesAvailable() >= maxFrame) m_peer->abort();
}
