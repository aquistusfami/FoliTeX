#include "window.h"
#include <archive.h>
#include <archive_entry.h>
#include <hunspell.hxx>
#include <QCryptographicHash>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFontDatabase>
#include <QInputDialog>
#include <QMessageBox>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QVBoxLayout>
#include <memory>
#include <chrono>

QString Window::extractZip(const QString &zip, const QString &parent, QString &folder, QString &main)
{
    std::unique_ptr<archive, decltype(&archive_read_free)> reader(archive_read_new(), archive_read_free);
    auto *a = reader.get();
    archive_read_support_format_zip(a);
    if (archive_read_open_filename(a, QFile::encodeName(zip), 65536) != ARCHIVE_OK)
        return "Cannot open ZIP archive.";
    QTemporaryDir target(QDir(parent).filePath(QFileInfo(zip).completeBaseName() + "-XXXXXX"));
    if (!target.isValid()) return target.errorString();
    QStringList sources;
    archive_entry *entry;
    int status, count = 0;
    qint64 total = 0;
    while ((status = archive_read_next_header(a, &entry)) == ARCHIVE_OK)
    {
        if (++count > 10000) return "ZIP exceeds 10,000 entries.";
        const QString name = QString::fromUtf8(archive_entry_pathname_utf8(entry));
        if (name.isEmpty() || name.startsWith('/') || name.contains('\\') || name.contains(':')
            || name.split('/').contains("..") || archive_entry_symlink(entry) || archive_entry_hardlink(entry)
            || archive_entry_is_encrypted(entry)) return "Unsafe or encrypted ZIP entry.";
        // Git runs programs named in a repository's config, so an archive must not bring one. NTFS also
        // reads ".git", ".git." and ".git " as one name, and GIT~1 as its short form.
        static const QRegularExpression git(R"((^|/)(\.git[. ]*|git~\d+)(/|$))", QRegularExpression::CaseInsensitiveOption);
        if (name.contains(git)) continue;
        const QString path = target.filePath(QDir::cleanPath(name));
        if (archive_entry_filetype(entry) == AE_IFDIR) continue;
        if (archive_entry_filetype(entry) != AE_IFREG || !QDir().mkpath(QFileInfo(path).absolutePath()))
            return "Unsupported ZIP entry: " + name;
        QFile file(path);
        if (!file.open(QIODevice::NewOnly | QIODevice::WriteOnly)) return "Cannot create " + name;
        char buffer[65536];
        qint64 n;
        while ((n = archive_read_data(a, buffer, sizeof buffer)) > 0)
        {
            total += n;
            if (total > 512LL * 1024 * 1024) return "Extracted project exceeds 512 MiB.";
            if (file.write(buffer, n) != n) return file.errorString();
        }
        if (n < 0 || !file.flush()) return "Cannot extract " + name;
        if (path.endsWith(".tex", Qt::CaseInsensitive) && !name.startsWith("__MACOSX/")) sources << path;
    }
    if (status != ARCHIVE_EOF || archive_read_close(a) != ARCHIVE_OK) return "Invalid or damaged ZIP archive.";
    if (sources.isEmpty()) return "No TeX source in this archive.";
    main = sources.first();
    for (const auto &path : sources)
        if (path.endsWith("/main.tex", Qt::CaseInsensitive))
        {
            main = path;
            if (path == target.filePath("main.tex")) break;
        }
    folder = target.path();
    target.setAutoRemove(false);
    return {};
}

void Window::importZip()
{
    const QString zip = QFileDialog::getOpenFileName(this, "Import Overleaf project", {}, "ZIP archives (*.zip *.ZIP)");
    if (zip.isEmpty()) return;
    const QString parent = QFileDialog::getExistingDirectory(this, "Create a new project folder inside…", QFileInfo(zip).absolutePath());
    if (parent.isEmpty()) return;
    QString folder, main;
    const QString error = extractZip(zip, parent, folder, main);
    if (!error.isEmpty()) { QMessageBox::warning(this, "Import failed", error); return; }
    openWorkspace(folder);
    addRecent(folder);
    QSettings().setValue("workspace", folder);
    if (openSource(main)) keepStatus("Imported into " + folder + " · Only build projects you trust");
}

static QDir historyFolder(const QString &path)
{
    const auto id = QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha256).toHex();
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/history/" + id);
}

QStringList Window::history(const QString &path)
{
    const auto dir = historyFolder(path);
    auto files = dir.entryList({"*.txt"}, QDir::Files | QDir::NoSymLinks, QDir::Name | QDir::Reversed);
    for (auto &file : files) file = dir.filePath(file);
    return files;
}

