#pragma once

#include <QPointer>
#include <QStringList>
#include <QWidget>

// Owns one embedded terminal and the identity it had when launched.
class TerminalSession : public QObject
{
    Q_OBJECT
public:
    enum class Kind { Shell, Agent };

    TerminalSession(Kind kind, QString name, QString directory, QObject *parent = nullptr);
    ~TerminalSession() override;

    static bool embedded();
    Kind kind() const { return m_kind; }
    QString name() const { return m_name; }
    QString directory() const { return m_directory; }
    QWidget *widget() const { return m_widget.data(); }
    bool running() const { return !m_widget.isNull(); }

    void launch(const QString &program, const QStringList &args, QWidget *host);
    void stop();
    bool sendPrompt(const QString &prompt);

signals:
    void widgetCreated(QWidget *widget);
    void starting();
    void finished(const QString &error);

private:
    const Kind m_kind;
    const QString m_name;
    const QString m_directory;
    QPointer<QWidget> m_widget;
};
