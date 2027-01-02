#include "agent.h"
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLabel>
#include <QProcess>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QVBoxLayout>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

QList<AgentPanel::Agent> AgentPanel::installedAgents()
{
    static const QList<Agent> known = {{"Claude Code", "claude", ""}, {"Codex", "codex", ""}, {"Gemini CLI", "gemini", "-i"}, {"Antigravity", "agy", "-i"}, {"OpenCode", "opencode", "--prompt"}};
    // A desktop launcher may not have the user's shell PATH, where these CLIs usually install.
    const QString home = QDir::homePath();
    QStringList extra = {home + "/.local/bin", home + "/.npm-global/bin", home + "/.bun/bin", home + "/.opencode/bin"};
    if (!qEnvironmentVariableIsEmpty("APPDATA")) extra << qEnvironmentVariable("APPDATA") + "/npm"; // npm's global folder on Windows
#ifdef Q_OS_WIN
    QStringList paths;
    for (const auto &part : qEnvironmentVariable("PATH").split(';', Qt::SkipEmptyParts))
    {
        const auto path = part.trimmed();
        if (QDir::isAbsolutePath(path)) paths << path;
    }
    paths += extra;
#endif
    QList<Agent> found;
    for (const Agent &agent : known)
    {
#ifdef Q_OS_WIN
        const QString path = QStandardPaths::findExecutable(agent.program, paths);
#else
        QString path = QStandardPaths::findExecutable(agent.program);
        if (path.isEmpty()) path = QStandardPaths::findExecutable(agent.program, extra);
#endif
        if (!path.isEmpty()) found.append({agent.name, path, agent.promptFlag});
    }
    return found;
}

TerminalPanel::TerminalPanel(std::function<QString()> directory, QWidget *parent)
    : QWidget(parent), m_directory(std::move(directory))
{
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(8, 6, 8, 6);
    m_layout->setSpacing(6);
    m_row = new QHBoxLayout;
    m_start = new QPushButton("Start");
    m_external = new QPushButton("Open in terminal");
    m_row->addWidget(m_start);
    m_row->addWidget(m_external);
    m_row->addStretch();
    m_layout->addLayout(m_row);
    m_hint = new QLabel;
    m_hint->setWordWrap(true);
    m_hint->setAlignment(Qt::AlignCenter);
    m_hint->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_layout->addWidget(m_hint, 1);
    connect(this, &TerminalPanel::finished, this, &TerminalPanel::stop);
}

AgentPanel::AgentPanel(std::function<QString()> directory, QWidget *parent)
    : TerminalPanel(std::move(directory), parent)
{
    m_agents = new QComboBox;
    m_agents->setAccessibleName("Agent");
    m_agents->setToolTip("Coding agent");
    m_row->insertWidget(0, m_agents);
    m_external->setToolTip("Run the agent in your own terminal emulator ($TERMINAL)");
    m_hint->setObjectName("agentHint");
#ifdef FOLITEX_WINDOWS_TERMINAL
    m_stop = new QPushButton("Stop");
    m_stop->hide();
    m_row->insertWidget(2, m_stop);
    connect(m_stop, &QPushButton::clicked, this, [this] { stop(); });
#endif
    connect(this, &TerminalPanel::finished, this, [this](const QString &error)
    {
        m_hint->setText(error.isEmpty() ? "The agent exited. Start runs it again." : error);
    });
    connect(m_start, &QPushButton::clicked, this, [this] { start(); });
    connect(m_external, &QPushButton::clicked, this, [this] { openExternal(); });
    connect(m_agents, &QComboBox::activated, this, [this] { QSettings().setValue("agent", m_agents->currentText()); });
    refresh();
}

void AgentPanel::refresh()
{
    const QString chosen = m_agents->count() ? m_agents->currentText() : QSettings().value("agent").toString();
    m_agents->clear();
    for (const Agent &agent : installedAgents()) m_agents->addItem(agent.name, QStringList{agent.program, agent.promptFlag});
    if (int i = m_agents->findText(chosen); i >= 0) m_agents->setCurrentIndex(i);
    const bool any = m_agents->count();
    m_agents->setEnabled(any && !running());
    for (auto *button : findChildren<QPushButton *>()) button->setEnabled(any);
    if (running()) return;
    m_hint->setToolTip(any ? QDir::toNativeSeparators(directory()) : QString());
    m_hint->setText(any ? QString("Runs the agent in %1. Files it edits reload here; Ctrl+Z undoes a reload.%2")
                              .arg(QDir(directory()).dirName(),
                                   embedded() ? "" : "\nThis build has no embedded terminal. Start opens your terminal.")
                        : "No coding agent found. Install Claude Code (claude), Codex (codex), Gemini CLI (gemini), Antigravity (agy) or OpenCode (opencode) and sign in once in a terminal.");
}