bool Window::checkpoint(const QString &path, const QString &text, const QString &kind)
{
    const auto dir = historyFolder(path);
    using namespace std::chrono;
    const QString stamp = QString::number(duration_cast<nanoseconds>(system_clock::now().time_since_epoch()).count());
    QTemporaryFile file(dir.filePath(stamp + "-" + kind + "-XXXXXX.txt"));
    const QByteArray bytes = text.toUtf8();
    if (!QDir().mkpath(dir.path()) || !file.open() || file.fileName().isEmpty() || file.write(bytes) != bytes.size() || !file.flush())
    {
        keepStatus("Could not create local history for " + QFileInfo(path).fileName());
        return false;
    }
    file.setAutoRemove(false);
    file.close();
    for (const auto &old : history(path).mid(20)) QFile::remove(old);
    return true;
}

static QString unifiedDiff(const QString &snapshot, const QString &current)
{
    QTemporaryFile now;
    const auto bytes = current.toUtf8();
    if (!now.open() || now.write(bytes) != bytes.size() || !now.flush()) return {};
    QProcess diff;
    diff.start(findProgram("diff"), {"-u", "-L", "Checkpoint", "-L", "Current tab", "--", snapshot, now.fileName()});
    if (!diff.waitForFinished(3000) || diff.exitStatus() != QProcess::NormalExit || diff.exitCode() != 1) return {};
    return QString::fromUtf8(diff.readAllStandardOutput());
}

void Window::showHistory(bool agent)
{
    auto *editor = currentEditor();
    if (!editor) return;
    const QString path = editor->property("path").toString();
    const auto files = history(path);
    if (files.isEmpty()) { keepStatus("No local history for this file yet"); return; }
    QDialog dialog(this);
    dialog.setWindowTitle((agent ? "Review agent changes — " : "Local history — ") + QFileInfo(path).fileName());
    dialog.resize(800, 520);
    auto *layout = new QVBoxLayout(&dialog);
    auto *versions = new QComboBox;
    versions->setAccessibleName("Checkpoint");
    int preferred = -1;
    for (const auto &file : files)
    {
        const QFileInfo info(file);
        const QString kind = info.fileName().section('-', 1, 1);
        if (agent && preferred < 0 && kind == "Agent") preferred = versions->count();
        versions->addItem(info.lastModified().toString("yyyy-MM-dd hh:mm:ss.zzz") + "   " + kind, file);
    }
    if (preferred >= 0) versions->setCurrentIndex(preferred);
    if (agent)
    {
        auto *note = new QLabel(preferred >= 0
            ? "Review changes to this file since the last agent checkpoint. Restoring changes only the editor."
            : "No agent checkpoint available. Comparing this tab with local history.");
        note->setWordWrap(true);
        layout->addWidget(note);
    }
    layout->addWidget(versions);
    auto *view = new QPlainTextEdit;
    view->setReadOnly(true);
    view->setAccessibleName("Changes since checkpoint");
    view->setFont(monoFont());
    view->setLineWrapMode(QPlainTextEdit::NoWrap);
    layout->addWidget(view);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    auto *restore = buttons->addButton("Restore in editor", QDialogButtonBox::ActionRole);
    restore->setAutoDefault(false);
    buttons->button(QDialogButtonBox::Close)->setDefault(true);
    layout->addWidget(buttons);
    QString snapshot;
    auto refresh = [&]
    {
        QFile file(versions->currentData().toString());
        restore->setEnabled(false);
        view->setExtraSelections({});
        if (!file.open(QIODevice::ReadOnly)) { view->setPlainText("Checkpoint unavailable."); return; }
        const QByteArray bytes = file.readAll();
        if (file.error() != QFile::NoError || !bytes.isValidUtf8()) { view->setPlainText("Cannot read checkpoint."); return; }
        snapshot = QString::fromUtf8(bytes);
        const QString current = editor->document()->toRawText().replace(QChar::ParagraphSeparator, '\n');
        if (snapshot == current) { view->setPlainText("No changes since this checkpoint."); return; }
        const QString patch = unifiedDiff(file.fileName(), current);
        view->setPlainText(patch.isEmpty() ? "Diff unavailable. Checkpoint contents:\n" + snapshot : patch);
        if (!patch.isEmpty())
        {
            QList<QTextEdit::ExtraSelection> lines;
            for (auto block = view->document()->findBlockByNumber(2); block.isValid(); block = block.next())
            {
                const QString line = block.text();
                if (!line.startsWith('+') && !line.startsWith('-')) continue;
                QTextEdit::ExtraSelection marked;
                marked.cursor = QTextCursor(block);
                marked.format.setProperty(QTextFormat::FullWidthSelection, true);
                marked.format.setBackground(line.startsWith('+') ? QColor(40, 170, 90, 45) : QColor(230, 75, 75, 45));
                lines.append(marked);
            }
            view->setExtraSelections(lines);
        }
        restore->setEnabled(true);
    };
    connect(versions, &QComboBox::currentIndexChanged, &dialog, refresh);
    connect(editor, &QTextEdit::textChanged, &dialog, refresh);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(restore, &QPushButton::clicked, &dialog, &QDialog::accept);
    refresh();
    if (dialog.exec() != QDialog::Accepted) return;
    disconnect(editor, &QTextEdit::textChanged, &dialog, nullptr);
    QTextCursor cursor(editor->document());
    cursor.select(QTextCursor::Document);
    cursor.insertText(snapshot);
    keepStatus("Restored in editor · Ctrl+Z to undo · Ctrl+S to save");
}

