#include "terminalsession.h"
#if defined(FOLITEX_WINDOWS_TERMINAL)
#include "winterminal.h"
#include <QCoreApplication>
#include <QKeyEvent>
#elif defined(FOLITEX_TERMINAL)
#include "editor.h"
#include <qtermwidget.h>
#endif
#include <QTimer>
#include <utility>

TerminalSession::TerminalSession(Kind kind, QString name, QString directory, QObject *parent)
    : QObject(parent), m_kind(kind), m_name(std::move(name)), m_directory(std::move(directory))
{
}

TerminalSession::~TerminalSession() { stop(); }

bool TerminalSession::embedded()
{
#if defined(FOLITEX_TERMINAL) || defined(FOLITEX_WINDOWS_TERMINAL)
    return true;
#else
    return false;
#endif
}

void TerminalSession::launch(const QString &program, const QStringList &args, QWidget *host)
{
#if defined(FOLITEX_WINDOWS_TERMINAL) || defined(FOLITEX_TERMINAL)
    stop();
#ifdef FOLITEX_WINDOWS_TERMINAL
    auto *terminal = new WindowsTerminal(host);
    connect(terminal, &WindowsTerminal::finished, this, &TerminalSession::finished);
#else
    auto *terminal = new QTermWidget(0, host);
    // QTermWidget asks to save the scrollback when its program ends with an error, as agents do on Ctrl+C.
    terminal->setShellProgram("/bin/sh");
    terminal->setArgs(QStringList{"-c", "trap : INT; \"$@\"; exit 0", "agent", program} + args);
    terminal->setWorkingDirectory(m_directory);
    terminal->setEnvironment({"TERM=xterm-256color", "COLORTERM=truecolor"});
    terminal->setColorScheme(lightTheme() ? ":/folitex-light.colorscheme" : ":/folitex-dark.colorscheme");
    terminal->setTerminalFont(monoFont());
    terminal->setScrollBarPosition(QTermWidget::ScrollBarRight);
    connect(terminal, &QTermWidget::finished, this, [this] { emit finished({}); });
#endif
    m_widget = terminal;
    emit widgetCreated(terminal);
    emit starting();
    if (m_widget.data() != terminal) return;
#ifdef FOLITEX_WINDOWS_TERMINAL
    terminal->start(program, args, m_directory);
#else
    terminal->startShellProgram();
#endif
    if (m_widget.data() == terminal) terminal->setFocus();
#else
    Q_UNUSED(program)
    Q_UNUSED(args)
    Q_UNUSED(host)
#endif
}

void TerminalSession::stop()
{
    QWidget *terminal = m_widget.data();
    m_widget = nullptr;
    if (!terminal) return;
    terminal->disconnect(this);
#ifdef FOLITEX_WINDOWS_TERMINAL
    static_cast<WindowsTerminal *>(terminal)->stop();
#endif
    terminal->hide();
    terminal->deleteLater(); // closes the pty, which hangs up the session
}

bool TerminalSession::sendPrompt(const QString &prompt)
{
#if defined(FOLITEX_WINDOWS_TERMINAL) || defined(FOLITEX_TERMINAL)
    if (m_kind != Kind::Agent || !m_widget) return false;
    const auto widget = m_widget;
    emit starting();
    if (!widget || widget != m_widget) return true;
#ifdef FOLITEX_WINDOWS_TERMINAL
    auto *terminal = static_cast<WindowsTerminal *>(widget.data());
    terminal->paste(prompt);
    QTimer::singleShot(150, terminal, [terminal]
    {
        QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QCoreApplication::sendEvent(terminal, &enter);
    });
#else
    auto *terminal = static_cast<QTermWidget *>(widget.data());
    terminal->sendText(prompt);
    // Submit Enter separately so a TUI that takes fast input for a paste still submits it.
    QTimer::singleShot(150, terminal, [terminal] { terminal->sendText("\r"); });
#endif
    terminal->setFocus();
    return true;
#else
    Q_UNUSED(prompt)
    return false;
#endif
}