QString AgentPanel::program() const
{
    return m_agents->currentData().toStringList().value(0);
}

QStringList AgentPanel::command(const QString &prompt) const
{
    if (prompt.isEmpty()) return {};
    const QString flag = m_agents->currentData().toStringList().value(1);
    return flag.isEmpty() ? QStringList{prompt} : QStringList{flag, prompt};
}

void AgentPanel::send(const QString &prompt)
{
    if (program().isEmpty()) { refresh(); return; } // the hint says what to install
    if (session() && session()->sendPrompt(prompt)) return;
    start(prompt);
}

void AgentPanel::start(const QString &prompt)
{
    const QString exe = program();
    if (exe.isEmpty()) return;
    const QString name = m_agents->currentText();
#ifdef FOLITEX_WINDOWS_TERMINAL
    const bool shim = exe.endsWith(".cmd", Qt::CaseInsensitive) || exe.endsWith(".bat", Qt::CaseInsensitive);
    launch(TerminalSession::Kind::Agent, name, exe, shim ? QStringList() : command(prompt));
    m_stop->show();
    m_agents->setEnabled(false);
    if (shim && !prompt.isEmpty())
    {
        QGuiApplication::clipboard()->setText(prompt);
        m_hint->setText("The prompt is on the clipboard. Paste it into the agent terminal.");
        m_hint->show();
    }
#else
    launch(TerminalSession::Kind::Agent, name, exe, command(prompt));
#endif
}

void TerminalPanel::launch(TerminalSession::Kind kind, const QString &name, const QString &exe, const QStringList &args)
{
    if (!embedded())
    {
        emit starting();
        openTerminal(exe, args);
        return;
    }
    stop();
    m_session = new TerminalSession(kind, name, directory(), this);
    connect(m_session, &TerminalSession::widgetCreated, this, [this](QWidget *terminal)
    {
        m_hint->hide();
        m_layout->addWidget(terminal, 1);
        m_start->setText("Restart");
    });
    connect(m_session, &TerminalSession::starting, this, &TerminalPanel::starting);
    connect(m_session, &TerminalSession::finished, this, &TerminalPanel::finished);
    m_session->launch(exe, args, this);
}

void TerminalPanel::stop()
{
    if (!m_session) return;
    const QWidget *terminal = m_session->widget();
    const bool focused = terminal && terminal->isAncestorOf(QApplication::focusWidget());
    m_session->stop();
    m_session->deleteLater();
    m_session = nullptr;
    if (focused) m_start->setFocus(); // not whatever comes next in the window
    m_hint->show();
    m_start->setText("Start");
}

#ifdef FOLITEX_WINDOWS_TERMINAL
void AgentPanel::stop()
{
    if (!running()) return;
    TerminalPanel::stop();
    m_stop->hide();
    m_agents->setEnabled(m_agents->count() != 0);
}
#endif

void AgentPanel::openExternal(const QString &prompt)
{
    const QString exe = program();
    if (exe.isEmpty()) return;
    emit starting();
    openTerminal(exe, command(prompt));
}

void TerminalPanel::openTerminal(const QString &exe, const QStringList &args)
{
#ifdef Q_OS_MACOS
    const QString script = R"(on run argv
        set cmd to "cd " & quoted form of item 1 of argv & " && "
        repeat with i from 2 to count of argv
            set cmd to cmd & quoted form of item i of argv & " "
        end repeat
        tell application "Terminal" to do script cmd
    end run)";
    if (!QProcess::startDetached("/usr/bin/osascript", QStringList{"-e", script, "--", directory(), exe} + args))
        m_hint->setText("Could not open Terminal.");
