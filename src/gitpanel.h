#pragma once
#include <QWidget>
#include <functional>

class QLabel;
class QTreeWidget;
class QPlainTextEdit;
class QLineEdit;

class GitPanel : public QWidget
{
public:
    explicit GitPanel(std::function<QString()> directory, QWidget *parent = nullptr);
    void refresh();
private:
    void run(QStringList args, std::function<void(const QByteArray &)> done);
    void status();
    void selected(const QString &operation);
    std::function<QString()> m_directory;
    QString m_root, m_base;
    QLabel *m_branch;
    QTreeWidget *m_files;
    QPlainTextEdit *m_diff;
    QLineEdit *m_message;
    bool m_busy = false;
};
