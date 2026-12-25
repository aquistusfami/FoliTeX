#pragma once
#include <QWidget>
#include <functional>

class QLabel;
class QTreeWidget;
class QPlainTextEdit;
class QLineEdit;
class QPushButton;

class GitPanel : public QWidget
{
public:
    explicit GitPanel(std::function<QString()> directory, QWidget *parent = nullptr);
    void refresh();
private:
    void run(QStringList args, std::function<void(const QByteArray &)> done);
    void status();
    bool trusted(); // asks in the panel when the repository is new
    void selected(const QString &operation);
    std::function<QString()> m_directory;
    QString m_root, m_base;
    QLabel *m_branch;
    QTreeWidget *m_files;
    QPlainTextEdit *m_diff;
    QLineEdit *m_message;
    QPushButton *m_trust;
    bool m_busy = false;
};