void Window::checkSpelling()
{
    auto *editor = currentEditor();
    if (!editor || onlyReading()) return;
    QStringList dictionaries;
    const QString saved = QSettings().value("dictionary").toString();
    if (QFileInfo::exists(saved)) dictionaries << saved;
    QStringList folders = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, "hunspell", QStandardPaths::LocateDirectory);
    folders << "/usr/share/myspell/dicts";
    for (const auto &folder : folders)
        for (const auto &name : QDir(folder).entryList({"*.dic"}, QDir::Files))
            dictionaries << QDir(folder).filePath(name);
    dictionaries.removeDuplicates();
    const QString browse = "Choose another dictionary…";
    dictionaries << browse;
    bool chosen = false;
    QString dic = QInputDialog::getItem(this, "Check spelling", "Hunspell dictionary:", dictionaries, 0, false, &chosen);
    if (!chosen) return;
    if (dic == browse) dic = QFileDialog::getOpenFileName(this, "Choose Hunspell dictionary", {}, "Dictionaries (*.dic)");
    if (dic.isEmpty()) return;
    const QString aff = dic.chopped(4) + ".aff";
    if (!QFileInfo(aff).isReadable() || !QFileInfo(dic).isReadable())
    { QMessageBox::warning(this, "Dictionary", "Choose a readable .dic with its matching .aff file."); return; }
    Hunspell dictionary(QFile::encodeName(aff).constData(), QFile::encodeName(dic).constData());
    if (QString::fromStdString(dictionary.get_dict_encoding()).compare("UTF-8", Qt::CaseInsensitive))
    { QMessageBox::warning(this, "Dictionary", "Choose a UTF-8 dictionary."); return; }
    QSettings().setValue("dictionary", dic);
    const QString source = Editor::spellingText(editor->toPlainText(), editor->typst());
    static const QRegularExpression word(R"(\p{L}[\p{L}\p{M}]*(?:['’]\p{L}[\p{L}\p{M}]*)*)");
    int offset = 0;
    QSet<QString> ignored;
    for (auto it = word.globalMatch(source); it.hasNext();)
    {
        const auto match = it.next();
        const QString token = match.captured().normalized(QString::NormalizationForm_C); // dictionaries hold composed letters
        if (ignored.contains(token) || dictionary.spell(token.toStdString())) continue;
        QTextCursor cursor(editor->document());
        cursor.setPosition(match.capturedStart() + offset);
        cursor.setPosition(match.capturedEnd() + offset, QTextCursor::KeepAnchor);
        editor->setTextCursor(cursor);
        QStringList suggestions{token};
        for (const auto &option : dictionary.suggest(token.toStdString())) suggestions << QString::fromStdString(option);
        const int revision = editor->document()->revision();
        QInputDialog dialog(this);
        dialog.setWindowTitle("Check spelling");
        dialog.setLabelText(QString("Line %1 · %2\nChoose or type a correction. Keep the original to ignore this word.").arg(editor->lineNumber()).arg(token));
        dialog.setComboBoxItems(suggestions);
        dialog.setComboBoxEditable(true);
        dialog.setOkButtonText("Next");
        dialog.setCancelButtonText("Stop");
        if (dialog.exec() != QDialog::Accepted) return;
        const QString replacement = dialog.textValue();
        if (revision != editor->document()->revision()) { keepStatus("Document changed · Run spell check again"); return; }
        if (replacement == token || replacement.isEmpty()) ignored.insert(token);
        else
        {
            cursor.insertText(replacement);
            offset += replacement.size() - match.capturedLength();
        }
    }
    keepStatus("Spell check complete");
}
