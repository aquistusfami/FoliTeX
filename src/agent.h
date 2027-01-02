#pragma once
#include "terminalsession.h"
#include <functional>

class QComboBox;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QVBoxLayout;

class TerminalPanel : public QWidget
{
    Q_OBJECT
    friend class Tests;
public:
    static bool embedded() { return TerminalSession::embedded(); }
    QString directory() const { return m_directory(); }
    bool running() const { return m_session && m_session->running(); }
signals:
    void starting();
    void finished(const QString &error);
protected:
    explicit TerminalPanel(std::function<QString()> directory, QWidget *parent);
    void launch(TerminalSession::Kind kind, const QString &name, const QString &exe, const QStringList &args);
    void openTerminal(const QString &exe, const QStringList &args);
    virtual void stop();
    TerminalSession *session() const { return m_session; }
    QWidget *terminalWidget() const { return m_session ? m_session->widget() : nullptr; }
    QHBoxLayout *m_row;
    QPushButton *m_start;
    QPushButton *m_external;
    QLabel *m_hint;
private:
    std::function<QString()> m_directory;
    QVBoxLayout *m_layout;
    TerminalSession *m_session = nullptr;
};

class ShellPanel : public TerminalPanel
{
    Q_OBJECT
public:
    explicit ShellPanel(std::function<QString()> directory, QWidget *parent = nullptr);
protected:
    void showEvent(QShowEvent *event) override;
private:
    void start(bool external);
    bool m_firstShow = true;
};

// Runs a coding-agent CLI the user already has (Claude Code, Codex, ...) in the project folder.
// Its edits reach the editor through the source watcher, which reloads open files undoably.
class AgentPanel : public TerminalPanel
{
    Q_OBJECT
    friend class Tests;
public:
    struct Agent { QString name, program, promptFlag; }; // promptFlag: how the CLI takes a first prompt (empty = positional)
    explicit AgentPanel(std::function<QString()> directory, QWidget *parent = nullptr);
    static QList<Agent> installedAgents(); // known CLIs found on PATH
    void start(const QString &prompt = {});
    void openExternal(const QString &prompt = {});
    void send(const QString &prompt); // submits it to the running agent, or starts one with it
    void refresh(); // re-scan PATH
private:
    QComboBox *m_agents;
#ifdef FOLITEX_WINDOWS_TERMINAL
    void stop() override;
    QPushButton *m_stop;
#endif
    QString program() const;
    QStringList command(const QString &prompt) const; // the agent's arguments for a first prompt
};
