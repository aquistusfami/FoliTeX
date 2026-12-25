#include "gitpanel.h"
#include "editor.h"
#include <QDir>
#include <QFontDatabase>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QSettings>
#include <QSplitter>
#include <QTreeWidget>
#include <QVBoxLayout>

GitPanel::GitPanel(std::function<QString()> directory, QWidget *parent)
    : QWidget(parent), m_directory(std::move(directory))
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 4, 6, 4);
    auto *bar = new QHBoxLayout;
    layout->addLayout(bar);
    m_branch = new QLabel;
    m_branch->setTextFormat(Qt::PlainText);
    m_branch->setMinimumWidth(0);
    m_branch->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    bar->addWidget(m_branch, 1);
    auto button = [this](QHBoxLayout *row, const QString &title, auto action)
    {
        auto *b = new QPushButton(title);
        row->addWidget(b);
        connect(b, &QPushButton::clicked, this, action);
    };
    m_trust = new QPushButton("Trust repository");
    m_trust->hide();
    bar->addWidget(m_trust);
    connect(m_trust, &QPushButton::clicked, this, [this]
    {
        QSettings settings;
        settings.setValue("trustedRepositories", settings.value("trustedRepositories").toStringList() << m_trust->toolTip());
        refresh();
    });
    button(bar, "Refresh", [this] { refresh(); });
    button(bar, "Stage", [this] { selected("add"); });
    button(bar, "Unstage", [this] { selected("reset"); });
    auto *split = new QSplitter;
    layout->addWidget(split, 1);
    m_files = new QTreeWidget;
    m_files->setAccessibleName("Git changes on disk");
    m_files->setRootIsDecorated(false);
    m_files->setHeaderHidden(true);
    m_files->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    split->addWidget(m_files);
    m_diff = new QPlainTextEdit;
    m_diff->setAccessibleName("Git diff");
    m_diff->setReadOnly(true);
    m_diff->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_diff->setFont(m_files->font());
    split->addWidget(m_diff);
    split->setStretchFactor(1, 2);
    auto *bottom = new QHBoxLayout;
    layout->addLayout(bottom);
    m_message = new QLineEdit;
    m_message->setPlaceholderText("Commit message");
    m_message->setAccessibleName("Commit message");
    bottom->addWidget(m_message);
    button(bottom, "Commit staged", [this]
    {
        if (m_busy || m_root.isEmpty() || m_message->text().trimmed().isEmpty()) return;
        run({"commit", "-m", m_message->text()}, [this](const QByteArray &)
        {
            m_message->clear();
            status();
        });
    });
    connect(m_files, &QTreeWidget::currentItemChanged, this, [this] { selected("diff"); });
}

void GitPanel::run(QStringList args, std::function<void(const QByteArray &)> done)
{
    if (m_base != m_directory()) { refresh(); return; }
    m_busy = true;
    setEnabled(false);
    auto *process = new QProcess(this);
    process->setWorkingDirectory(m_root.isEmpty() ? m_base : m_root);
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("GIT_TERMINAL_PROMPT", "0");
    process->setProcessEnvironment(env);
    auto finish = [this, process, done](bool ok)
    {
        process->deleteLater();
        m_busy = false;
        setEnabled(true);
        if (m_base != m_directory()) { refresh(); return; }
        if (ok) done(process->readAllStandardOutput());
        else
        {
            const auto message = QString::fromUtf8(process->readAllStandardError() + process->readAllStandardOutput());
            m_diff->setPlainText(message.isEmpty() ? process->errorString() : message);
        }
    };
    connect(process, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError error)
    {
        if (error == QProcess::FailedToStart) finish(false);
    });
    connect(process, &QProcess::finished, this, [finish](int code, QProcess::ExitStatus how)
    { finish(code == 0 && how == QProcess::NormalExit); });
    // A folder laid out like a bare repository has no .git for trusted() to find.
    process->start(findProgram("git"), QStringList{"--no-pager", "--literal-pathspecs", "-c", "safe.bareRepository=explicit"} + args);
    process->closeWriteChannel();
}

bool GitPanel::trusted()
{
    QDir dir(m_base);
    while (!QFileInfo::exists(dir.filePath(".git")))
        if (!dir.cdUp()) return true; // no repository: Git says so itself
    const QString root = dir.canonicalPath();
    if (QSettings().value("trustedRepositories").toStringList().contains(root)) return true;
    m_trust->setToolTip(root);
    m_trust->show();
    m_diff->setPlainText("Git can run programs that this repository's settings name, even to show its status.\n"
                         "Trust it only if you know where it came from:\n" + QDir::toNativeSeparators(root));
    return false;
}

void GitPanel::refresh()
{
    if (m_busy) return;
    m_trust->hide();
    m_files->clear();
    m_diff->clear();
    m_branch->clear();
    m_root.clear();
    if (m_base != m_directory()) m_message->clear();
    m_base = m_directory();
    if (m_base.isEmpty()) { m_diff->setPlainText("Open a Git workspace or a file in a repository."); return; }
    if (!trusted()) return;
    run({"rev-parse", "--show-toplevel"}, [this](const QByteArray &data)
    {
        m_root = QString::fromUtf8(data).chopped(1);
        if (m_root.endsWith('\r')) m_root.chop(1);
        status();
    });
}

void GitPanel::status()
{
    m_files->clear();
    m_diff->clear();
    run({"status", "--porcelain=v1", "-bz", "--no-renames", "-uall"}, [this](const QByteArray &data)
    {
        for (const auto &line : data.split('\0'))
        {
            if (line.startsWith("## "))
            {
                m_branch->setText(QDir(m_root).dirName() + " · " + QString::fromUtf8(line.mid(3)));
                m_branch->setToolTip(m_root + "\n" + m_branch->text());
                continue;
            }
            if (line.size() < 4 || !line.isValidUtf8()) continue;
            const QString path = QString::fromUtf8(line.mid(3));
            auto add = [&](const QString &kind, char code)
            {
                auto *item = new QTreeWidgetItem(m_files);
                item->setText(0, kind + "  " + QChar::fromLatin1(code) + "  " + path);
                item->setData(0, Qt::UserRole, path);
                item->setData(0, Qt::UserRole + 1, kind == "Staged");
            };
            if (line[0] != ' ' && line[0] != '?') add("Staged", line[0]);
            if (line[1] != ' ') add("Changes", line[1]);
        }
        m_diff->setPlainText(m_files->topLevelItemCount() ? "Select a file to view its diff." : "Working tree clean.");
    });
}

void GitPanel::selected(const QString &operation)
{
    auto *item = m_files->currentItem();
    if (!item || m_busy) return;
    const QString path = item->data(0, Qt::UserRole).toString();
    const bool staged = item->data(0, Qt::UserRole + 1).toBool();
    if (operation == "diff")
    {
        QStringList args{"diff", "--no-ext-diff", "--no-textconv", "--no-color"};
        if (staged) args << "--cached";
        run(args << "--" << path, [this](const QByteArray &out)
        { m_diff->setPlainText(out.isEmpty() ? "No tracked diff. Stage new files to preview them." : QString::fromUtf8(out)); });
    }
    else if (staged == (operation == "reset"))
        run({operation, "--", path}, [this](const QByteArray &) { status(); });
}
