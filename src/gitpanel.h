#pragma once
#include <QWidget>
#include <functional>

class QLabel;
class QSplitter;
class QTreeWidget;
class QPlainTextEdit;
class QLineEdit;
class QPushButton;

class GitPanel : public QWidget
{
    Q_OBJECT
public:
    explicit GitPanel(std::function<QString()> directory, QWidget *parent = nullptr);
    void refresh();
private:
    void resizeEvent(QResizeEvent *event) override;
    void run(QStringList args, std::function<void(const QByteArray &)> done);
    void status();
    bool trusted(); // asks in the panel when the repository is new
    void selected(const QString &operation);
    void updateButtons();
    void say(const QString &text);
    std::function<QString()> m_directory;
    QString m_root, m_base;
    QLabel *m_branch;
    QTreeWidget *m_files;
    QPlainTextEdit *m_diff;
    QLineEdit *m_message;
    QPushButton *m_trust, *m_stage, *m_unstage, *m_commit;
    QSplitter *m_split;
    bool m_busy = false, m_committed = false;
};