#elif defined(Q_OS_WIN)
    QProcess process;
    // Qt hides the console of a program started from a GUI app.
    process.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *args)
    {
        args->flags = (args->flags & ~CREATE_NO_WINDOW) | CREATE_NEW_CONSOLE;
        args->startupInfo->dwFlags &= ~STARTF_USESTDHANDLES;
    });
    process.setWorkingDirectory(directory());
    process.setProgram(exe);
    process.setArguments(args);
    // npm installs .cmd shims, which only cmd.exe runs. It would parse a prompt as commands, and prompts
    // quote the document, so the user pastes the prompt instead.
    const bool shim = exe.endsWith(".cmd", Qt::CaseInsensitive) || exe.endsWith(".bat", Qt::CaseInsensitive);
    if (shim)
    {
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert("NoDefaultCurrentDirectoryInExePath", "1"); // the shim's bare "node" must not come from the project
        process.setProcessEnvironment(env);
        process.setProgram(qEnvironmentVariable("ComSpec", "C:/Windows/System32/cmd.exe"));
        process.setArguments({"/c", exe});
    }
    if (!process.startDetached()) m_hint->setText("Could not start " + exe + ".");
    else if (shim && !args.isEmpty())
    {
        QGuiApplication::clipboard()->setText(args.last());
        m_hint->setText("The prompt is on the clipboard. Paste it into the agent's window.");
    }
#else
    QStringList command = QProcess::splitCommand(qEnvironmentVariable("TERMINAL"));
    if (!command.isEmpty()) command << "-e";
    else
    {
        static const QList<QStringList> terminals = {{"foot"}, {"kitty"}, {"alacritty", "-e"}, {"wezterm", "start", "--"}, {"konsole", "-e"}, {"gnome-terminal", "--"}, {"xterm", "-e"}};
        for (const QStringList &candidate : terminals)
            if (!QStandardPaths::findExecutable(candidate.first()).isEmpty()) { command = candidate; break; }
    }
    if (command.isEmpty()) { m_hint->setText("No terminal emulator found; set $TERMINAL."); return; }
    const QString program = command.takeFirst();
    if (!QProcess::startDetached(program, command << exe << args, directory()))
        m_hint->setText("Could not start " + program + ".");
#endif
}

ShellPanel::ShellPanel(std::function<QString()> directory, QWidget *parent)
    : TerminalPanel(std::move(directory), parent)
{
    if (!embedded())
    {
        m_start->hide();
        m_hint->setText("This build has no embedded terminal.");
    }
    connect(m_start, &QPushButton::clicked, this, [this] { start(false); });
    connect(m_external, &QPushButton::clicked, this, [this] { start(true); });
    setFocusProxy(embedded() ? m_start : m_external);
    connect(this, &TerminalPanel::finished, this, [this](const QString &error)
    {
        setFocusProxy(m_start);
        m_hint->setText(error.isEmpty() ? "The shell exited." : QString(error).replace("The agent", "The shell").replace("the agent", "the shell"));
    });
}

void ShellPanel::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_firstShow && embedded())
    {
        m_firstShow = false;
        start(false);
    }
}

void ShellPanel::start(bool external)
{
#ifdef Q_OS_MACOS
    Q_UNUSED(external)
    if (!QProcess::startDetached("/usr/bin/open", {"-a", "Terminal", directory()}))
        m_hint->setText("Could not open Terminal.");
#else
    QStringList args;
#ifdef Q_OS_WIN
    QString exe;
    for (const QString &folder : qEnvironmentVariable("PATH").split(QDir::listSeparator(), Qt::SkipEmptyParts))
        if (const QFileInfo file(folder, "pwsh.exe"); exe.isEmpty() && QDir::isAbsolutePath(folder) && file.isFile()) exe = file.absoluteFilePath();
    if (exe.isEmpty())
    {
        wchar_t buffer[MAX_PATH];
        const UINT length = GetSystemDirectoryW(buffer, MAX_PATH);
        if (!length || length >= MAX_PATH)
        {
            m_hint->setText("Could not find the Windows system directory.");
            return;
        }
        const QDir system(QString::fromWCharArray(buffer, length));
        exe = system.filePath("WindowsPowerShell/v1.0/powershell.exe");
        if (!QFileInfo(exe).isFile()) exe = system.filePath("cmd.exe");
    }
    if (!exe.endsWith("cmd.exe", Qt::CaseInsensitive)) args << "-NoLogo";
#else
    const QFileInfo shell(qEnvironmentVariable("SHELL"));
    const QString exe = shell.isAbsolute() && shell.isFile() && shell.isExecutable() ? shell.filePath() : "/bin/sh";
    args << "-i";
#endif
    if (external) openTerminal(exe, args);
    else
    {
        launch(TerminalSession::Kind::Shell, QFileInfo(exe).completeBaseName(), exe, args);
        setFocusProxy(terminalWidget());
    }
#endif
}
