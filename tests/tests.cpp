#include "window.h"
#include "markdown.h"
#include "gitpanel.h"
#include "live.h"
#include <QTcpServer>
#include <QTcpSocket>
#include "palette.h"
#include "agent.h"
#ifdef Q_OS_WIN
#include "windowsupdate.h"
#include <qt_windows.h>
#endif
#ifdef FOLITEX_WINDOWS_TERMINAL
#include "winterminal.h"
#endif
#ifdef FOLITEX_TERMINAL
#include <qtermwidget.h>
#endif
#include <archive.h>
#include <archive_entry.h>
#include <QInputDialog>
#include <QSettings>
#include <QClipboard>
#include <QComboBox>
#include <QListWidget>
#include <QToolButton>
#include <QStackedWidget>
#include <QTabBar>
#include <QMenuBar>
#include <QToolTip>
#include <QHelpEvent>
#include <QPushButton>
#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QLibraryInfo>
#include <QPdfWriter>
#include <QVersionNumber>
#include <QPainter>
#include <QScrollBar>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QDir>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QAction>
#include <QCompleter>
#include <QStringListModel>
#include <QTreeWidget>
#include <QLineEdit>
#ifdef Q_OS_WIN
#include "folitexstyle.h"
#include <QStyleFactory>
#endif
#include <QFileSystemModel>
#include <QClipboard>
#include <QFontDatabase>
#include <QAbstractTextDocumentLayout>
#include <QAbstractItemView>
#include <QFileDialog>
#include <QMessageBox>
#ifdef Q_OS_UNIX
#include <signal.h>
#endif

class Tests : public QObject
{
    Q_OBJECT
private slots:
    // Without an organization, QSettings stores nothing on Windows.
    void initTestCase() { QCoreApplication::setOrganizationName("FoliTeX tests"); }
    void typstDocument();
    void liveEditing();
    void gitPanel();
    void documentPathsStayLocal();
    void toolsIgnoreCurrentFolder();
    void agentShimPrompt();
    void zotero();
    void historyReview();
    void spelling();
    void overleafZip();
    void projectNavigation();
    void rootFiles();
    void editorCommentUndo();
    void completionAndSnippets();
    void editorAidsAndOutline();
    void typingAids();
    void projectWords();
    void editorKeys();
    void editorPlace();
    void listsAndUndo();
    void picturesAndFileNames();
    void pasteIsOneUndoStep();
    void escapedBrackets();
    void completionIgnoresComments();
    void bibliographyRefresh();
    void workspaceTree();
    void externalEditsReload();
    void recreatedFileReloads();
    void externalFormatReload();
    void saveAsOpenTab();
    void pdfFindNavigation();
    void pdfInteraction();
    void pdfBlankSelection();
    void pdfZeroPages();
    void pdfStaleTiles();
    void findReplace();
    void tabIndent();
    void continueList();
    void inverseSearchWord();
    void sessionRestore();
    void projectReferences();
    void mathAndImagePreview();
    void markdownReading();
    void markdownSource();
    void markdownFormulas();
    void markdownTyping();
    void severalCursors();
    void markdownExtras();
    void markdownExport();
    void markdownBeside();
    void presentation();
    void folding();
    void syntaxColors();
    void buildOnSave();
    void buildSavesAuxiliaryTabs();
    void explorerOperations();
    void fontThemeAndTemplates();
    void undoWithWrapIndent();
    void tabScrolling();
    void packageCompletion();
    void menuBarToggle();
    void buildProblems();
    void logPathsWithParentheses();
    void packageErrorProblems();
    void rebuildKeepsWarnings();
    void wordWrap();
    void kineticScroll();
    void touchpadPixels();
    void wheelAnimation();
    void tiledPdf();
    void pageThatJustFits();
    void readingPdf();
    void navigationHistory();
    void quickOpenAndCommands();
    void selectionBarAndFocusMode();
    void honestEmptyStates();
    void buildFailureEmptyProblemsState();
    void panelMaximizeAndRestore();
    void agentPanel();
    void terminalPanel();
    void agentTerminal();
    void windowsAgentTerminal();
    void windowsPortableUpdate();
    void darkPdfPages();
    void compilation();
    void buildBoundaryCases_data();
    void buildBoundaryCases();
    void cancellationKeepsUnrelatedProcess();
    void utf8AndInvalidInput();
    void pdfErrors();
    void sourceRoundtrip();
    void mixedNewlinesRejected();
    void immediateCancellation();
    void largePdfViewport();
    void failedTileDoesNotSpin();
    void cancellationCleansOrphanCompiler();
    void selfSaveNoFalseConflict();
    void shortcutGuardsUnfocusedEditor();
    void buildPreparesReferencedSubdirs();
    void inverseSyncRelativePath();
    void presentationPrefetchRespectsCacheBudget();
    void pdfReloadPreservesViewAndSwitchResets();
    void programmaticScrollStopsSmoothScroll();
    void gutterGeometryTracksFontAndLines();
    void fontZoomDoesNotWipeRedo();
    void closingBracketSkipWhenBalanced();
    void insertTemplateLiteralBulletAndMultiline();
    void beamerEnvironmentCompletion();
    void enterAutoIndentCapAndFoldedHeader();
    // --- Task A: editor jumps, selection bar labels, Go to definition ---
    void problemJumpFollowsEdits();
    void goToLineCentresOffscreen();
    void selectionBarLabels();
    void goToDefinition();
    // --- Task B: forward-SyncTeX landing ---
    void forwardSyncLandingAndHighlight();
    void forwardSyncPendingAndCancelled();
    void goToPageKeepsTopPlacementWithoutMark();
    // --- Task C ---
    void pdfFollowsTabDocument();
    void syncProcessReplacesOlderRun();
    void outputLogPreservesScroll();
    void panelKeyboardNavigation();
    void buildStatusElapsedAndStalePdf();
    void problemsListColumnsAndColors();
    void problemCountersShowOnlyProblems();
    void narrowWindowHidesProblemFilter();
    void magicProgramSelectsEngine();
    void keyboardPdfSourceNavigation();
    void syncAfterBuildRunsForwardSync();
    void cleanAuxiliaryFilesKeepsPdf();
};

static void write(const QString &path, const QByteArray &text)
{
    QFile file(path); QVERIFY(file.open(QIODevice::WriteOnly)); QCOMPARE(file.write(text), text.size());
}

void Tests::typstDocument()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("Ghi chú.typ");
    write(path, "= Title\n== Nội dung\n$ x^2 $\n");
    Window w;
    QVERIFY(w.openSource(path));
    auto *e = w.currentEditor();
    QVERIFY(e->typst());
    QCOMPARE(BuildRunner::rootFile(path), path);
    QVERIFY(BuildRunner::pdfPath(path) != BuildRunner::pdfPath(dir.filePath("Ghi chú.tex")));
    w.refreshOutline();
    QCOMPARE(w.m_outline->topLevelItemCount(), 1);
    QCOMPARE(w.m_outline->topLevelItem(0)->child(0)->text(0), "Nội dung");
    e->toggleComment();
    QVERIFY(e->toPlainText().startsWith("// = Title"));
    e->toggleComment();
    QVERIFY(e->toPlainText().startsWith("= Title"));
    e->selectAll();
    e->insertTemplate("\\textbf{•}");
    QVERIFY(e->toPlainText().startsWith("*= Title"));
    e->undo();
    if (QStandardPaths::findExecutable("typst").isEmpty()) QSKIP("Typst not installed");
    QSignalSpy built(&w, &Window::buildFinished);
    w.build();
    QTRY_COMPARE_WITH_TIMEOUT(built.size(), 1, 15000);
    QVERIFY2(built.takeFirst().first().toBool(), qPrintable(w.m_log->toPlainText()));
    QVERIFY(QFileInfo::exists(BuildRunner::pdfPath(path)));
    e->moveCursor(QTextCursor::End);
    e->insertPlainText("#missingvariable()");
    w.build();
    QTRY_COMPARE_WITH_TIMEOUT(built.size(), 1, 15000);
    QVERIFY(!built.takeFirst().first().toBool());
    QVERIFY2(!w.m_problems.isEmpty(), qPrintable(w.m_log->toPlainText()));
    QCOMPARE(w.m_problems.first().line, 4);
    QCOMPARE(w.m_problems.first().file, path);
    QVERIFY(w.m_problems.first().error);
}

void Tests::liveEditing()
{
    QTemporaryDir dir;
    const auto path = dir.filePath("paper.typ");
    write(path, "Xin chào\n");
    Window host, guest;
    QVERIFY(host.openSource(path));
    auto *a = host.currentEditor();
    auto *untouched = guest.currentEditor();
    untouched->insertPlainText("private");
    QString code = host.m_live->host(a);
    QVERIFY(!code.isEmpty());
    QVERIFY(!guest.m_live->join("invalid"));
    QString wrong = code;
    wrong.back() = code.back() == '0' ? '1' : '0';
    QVERIFY(guest.m_live->join(wrong));
    QTRY_VERIFY(!guest.m_live->active());
    QCOMPARE(guest.currentEditor(), untouched);
    QVERIFY(host.m_live->active());
    QVERIFY(guest.m_live->join(code));
    QTRY_VERIFY(guest.m_live->editor());
    auto *b = guest.currentEditor();
    QVERIFY(b != untouched && b->typst());
    QVERIFY(b->property("path").toString().isEmpty());
    QCOMPARE(b->toPlainText(), a->toPlainText());
    a->moveCursor(QTextCursor::Start);
    a->insertPlainText("= ");
    b->moveCursor(QTextCursor::End);
    b->insertPlainText("Guest\n");
    QTRY_COMPARE(b->toPlainText(), QString("= Xin chào\nGuest\n"));
    QTRY_COMPARE(a->toPlainText(), b->toPlainText());
    b->moveCursor(QTextCursor::End);
    b->insertPlainText("Test");
    QTRY_COMPARE(a->toPlainText(), b->toPlainText());
    a->moveCursor(QTextCursor::End);
    a->insertPlainText("123");
    QTRY_COMPARE(b->toPlainText(), a->toPlainText());
    QCOMPARE(untouched->toPlainText(), "private");
    QFile saved(path);
    QVERIFY(saved.open(QIODevice::ReadOnly));
    QCOMPARE(saved.readAll(), QByteArray("Xin chào\n"));
    a->selectAll();
    a->insertPlainText("Host version");
    b->selectAll();
    b->insertPlainText("Guest version");
    QTRY_VERIFY(!host.m_live->active() && !guest.m_live->active());
    QCOMPARE(a->toPlainText(), "Host version");
    QCOMPARE(b->toPlainText(), "Guest version");
    QVERIFY(a->document()->isModified());
    QVERIFY(b->document()->isModified());
    QVERIFY(!host.m_live->host(a).isEmpty());
    host.m_live->stop();
    QVERIFY(!host.m_live->active());
}

void Tests::gitPanel()
{
    if (QStandardPaths::findExecutable("git").isEmpty()) QSKIP("Git unavailable");
    QTemporaryDir dir;
    auto git = [&](QStringList args)
    {
        QProcess p;
        p.setWorkingDirectory(dir.path());
        p.start("git", args);
        if (!p.waitForFinished() || p.exitCode()) return QByteArray("failed");
        return p.readAllStandardOutput();
    };
    QCOMPARE(git({"init", "-q"}), "");
    QCOMPARE(git({"config", "user.name", "FoliTeX Test"}), "");
    QCOMPARE(git({"config", "user.email", "test@example.invalid"}), "");
    QCOMPARE(git({"config", "commit.gpgSign", "false"}), "");
    QCOMPARE(git({"config", "core.hooksPath", "disabled-hooks"}), "");
    write(dir.filePath("a [1].tex"), "first\n");
#ifdef Q_OS_UNIX
    // Stands for a hostile repository: Git runs this program just to answer "status".
    const QString ran = dir.filePath(".git/monitor-ran");
    write(dir.filePath(".git/monitor"), "#!/bin/sh\ntouch '" + ran.toUtf8() + "'\n");
    QFile::setPermissions(dir.filePath(".git/monitor"), QFileDevice::ReadOwner | QFileDevice::ExeOwner);
    QCOMPARE(git({"config", "core.fsmonitor", dir.filePath(".git/monitor")}), "");
#endif
    QSettings().remove("trustedRepositories");
    auto forget = qScopeGuard([] { QSettings().remove("trustedRepositories"); });
    Window w;
    w.openWorkspace(dir.path());
    w.m_panel->setCurrentWidget(w.m_git);
    auto *files = w.m_git->findChild<QTreeWidget *>();
    auto *diff = w.m_git->findChild<QPlainTextEdit *>();
    auto click = [&](const QString &name)
    {
        for (auto *button : w.m_git->findChildren<QPushButton *>())
            if (button->text() == name) { button->click(); return; }
        QFAIL("Missing Git action");
    };
    w.m_git->refresh();
    QVERIFY(w.m_git->isEnabled()); // no Git process was started
    QVERIFY(diff->toPlainText().contains("Trust it only if"));
    QVERIFY(files->isHidden() && w.m_git->findChild<QLineEdit *>()->isHidden()); // nothing to act on yet
#ifdef Q_OS_UNIX
    QVERIFY(!QFileInfo::exists(ran));
    click("Trust repository");
    QTRY_VERIFY(QFileInfo::exists(ran)); // the stand-in works, so the check above means something
    QTRY_VERIFY(w.m_git->isEnabled());
    QCOMPARE(git({"config", "--unset", "core.fsmonitor"}), "");
    click("Refresh");
#else
    click("Trust repository");
#endif
    QCOMPARE(QSettings().value("trustedRepositories").toStringList().size(), 1);
    QTRY_COMPARE(files->topLevelItemCount(), 1);
    files->setCurrentItem(files->topLevelItem(0));
    QTRY_VERIFY(w.m_git->isEnabled());
    click("Stage");
    QTRY_VERIFY(w.m_git->isEnabled());
    QCOMPARE(git({"diff", "--cached", "--name-only"}).trimmed(), "a [1].tex");
    files->setCurrentItem(files->topLevelItem(0));
    QTRY_VERIFY(diff->toPlainText().contains("+first"));
    click("Unstage");
    QTRY_VERIFY(w.m_git->isEnabled());
    QCOMPARE(git({"diff", "--cached", "--name-only"}), "");
    files->setCurrentItem(files->topLevelItem(0));
    QTRY_VERIFY(w.m_git->isEnabled());
    click("Stage");
    QTRY_VERIFY(w.m_git->isEnabled());
    w.m_git->findChild<QLineEdit *>()->setText("Save draft");
    click("Commit staged");
    QTRY_VERIFY(w.m_git->isEnabled());
    QCOMPARE(git({"log", "-1", "--format=%s"}).trimmed(), "Save draft");
    QCOMPARE(files->topLevelItemCount(), 0);
}

void Tests::documentPathsStayLocal()
{
    QVERIFY(leavesServer("//evil/share/main.tex", "C:/paper/main.tex"));
    QVERIFY(leavesServer("\\\\evil\\share\\main.tex", "C:/paper/main.tex"));
    QVERIFY(leavesServer("//evil/share/main.tex", "//office/papers/main.tex"));
    QVERIFY(leavesServer("//?/UNC/evil/share/main.tex", "//?/C:/paper/main.tex"));
    QVERIFY(!leavesServer("//Office/papers/refs.bib", "//office/papers/main.tex"));
    QVERIFY(!leavesServer("C:/shared/main.tex", "C:/paper/main.tex"));
    QVERIFY(!leavesServer("/home/me/main.tex", "/home/me/chapter.tex"));
#ifdef Q_OS_WIN
    QTemporaryDir dir;
    const QString chapter = dir.filePath("chapter.tex");
    write(chapter, "% !TeX root = //folitex.invalid/share/main.tex\nText\n");
    QCOMPARE(BuildRunner::rootFile(chapter), QString());
#endif
}

void Tests::toolsIgnoreCurrentFolder()
{
#ifndef Q_OS_WIN
    QSKIP("only Windows looks for programs in the current folder");
#else
    QTemporaryDir dir;
    QVERIFY(QFile::copy(qEnvironmentVariable("ComSpec"), dir.filePath("folitex-planted.exe")));
    const QString before = QDir::currentPath();
    auto restore = qScopeGuard([&] { QDir::setCurrent(before); });
    QVERIFY(QDir::setCurrent(dir.path()));
    const QString found = findProgram("folitex-planted");
    QVERIFY(QFileInfo(found).isAbsolute());
    QVERIFY(!QFileInfo::exists(found));
    QProcess process;
    process.start(found, {"/c", "exit"});
    QVERIFY(!process.waitForStarted());
    QCOMPARE(process.error(), QProcess::FailedToStart);
    QVERIFY(QFileInfo(findProgram("cmd")).isAbsolute()); // still finds what is on PATH
    QVERIFY(QFileInfo::exists(findProgram("cmd")));
#endif
}

void Tests::agentShimPrompt()
{
#ifndef Q_OS_WIN
    QSKIP("only Windows starts agents through .cmd shims");
#else
    QTemporaryDir bin, project;
    const QString log = QDir::toNativeSeparators(bin.filePath("args.txt")), planted = bin.filePath("planted.txt");
    const QString console = QDir::toNativeSeparators(bin.filePath("console.txt"));
    write(bin.filePath("codex.cmd"), "@powershell -NoProfile -Command \"[IO.File]::WriteAllText('" + console.toLocal8Bit()
          + "', [Console]::IsOutputRedirected)\"\r\n@echo [%*]> \"" + log.toLocal8Bit() + "\"\r\n");
    const QByteArray path = qgetenv("PATH");
    auto restore = qScopeGuard([&] { qputenv("PATH", path); });
    qputenv("PATH", QDir::toNativeSeparators(bin.path()).toLocal8Bit() + ";" + path);
    Window window;
    window.openWorkspace(project.path());
    window.m_agent->refresh();
    auto *combo = window.m_agent->m_agents;
    combo->setCurrentIndex(combo->findText("Codex"));
    QVERIFY(window.m_agent->program().endsWith(".cmd", Qt::CaseInsensitive));
    const QString prompt = "Fix 'x\" & echo planted> \"" + QDir::toNativeSeparators(planted) + "\" & rem '";
    window.m_agent->openExternal(prompt);
    QFile args(log);
    QTRY_VERIFY_WITH_TIMEOUT(args.exists() && args.size() > 0, 30000);
    QVERIFY(args.open(QIODevice::ReadOnly));
    QCOMPARE(args.readAll().trimmed(), "[]");
    QFile ownConsole(console);
    QVERIFY(ownConsole.open(QIODevice::ReadOnly));
    QCOMPARE(ownConsole.readAll().trimmed(), "False"); // the agent draws in its own console, not in ours
    QVERIFY(!QFileInfo::exists(planted));
    QCOMPARE(QGuiApplication::clipboard()->text(), prompt);
#endif
}

void Tests::zotero()
{
    QTemporaryDir dir;
    const QString main = dir.filePath("main.tex"), bib = dir.filePath("refs.bib");
    write(main, "\\documentclass{article}\n\\bibliography{refs}\n");
    write(bib, "@book{old,title={Keep}}\n");
    Window w;
    QVERIFY(w.openSource(main));
    auto *origin = w.currentEditor();
    QCOMPARE(origin->bibliographies(), QStringList{bib});
    QTcpServer server;
    if (!server.listen(QHostAddress::LocalHost, 23119)) QSKIP("Zotero port in use");
    QByteArray request;
    connect(&server, &QTcpServer::newConnection, &w, [&]
    {
        auto *socket = server.nextPendingConnection();
        connect(socket, &QTcpSocket::readyRead, &w, [&, socket]
        {
            request += socket->readAll();
            if (!request.contains("\r\n\r\n")) return;
            const QByteArray result = R"([{"data":{"title":"Math","date":"2026"},"bibtex":"@book{new,title={Math}}"}])";
            socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "
                          + QByteArray::number(result.size()) + "\r\n\r\n" + result);
            socket->disconnectFromHost();
        });
    });
    QTimer interact;
    int turns = 0;
    connect(&interact, &QTimer::timeout, &w, [&]
    {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog) return;
        if (++turns > 200) { dialog->reject(); return; }
        if (turns == 1)
        {
            dialog->findChild<QLineEdit *>()->setText("Math & logic");
            for (auto *button : dialog->findChildren<QPushButton *>())
                if (button->text() == "Search") button->click();
        }
        auto *list = dialog->findChild<QListWidget *>();
        if (list && list->count()) { list->setCurrentRow(0); dialog->accept(); }
    });
    interact.start(10);
    w.citeZotero();
    interact.stop();
    QVERIFY(request.startsWith("GET /api/users/0/items/top?"));
    QVERIFY(request.contains("Math%20%26%20logic"));
    // Qt versions differ in HTTP field-name casing.
    QVERIFY2(QString::fromLatin1(request).contains(QRegularExpression(R"(\r\n(?i:user-agent):\s*FoliTeX/)")), request.constData());
    QCOMPARE(w.currentEditor(), origin);
    QVERIFY(origin->toPlainText().contains("\\cite{new}"));
    QCOMPARE(w.insertCitation(bib, "@book{new,title={Math}}"), QString());
    QVERIFY(!w.insertCitation(bib, "@book{new,title={Different}}").isEmpty());
    QVERIFY(w.openSource(bib));
    QCOMPARE(w.currentEditor()->toPlainText(), "@book{old,title={Keep}}\n@book{new,title={Math}}\n");
    QVERIFY(w.currentEditor()->document()->isModified());
}

void Tests::historyReview()
{
    QTemporaryDir dir;
    const auto path = dir.filePath("paper.tex");
    write(path, "original\r\n");
    Window w;
    QVERIFY(w.openSource(path));
    auto *e = w.currentEditor();
    e->setPlainText("checkpoint\n");
    QVERIFY(w.save(e));
    QCOMPARE(Window::history(path).size(), 1);
    emit w.m_agent->starting();
    write(path, "agent edit\r\n");
    w.reloadSource(e);
    QCOMPARE(Window::history(path).size(), 3);
    bool reviewed = false;
    QTimer::singleShot(0, &w, [&]
    {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog) return;
        const auto patch = dialog->findChild<QPlainTextEdit *>()->toPlainText();
        reviewed = patch.contains("-checkpoint") && patch.contains("+agent edit")
            && dialog->findChild<QComboBox *>()->currentText().contains("Agent");
        for (auto *button : dialog->findChildren<QPushButton *>())
            if (button->text() == "Restore in editor") { button->click(); return; }
        dialog->reject();
    });
    w.showHistory(true);
    QVERIFY(reviewed);
    QCOMPARE(e->toPlainText(), "checkpoint\n");
    QVERIFY(e->document()->isModified());
    QFile source(path);
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), "agent edit\r\n");
    e->undoText();
    QCOMPARE(e->toPlainText(), "agent edit\n");
    for (int i = 0; i < 22; ++i) QVERIFY(w.checkpoint(path, QString::number(i), "Checkpoint"));
    const auto versions = Window::history(path);
    QCOMPARE(versions.size(), 20);
    QFile newest(versions.first());
    QVERIFY(newest.open(QIODevice::ReadOnly));
    QCOMPARE(newest.readAll(), "21");
}

void Tests::spelling()
{
    QTemporaryDir dir;
    const auto dic = dir.filePath("test.dic");
    write(dic, "2\nhello\nworld\n");
    write(dir.filePath("test.aff"), "SET UTF-8\n");
    QSettings settings;
    const auto previous = settings.value("dictionary");
    auto cleanup = qScopeGuard([&] {
        if (previous.isValid()) settings.setValue("dictionary", previous);
        else settings.remove("dictionary");
    });
    settings.setValue("dictionary", dic);
    Window w;
    auto *editor = w.currentEditor();
    const QString prefix = "\\section{hello} $zzz$ \\label{xyz} \\ref{xyz} % zzz\n"
                           "\\begin{align}zzz\\end{align} \\verb|zzz| ";
    editor->setPlainText(prefix + "helo worlld");
    int step = 0;
    QTimer respond;
    connect(&respond, &QTimer::timeout, &w, [&]
    {
        auto *dialog = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
        if (!dialog) { if (auto *other = qobject_cast<QDialog *>(QApplication::activeModalWidget())) other->reject(); return; }
        if (++step > 3) { dialog->reject(); return; }
        if (step == 2) dialog->setTextValue("hello");
        if (step == 3) dialog->setTextValue("world");
        dialog->accept();
    });
    respond.start(5);
    w.checkSpelling();
    QCOMPARE(step, 3);
    QCOMPARE(editor->toPlainText(), prefix + "hello world");
}

void Tests::overleafZip()
{
    QTemporaryDir dir;
    const auto zip = dir.filePath("export.zip");
    auto create = [&](const QString &extra)
    {
        auto *a = archive_write_new();
        QCOMPARE(archive_write_set_format_zip(a), ARCHIVE_OK);
        QCOMPARE(archive_write_open_filename(a, QFile::encodeName(zip)), ARCHIVE_OK);
        for (const auto &name : QStringList{"main.tex", extra})
        {
            auto *entry = archive_entry_new();
            archive_entry_set_pathname(entry, name.toUtf8());
            archive_entry_set_filetype(entry, AE_IFREG);
            archive_entry_set_perm(entry, 0644);
            archive_entry_set_size(entry, 4);
            QCOMPARE(archive_write_header(a, entry), ARCHIVE_OK);
            QCOMPARE(archive_write_data(a, "text", 4), 4);
            archive_entry_free(entry);
        }
        QCOMPARE(archive_write_free(a), ARCHIVE_OK);
    };
    QString folder, main;
    create("../escaped.tex");
    QVERIFY(!Window::extractZip(zip, dir.path(), folder, main).isEmpty());
    QVERIFY(!QFileInfo::exists(dir.filePath("escaped.tex")));
    QVERIFY(QDir(dir.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty());
    create("chapter/one.tex");
    QCOMPARE(Window::extractZip(zip, dir.path(), folder, main), QString());
    QCOMPARE(main, folder + "/main.tex");
    QFile file(folder + "/chapter/one.tex");
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), "text");
    // A repository inside the archive is left out, under every name Windows reads as .git.
    for (const QString &name : {".git/config", "chapter/.GIT/config", ".git./config", "GIT~1/config", ".git"})
    {
        create(name);
        QCOMPARE(Window::extractZip(zip, dir.path(), folder, main), QString());
        QCOMPARE(QDir(folder).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot), QStringList{"main.tex"});
    }
    create(".gitignore");
    QCOMPARE(Window::extractZip(zip, dir.path(), folder, main), QString());
    QVERIFY(QFileInfo::exists(folder + "/.gitignore"));
}

void Tests::projectNavigation()
{
    QTemporaryDir dir;
    const QString main = dir.filePath("main.tex"), part = dir.filePath("part.tex");
    write(main, "\\documentclass{article}\n\\input{part}\n\\cref{other, eq:a} \\ref{eq:ab}\n");
    write(part, "\\section{Part}\r\n\\label{eq:a} \\label{other}\r\n% \\ref{eq:a}\r\n"
                "\\begin{verbatim}\r\n\\label{eq:a}\r\n\\end{verbatim}\r\n\\verb|\\ref{eq:a}|\r\n");
    write(dir.filePath("extra.bib"), "needle\n");
    Window window;
    QVERIFY(window.openSource(main));
    auto *root = window.currentEditor();
    root->moveCursor(QTextCursor::End);
    root->insertPlainText("Needle \\eqref{eq:a} \\autoref{eq:a}");
    const QString original = root->toPlainText();
    root->moveCursor(QTextCursor::Left);
    QCOMPARE(root->labelAtCursor(), "eq:a");
    window.searchProject("eq:a", true);
    QCOMPARE(window.m_results->topLevelItemCount(), 3);
    window.m_results->itemActivated(window.m_results->topLevelItem(0), 0);
    QCOMPARE(root->lineNumber(), 3);
    QCOMPARE(root->labelAtCursor(), "eq:a");
    window.refreshOutline();
    QCOMPARE(window.m_outline->topLevelItemCount(), 2);
    auto *section = window.m_outline->topLevelItem(1)->child(0);
    QVERIFY(section);
    QCOMPARE(section->text(0), "Part");
    QCOMPARE(section->childCount(), 2);
    window.m_outline->itemClicked(section, 0);
    auto *child = window.currentEditor();
    QCOMPARE(child->property("path").toString(), part);
    const QString before = child->toPlainText();
    QVERIFY(!window.renameLabel("eq:a", "other").isEmpty());
    QVERIFY(!window.renameLabel("eq:a", "bad,key").isEmpty());
    QCOMPARE(root->toPlainText(), original);
    QCOMPARE(window.renameLabel("eq:a", "eq:new"), QString());
    QCOMPARE(window.currentEditor(), child);
    QCOMPARE(root->toPlainText(), QString(original).replace("eq:a}", "eq:new}"));
    QCOMPARE(child->toPlainText(), QString(before).replace(before.indexOf("eq:a"), 4, "eq:new"));
    QFile disk(part);
    QVERIFY(disk.open(QIODevice::ReadOnly));
    QVERIFY(!disk.readAll().contains("eq:new"));
    child->undoText();
    root->undoText();
    QCOMPARE(root->toPlainText(), original);
    QCOMPARE(child->toPlainText(), before);
    window.openWorkspace(dir.path());
    window.searchProject("eq:a", false);
    window.searchProject("needle", false);
    QTRY_COMPARE(window.m_results->topLevelItemCount(), 2);
    root->moveCursor(QTextCursor::End);
    root->insertPlainText("\n\\input{missing}");
    QVERIFY(!window.renameLabel("eq:a", "eq:new").isEmpty());
    QCOMPARE(child->toPlainText(), before);
}

void Tests::rootFiles()
{
    QTemporaryDir dir;
    write(dir.filePath("root.tex"), "\\documentclass{article}");
    write(dir.filePath("chapter.tex"), "% !TeX root = root.tex\nchapter");
    QCOMPARE(BuildRunner::rootFile(dir.filePath("chapter.tex")), dir.filePath("root.tex"));
    write(dir.filePath("root.tex"), "% !TEX root = chapter.tex\n");
    QVERIFY(BuildRunner::rootFile(dir.filePath("chapter.tex")).isEmpty());

    // Without a magic comment, a non-document file resolves through whoever \input's it.
    QTemporaryDir project;
    QVERIFY(QDir(project.path()).mkdir("chapters"));
    write(project.filePath("main.tex"), "\\documentclass{article}\n% \\input{chapters/old}\n\\begin{document}\n\\include{chapters/intro}\n\\end{document}\n");
    write(project.filePath("chapters/intro.tex"), "Intro \\input{chapters/part.tex}\n");
    write(project.filePath("chapters/part.tex"), "Part\n");
    write(project.filePath("chapters/old.tex"), "Old\n");
    QCOMPARE(BuildRunner::rootFile(project.filePath("chapters/intro.tex")), project.filePath("main.tex"));
    QCOMPARE(BuildRunner::rootFile(project.filePath("chapters/part.tex")), project.filePath("main.tex"));
    QCOMPARE(BuildRunner::rootFile(project.filePath("chapters/old.tex")), project.filePath("chapters/old.tex"));
    QCOMPARE(BuildRunner::rootFile(project.filePath("main.tex")), project.filePath("main.tex"));
    QVERIFY(QDir(project.path()).mkpath("text/cau"));
    write(project.filePath("text/cau/week.tex"), "Week\n");
    write(project.filePath("main.tex"), "\\documentclass{article}\n\\begin{document}\n\\include{text/cau/week}\n\\end{document}\n");
    QCOMPARE(BuildRunner::rootFile(project.filePath("text/cau/week.tex")), project.filePath("main.tex"));
}

void Tests::editorCommentUndo()
{
    Editor editor;
    editor.setPlainText("alpha\nbeta\ngamma");
    editor.selectAll();
    editor.toggleComment();
    QCOMPARE(editor.toPlainText(), "% alpha\n% beta\n% gamma");
    editor.undo();
    QCOMPARE(editor.toPlainText(), "alpha\nbeta\ngamma");
    editor.goToLine(2, 2);
    QCOMPARE(editor.lineNumber(), 2);
    QCOMPARE(editor.textCursor().positionInBlock(), 2);
}

void Tests::completionAndSnippets()
{
    QCOMPARE(Editor::closingFor("\\begin{itemize}\n\\item {a"), "}");
    QCOMPARE(Editor::closingFor("\\begin{itemize}\n\\item a % {"), "\\end{itemize}");
    QCOMPARE(Editor::closingFor("\\begin{a}\\begin{b}\\end{b} \\{"), "\\end{a}");
    QVERIFY(Editor::closingFor("\\begin{a}x\\end{a}").isEmpty());
    {
        // An environment closed further on is stepped past; an open one is closed.
        Editor closing;
        closing.setPlainText("\\begin{a}\n\\begin{a}x\\end{a} % \\end{a}\n\n\\end{a}\n\\begin{b}");
        auto at = closing.textCursor();
        at.setPosition(10);
        closing.setTextCursor(at);
        const QString before = closing.toPlainText();
        closing.closeEnvironment();
        QCOMPARE(closing.toPlainText(), before);
        QCOMPARE(closing.textCursor().position(), int(before.indexOf("\n\\begin{b}")));
        at.movePosition(QTextCursor::End);
        closing.setTextCursor(at);
        closing.closeEnvironment();
        QCOMPARE(closing.toPlainText(), before + "\\end{b}");
    }

    Editor editor;
    editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor));
    editor.insertTemplate(QString("\\frac{%1}{%1}").arg(QChar(0x2022)));
    QCOMPARE(editor.toPlainText(), "\\frac{}{}");
    QCOMPARE(editor.textCursor().position(), 6);
    QTest::keyClicks(&editor, "a");
    QTest::keyClick(&editor, Qt::Key_Tab);
    QCOMPARE(editor.textCursor().position(), 9);
    QTest::keyClick(&editor, Qt::Key_Left, Qt::ControlModifier);
    QCOMPARE(editor.textCursor().position(), 7);
    QTest::keyClick(&editor, Qt::Key_Tab);
    QTest::keyClick(&editor, Qt::Key_Tab);
    QCOMPARE(editor.textCursor().position(), editor.toPlainText().size());
    QTest::keyClick(&editor, Qt::Key_Tab);
    QCOMPARE(editor.toPlainText(), "\\frac{a}{}  "); // past the last placeholder Tab pads to column 12

    auto *completer = editor.findChild<QCompleter *>();
    QVERIFY(completer);
    auto accept = [&] { QTest::keyClick(completer->popup(), Qt::Key_Return); };
    editor.setPlainText("  \\begin{itemi");
    editor.moveCursor(QTextCursor::End);
    QTest::keyClick(&editor, Qt::Key_Space, Qt::ControlModifier);
    QVERIFY(completer->popup()->isVisible());
    accept();
    QCOMPARE(editor.toPlainText(), "  \\begin{itemize}\n      \\item \n  \\end{itemize}");
    QCOMPARE(editor.textCursor().blockNumber(), 1);

    editor.setPlainText("\\newcommand{\\vect}[1]{#1}\n\\label{fig:one}\n\\ref{fi");
    editor.moveCursor(QTextCursor::End);
    QTest::keyClick(&editor, Qt::Key_Space, Qt::ControlModifier);
    QCOMPARE(completer->currentCompletion(), "fig:one");
    accept();
    QVERIFY(editor.toPlainText().endsWith("\\ref{fig:one"));
    QTest::keyClicks(&editor, "} \\vec");
    QCOMPARE(completer->completionCount(), 2);
    QTest::keyClicks(&editor, "t");
    QCOMPARE(completer->currentCompletion(), "\\vect{\u2022}");
    accept();
    QVERIFY(editor.toPlainText().endsWith("\\vect{}"));

    QTemporaryDir dir;
    write(dir.filePath("refs.bib"), "@article{knuth84,\n title={TeX}}\n@string{x = \"y\"}\n");
    editor.setProperty("path", dir.filePath("main.tex"));
    editor.setPlainText("\\cite{a, kn");
    editor.moveCursor(QTextCursor::End);
    QTest::keyClick(&editor, Qt::Key_Space, Qt::ControlModifier);
    QCOMPARE(completer->completionCount(), 1);
    QCOMPARE(completer->currentCompletion(), "knuth84");

    editor.setPlainText("\\documentclass{artic");
    editor.moveCursor(QTextCursor::End);
    QTest::keyClick(&editor, Qt::Key_Space, Qt::ControlModifier);
    QCOMPARE(completer->currentCompletion(), "article");
    editor.setPlainText("\\usepackage[utf8]{inputenc, amsmat");
    editor.moveCursor(QTextCursor::End);
    QTest::keyClick(&editor, Qt::Key_Space, Qt::ControlModifier);
    QCOMPARE(completer->currentCompletion(), "amsmath");
    accept();
    QCOMPARE(editor.toPlainText(), "\\usepackage[utf8]{inputenc, amsmath");

    Window window;
    window.show();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto *source = window.currentEditor();
    source->setFocus();
    QTest::keyClick(source, Qt::Key_B, Qt::ControlModifier);
    QTest::keyClicks(source, "x");
    QTest::keyClick(source, Qt::Key_Tab);
    QTest::keyClick(source, Qt::Key_M, Qt::ControlModifier | Qt::ShiftModifier);
    QCOMPARE(source->toPlainText(), "\\textbf{x}$$");
    source->setPlainText("\\begin{center}{");
    source->moveCursor(QTextCursor::End);
    QTest::keyClick(source, Qt::Key_Return, Qt::AltModifier);
    QTest::keyClick(source, Qt::Key_Return, Qt::AltModifier);
    QCOMPARE(source->toPlainText(), "\\begin{center}{}\\end{center}");
    // TeXstudio defaults, plus Ctrl+U for \underline; a selection is wrapped.
    source->setPlainText("word");
    source->selectAll();
    QTest::keyClick(source, Qt::Key_U, Qt::ControlModifier);
    QCOMPARE(source->toPlainText(), "\\underline{word}");
    QAction *quotes = nullptr;
    for (auto *action : window.actions()) if (action->shortcut() == QKeySequence("Ctrl+'")) quotes = action;
    QVERIFY(quotes);
    source->setPlainText("word");
    source->selectAll();
    quotes->trigger();
    QCOMPARE(source->toPlainText(), "`word'");
    quotes->trigger(); // twice: double quotes
    QCOMPARE(source->toPlainText(), "``word''");
    source->clear();
    quotes->trigger();
    quotes->trigger();
    QTest::keyClicks(source, "x");
    QCOMPARE(source->toPlainText(), "``x''");
    source->clear();
    QTest::keyClick(source, Qt::Key_E, Qt::ControlModifier | Qt::ShiftModifier);
    QTest::keyClicks(source, "a");
    QTest::keyClick(source, Qt::Key_Tab);
    QTest::keyClick(source, Qt::Key_F, Qt::AltModifier | Qt::ShiftModifier);
    QTest::keyClicks(source, "1");
    QTest::keyClick(source, Qt::Key_Tab);
    QTest::keyClicks(source, "2");
    QTest::keyClick(source, Qt::Key_Tab);
    QTest::keyClick(source, Qt::Key_Return, Qt::ControlModifier);
    QCOMPARE(source->toPlainText(), "\\emph{a}\\frac{1}{2}\\\\\n");
}

void Tests::completionIgnoresComments()
{
    Editor editor;
    const QString source = "% \\label{hidden}\n\\label{visible}\n\\% \\label{escapedPercent}\n"
                           "\\\\% \\label{afterLineBreakComment}\n% \\newcommand{\\hiddenmacro}{}\n"
                           "% \\newenvironment{hiddenenvironment}{}{}\n% \\usepackage{physics}\n";
    auto offered = [&](const QString &suffix)
    {
        editor.setPlainText(source + suffix);
        editor.moveCursor(QTextCursor::End);
        QTest::keyClick(&editor, Qt::Key_Space, Qt::ControlModifier);
        return static_cast<QStringListModel *>(editor.findChild<QCompleter *>()->model())->stringList();
    };
    const QStringList labels = offered("\\ref{");
    QVERIFY(labels.contains("visible") && labels.contains("escapedPercent"));
    QVERIFY(!labels.contains("hidden") && !labels.contains("afterLineBreakComment"));
    const QStringList commands = offered("\\");
    QVERIFY(!commands.contains("\\hiddenmacro"));
    QVERIFY(!commands.contains("\\dv{\u2022}{\u2022}"));
    QVERIFY(!offered("\\begin{").contains("hiddenenvironment"));
}

void Tests::bibliographyRefresh()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("refs.bib");
    write(path, "@article{oldKey, title={Old}}\n");
    Editor editor;
    editor.setProperty("path", dir.filePath("main.tex"));
    auto offered = [&]
    {
        editor.setPlainText("\\cite{");
        editor.moveCursor(QTextCursor::End);
        QTest::keyClick(&editor, Qt::Key_Space, Qt::ControlModifier);
        return static_cast<QStringListModel *>(editor.findChild<QCompleter *>()->model())->stringList();
    };
    QVERIFY(offered().contains("oldKey"));
    const QDateTime changed = QFileInfo(path).lastModified().addSecs(2);
    write(path, "@article{newKey, title={New}}\n");
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadWrite));
    QVERIFY(file.setFileTime(changed, QFileDevice::FileModificationTime));
    file.close();
    const QStringList keys = offered();
    QVERIFY(keys.contains("newKey") && !keys.contains("oldKey"));
    QVERIFY(QFile::remove(path));
    QVERIFY(offered().isEmpty());
}

// What the editor writes on its own while LaTeX is typed.
void Tests::typingAids()
{
    Editor editor;
    editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor));
    auto *completer = editor.findChild<QCompleter *>();
    const auto set = [&](const QString &text) // | is the cursor
    {
        QTest::keyClick(&editor, Qt::Key_Escape); // leaves the last snippet
        editor.setPlainText(QString(text).remove('|'));
        auto cursor = editor.textCursor();
        cursor.setPosition(int(text.indexOf('|')));
        editor.setTextCursor(cursor);
    };
    const auto now = [&] { return editor.toPlainText().insert(editor.textCursor().position(), '|'); };
    const auto type = [&](const QString &text) { QTest::keyClicks(&editor, text); completer->popup()->hide(); };
    const auto key = [&](Qt::Key k, Qt::KeyboardModifiers m = {}) { QTest::keyClick(&editor, k, m); };

    // Half-open intervals, and closing halves typed by hand although they are there.
    set("|"); type("Take $[0,1)$."); QCOMPARE(now(), "Take $[0,1)$.|");
    set("|"); type("$(0,1]$ and $f([a](b))$"); QCOMPARE(now(), "$(0,1]$ and $f([a](b))$|");
    set("|"); type("[a (b)] (c)"); QCOMPARE(now(), "[a (b)] (c)|");
    set("|"); type("$\\left(a+b\\right)$ x"); QCOMPARE(now(), "$\\left(a+b\\right)$ x|");
    set("|"); type("$\\left[0,1\\right)$ x"); QCOMPARE(now(), "$\\left[0,1\\right)$ x|");
    set("|"); type("\\(a\\) \\[b\\]c"); QCOMPARE(now(), "\\(a\\) \\[b\\]c|");
    set("|"); type("\\["); key(Qt::Key_Return); type("x"); key(Qt::Key_Return); type("\\]"); QCOMPARE(now(), "\\[\n    x\n\\]|");
    set("\\left(\\left(a|\\right)\\right)"); type("\\right)"); QCOMPARE(now(), "\\left(\\left(a\\right)|\\right)");
    // Tab after \left( does not take a leftover suggestion.
    set("|"); QTest::keyClicks(&editor, "$\\left("); key(Qt::Key_Tab); QVERIFY(!editor.toPlainText().contains("\\\\"));

    // Dollars.
    set("Let |"); type("$x$ and $$y$$.");
    QCOMPARE(now(), "Let $x$ and $$y$$.|");
    set("|"); type("$"); QCOMPARE(now(), "$|$"); key(Qt::Key_Backspace); QCOMPARE(now(), "|");
    set("$x$|$y$"); key(Qt::Key_Backspace); QCOMPARE(now(), "$x|$y$");
    set("|word"); type("$"); QCOMPARE(now(), "$|word");
    set("costs \\|"); type("$"); QCOMPARE(now(), "costs \\$|");
    set("% |"); type("$"); QCOMPARE(now(), "% $|");
    set("$a +\nb|"); type("$"); QCOMPARE(now(), "$a +\nb$|");
    set("\\begin{lstlisting}\n|\n\\end{lstlisting}"); type("$(\\("); QCOMPARE(editor.toPlainText().section('\n', 1, 1), "$(\\("); // as typed
    set("x|"); editor.selectAll(); type("$"); QCOMPARE(editor.toPlainText(), "$x$");
    set("said|"); editor.selectAll(); type("\""); QCOMPARE(editor.toPlainText(), "``said''");

    // Delimiters with a closing half, which Tab or typing it steps over.
    set("|"); type("\\(x\\) y"); QCOMPARE(now(), "\\(x\\) y|");
    set("|"); type("\\left(x"); QCOMPARE(now(), "\\left(x|\\right)"); key(Qt::Key_Tab); QCOMPARE(now(), "\\left(x\\right)|");
    set("|"); type("\\left\\{x"); QCOMPARE(now(), "\\left\\{x|\\right\\}");
    set("a \\\\|"); type("["); QCOMPARE(now(), "a \\\\[|]");
    set("|"); type("\\["); key(Qt::Key_Return); QCOMPARE(now(), "\\[\n    |\n\\]");
    set("  \\foo{|}"); key(Qt::Key_Return); QCOMPARE(now(), "  \\foo{\n      |\n  }");

    // A snippet inside a snippet comes back to the outer one.
    set("|"); editor.insertTemplate("\\frac{•}{•}"); editor.insertTemplate("\\sqrt{•}"); type("a");
    key(Qt::Key_Tab); QCOMPARE(now(), "\\frac{\\sqrt{a}|}{}"); key(Qt::Key_Tab); QCOMPARE(now(), "\\frac{\\sqrt{a}}{|}");
    set("|"); editor.insertTemplate("\\frac{•}{•}"); editor.insertTemplate("\\alpha"); key(Qt::Key_Tab); QCOMPARE(now(), "\\frac{\\alpha}{|}");

    set("|\n"); editor.insertTemplate("\\frac{•}{•}"); key(Qt::Key_Down); key(Qt::Key_Tab); QCOMPARE(now(), "\\frac{}{}\n    |");

    // Enter closes a new environment, once.
    set("  \\begin{enumerate}[a)]|"); key(Qt::Key_Return);
    QCOMPARE(now(), "  \\begin{enumerate}[a)]\n      \\item |\n  \\end{enumerate}");
    set("\\begin{quote}|\nx\n\\end{quote}"); key(Qt::Key_Return); QCOMPARE(now(), "\\begin{quote}\n    |\nx\n\\end{quote}");

    // Typed in full, the closing brace ends the suggestions: Enter used to accept one and write iitemize.
    set("|"); QTest::keyClicks(&editor, "\\begin{itemize"); QVERIFY(completer->popup()->isVisible());
    QTest::keyClicks(&editor, "}"); QVERIFY(!completer->popup()->isVisible());
    key(Qt::Key_Return); QCOMPARE(now(), "\\begin{itemize}\n    \\item |\n\\end{itemize}");

    // Suggestions keep out of the way of Shift, the arrows and Enter once a command is complete.
    set("\\hline|"); key(Qt::Key_Shift); key(Qt::Key_Left); QVERIFY(!completer->popup()->isVisible());
    set("|"); QTest::keyClicks(&editor, "\\hline"); QVERIFY(completer->popup()->isVisible());
    QTest::keyClick(completer->popup(), Qt::Key_Return); QCOMPARE(now(), "\\hline\n|");
    set("|"); QTest::keyClicks(&editor, "\\hlin"); QTest::keyClick(completer->popup(), Qt::Key_Return); QCOMPARE(now(), "\\hline|");

    // Rows and cells.
    set("\\begin{tabular}{l|r}\n\\end{tabular}"); // the bar of the column specification is the cursor mark here
    key(Qt::Key_End); key(Qt::Key_Return, Qt::ShiftModifier);
    QCOMPARE(now(), "\\begin{tabular}{lr}\n    | &  \\\\\n\\end{tabular}");
    type("a"); key(Qt::Key_Tab); type("b"); key(Qt::Key_Tab); type("c");
    QCOMPARE(now(), "\\begin{tabular}{lr}\n    a & b \\\\\n    c| &  \\\\\n\\end{tabular}");
    key(Qt::Key_Escape); key(Qt::Key_Backtab); QCOMPARE(editor.textCursor().selectedText(), "b");
    key(Qt::Key_Tab); QCOMPARE(editor.textCursor().selectedText(), "c");
    set("\\begin{align}\n    a &= b|\n\\end{align}"); key(Qt::Key_Return, Qt::ShiftModifier);
    QCOMPARE(now(), "\\begin{align}\n    a &= b \\\\\n    | & \n\\end{align}");
    set("\\begin{tabular}{ll}\n  a & b \\\\\n  \\hline|\n\\end{tabular}"); key(Qt::Key_Return, Qt::ShiftModifier);
    QCOMPARE(now(), "\\begin{tabular}{ll}\n  a & b \\\\\n  \\hline\n  | &  \\\\\n\\end{tabular}");
    set("A \\& B & C|"); key(Qt::Key_Tab); QCOMPARE(now(), "A \\& B & C  |"); // not in a table

    set("\\begin{tabular}{lll}\n  a & bbb & \\textbf{x & y} \\\\ % one\n    \\hline\n  dddd|&e&f\\\\[2pt]\n  \\multicolumn{3}{c}{all} \\\\\n\\end{tabular}");
    QVERIFY(editor.alignColumns());
    QCOMPARE(editor.toPlainText(), "\\begin{tabular}{lll}\n  a    & bbb & \\textbf{x & y} \\\\ % one\n    \\hline\n  dddd & e   & f              \\\\[2pt]\n  \\multicolumn{3}{c}{all} \\\\\n\\end{tabular}");
    const QString aligned = editor.toPlainText();
    QVERIFY(editor.alignColumns());
    QCOMPARE(editor.toPlainText(), aligned);
    set("no | table"); QVERIFY(!editor.alignColumns());

    // Copied cells.
    QCOMPARE(Editor::cellsOf("a\tb\r\n\"x\ty\"\t2\n"), (QList<QStringList>{{"a", "b"}, {"x\ty", "2"}}));
    QCOMPARE(Editor::cellsOf("a,\"b, \"\"c\"\"\"\n1,2"), (QList<QStringList>{{"a", "b, \"c\""}, {"1", "2"}}));
    QVERIFY(Editor::cellsOf("Dear all,\nthanks, really").isEmpty());
    set("|"); QVERIFY(editor.pasteAsLatex("R&D grew 5% to $3,\nsee a_b")); QCOMPARE(editor.toPlainText(), "R\\&D grew 5\\% to \\$3,\nsee a\\_b");
    // The list goes away with the closing brace, so Enter is Enter.
    set("|"); QTest::keyClicks(&editor, "\\begin{align}"); QVERIFY(!completer->popup()->isVisible()); key(Qt::Key_Return);
    QCOMPARE(now(), "\\begin{align}\n    |\n\\end{align}");
    set("\\begin{tabular|"); key(Qt::Key_Space, Qt::ControlModifier); QCOMPARE(completer->currentCompletion(), "tabular{\u2022}");
    QVERIFY(Editor::cellsOf("one line of text").isEmpty());
    set("|"); QVERIFY(editor.insertCells(Editor::cellsOf("Item\tCost\nR&D\t5\n50%\t12.5")));
    QCOMPARE(editor.toPlainText(), "\\begin{tabular}{lr}\n    \\hline\n    Item & Cost \\\\\n    \\hline\n    R\\&D & 5    \\\\\n    50\\% & 12.5 \\\\\n    \\hline\n\\end{tabular}");
    set("\\usepackage{array, booktabs}\n|"); editor.insertTable(2, 2, true);
    QVERIFY(editor.toPlainText().contains("\\toprule\n         &  \\\\\n        \\midrule"));
    QCOMPARE(editor.textCursor().block().text().trimmed(), "\\caption{}");

    // Environments.
    set("\\begin{align}\n  \\begin{aligned}\n  x\n  \\end{aligned}\n  |y\n\\end{align}");
    QCOMPARE(editor.environmentName(), "align"); QVERIFY(editor.renameEnvironment("gather*"));
    QCOMPARE(now(), "\\begin{gather*}\n  \\begin{aligned}\n  x\n  \\end{aligned}\n  |y\n\\end{gather*}");
    set("  one\n  two|"); editor.selectAll(); editor.wrapInEnvironment("itemize");
    QCOMPARE(editor.toPlainText(), "  \\begin{itemize}\n      \\item one\n      \\item two\n  \\end{itemize}");
    editor.undoText(); QCOMPARE(editor.toPlainText(), "  one\n  two");

    // Whole lines.
    set("a\nb|b\nc"); editor.moveLines(-1); QCOMPARE(now(), "b|b\na\nc"); editor.moveLines(-1); QCOMPARE(now(), "b|b\na\nc");
    editor.moveLines(1); editor.moveLines(1); QCOMPARE(now(), "a\nc\nb|b"); editor.undoText(); QCOMPARE(editor.toPlainText(), "a\nbb\nc");
    set("a\nb|b"); editor.duplicateLines(); QCOMPARE(now(), "a\nbb\nb|b");
    set("a\nb|b\nc"); editor.deleteLines(); QCOMPARE(now(), "a\n|c"); editor.deleteLines(); QCOMPARE(now(), "a|"); editor.deleteLines(); QCOMPARE(now(), "|");
}

// Commands, environments and included files answer Go to definition; other projects stay out of the suggestions.
void Tests::projectWords()
{
    QTemporaryDir dir;
    QVERIFY(QDir(dir.path()).mkpath("a") && QDir(dir.path()).mkpath("b"));
    write(dir.filePath("a/main.tex"), "\\documentclass{article}\n% \\newcommand{\\norm}{no}\n\\newcommand{\\norm}[1]{|#1|}\n\\newtheorem{claim}{Claim}\n\\input{part}\n");
    write(dir.filePath("a/part.tex"), "% !TeX root = main.tex\n$\\norm{x}$ \\label{one}\n\\begin{claim}\\end{claim}\n\\ref{");
    write(dir.filePath("b/main.tex"), "\\documentclass{article}\n\\label{other}\n");
    Window window;
    window.show();
    QVERIFY(window.openSource(dir.filePath("b/main.tex")));
    QVERIFY(window.openSource(dir.filePath("a/part.tex")));
    auto *editor = window.currentEditor();
    const auto at = [&](int line, int column)
    {
        auto cursor = editor->textCursor();
        cursor.setPosition(editor->document()->findBlockByNumber(line).position() + column);
        editor->setTextCursor(cursor);
        QString path;
        int found = 0;
        return editor->definitionAt(path, found) ? QFileInfo(path).fileName() + ':' + QString::number(found) : QString();
    };
    QCOMPARE(at(1, 3), "main.tex:3");
    QCOMPARE(at(2, 9), "main.tex:4");
    editor->moveCursor(QTextCursor::End);
    QTest::keyClick(editor, Qt::Key_Space, Qt::ControlModifier);
    auto *completer = editor->findChild<QCompleter *>();
    QCOMPARE(completer->completionCount(), 1);
    QCOMPARE(completer->currentCompletion(), "one");
    completer->popup()->hide();
    // Works listed in the document itself, not only in a .bib file.
    editor->insertPlainText("}\n\\bibitem[D]{deaton}\n% \\bibitem{no}\n\\cite{");
    QTest::keyClick(editor, Qt::Key_Space, Qt::ControlModifier);
    QCOMPARE(completer->completionCount(), 1);
    QCOMPARE(completer->currentCompletion(), "deaton");
    completer->popup()->hide();
    // A comma after an accepted key belongs to the sentence; inside the braces it goes on with the next key.
    editor->insertPlainText("dea}");
    editor->moveCursor(QTextCursor::PreviousCharacter);
    QTest::keyClick(editor, Qt::Key_Space, Qt::ControlModifier);
    QTest::keyClick(completer->popup(), Qt::Key_Return);
    QTest::keyClicks(editor, ",");
    QVERIFY2(editor->toPlainText().endsWith("\\cite{deaton},"), qPrintable(editor->toPlainText()));
    completer->popup()->hide();
    editor->moveCursor(QTextCursor::End);
    // Prose with a percent sign loses its end in the PDF: say so. LaTeX is left alone.
    QSignalSpy notice(editor, &Editor::notice);
    const auto paste = [&](const QString &text) { QApplication::clipboard()->setText(text); editor->paste(); return notice.takeFirst().value(0).toString(); };
    QVERIFY(paste("Food took 35% of income").contains("Ctrl+Shift+V"));
    for (const QString &text : {"a 35\\% share", "x = 3 % note \\foo", "35%"})
    {
        QApplication::clipboard()->setText(text);
        editor->paste();
        QVERIFY2(notice.isEmpty(), qPrintable(text));
    }
    QVERIFY(window.openSource(dir.filePath("a/main.tex")));
    editor = window.currentEditor();
    QCOMPARE(at(4, 9), "part.tex:1");
    QCOMPARE(at(0, 3), "");
    // A document from outside the open folder is searched with its own project, and the place is named.
    window.openWorkspace(dir.filePath("b"));
    window.searchProject("newtheorem", false);
    QTRY_COMPARE(window.m_results->headerItem()->text(0), "1 match for “newtheorem” in “a”");
    emit window.m_results->itemClicked(window.m_results->topLevelItem(0), 0);
    QCOMPARE(window.currentEditor()->textCursor().selectedText(), "newtheorem");
    QVERIFY(window.openSource(dir.filePath("b/main.tex")));
    window.searchProject("other", false);
    QTRY_COMPARE(window.m_results->headerItem()->text(0), "1 match for “other” in “b”");
    // Tab goes from Find to Replace.
    window.m_replaceToggle->setChecked(true);
    window.m_findBar->show();
    window.activateWindow();
    window.m_find->setFocus();
    QCoreApplication::processEvents();
    QTest::keyClick(window.m_find, Qt::Key_Tab);
    QCOMPARE(QApplication::focusWidget(), window.m_replace);
}

// Tab, Shift+Tab and Shift+Enter in lists, and one undo step for everything the editor writes.
// One line per key and place: the text before with | as the cursor, the keys, the text after.
void Tests::editorKeys()
{
    Editor editor;
    editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor));
    auto *completer = editor.findChild<QCompleter *>();
    const auto now = [&] { return editor.toPlainText().insert(editor.textCursor().position(), '|'); };
    const auto set = [&](QString text, bool typst = false)
    {
        editor.document()->setProperty("typst", typst);
        const int at = int(text.indexOf('|'));
        editor.setPlainText(text.remove(at, 1));
        auto cursor = editor.textCursor();
        cursor.setPosition(at);
        editor.setTextCursor(cursor);
    };
    // ⏎ Enter, ⇧ Shift+Enter, → Tab, ← Shift+Tab, ⌫ Backspace, ↶ undo, ↷ redo, ␣ Ctrl+Space, ⎋ Escape
    const auto press = [&](const QString &keys)
    {
        for (QChar c : keys)
        {
            QWidget *target = completer->popup()->isVisible() ? static_cast<QWidget *>(completer->popup()) : &editor;
            switch (c.unicode())
            {
            case u'⏎': QTest::keyClick(target, Qt::Key_Return); break;
            case u'⇧': QTest::keyClick(target, Qt::Key_Return, Qt::ShiftModifier); break;
            case u'→': QTest::keyClick(target, Qt::Key_Tab); break;
            case u'←': QTest::keyClick(target, Qt::Key_Backtab, Qt::ShiftModifier); break;
            case u'⌫': QTest::keyClick(target, Qt::Key_Backspace); break;
            case u'↶': QTest::keyClick(target, Qt::Key_Z, Qt::ControlModifier); break;
            case u'↷': QTest::keyClick(target, Qt::Key_Y, Qt::ControlModifier); break;
            case u'␣': QTest::keyClick(target, Qt::Key_Space, Qt::ControlModifier); break;
            case u'⎋': QTest::keyClick(target, Qt::Key_Escape); break;
            default: QTest::sendKeyEvent(QTest::Click, target, Qt::Key_unknown, QString(c), Qt::NoModifier);
            }
        }
    };
    struct Case { const char *from; const char *keys; const char *to; };
    const Case latex[] = {
        // Tables: a cell reached with Tab is selected; Shift+Enter keeps it and starts a row.
        {"\\begin{tabular}{lll}\n  |A & B & C \\\\\n\\end{tabular}", "→⇧", "\\begin{tabular}{lll}\n  A & B & C \\\\\n  | &  &  \\\\\n\\end{tabular}"},
        {"\\begin{align}\n  x &= 1|\n\\end{align}", "⇧a→= 2", "\\begin{align}\n  x &= 1 \\\\\n  a & = 2|\n\\end{align}"},
        {"\\begin{tabular}{l S[table-format=2.2] *{2}{c}}|\n\\end{tabular}", "⇧", "\\begin{tabular}{l S[table-format=2.2] *{2}{c}}\n    | &  &  &  \\\\\n\\end{tabular}"},
        {"\\begin{longtable}{ll}\n  A & B| \\\\\n  \\endhead\n  c & d \\\\\n\\end{longtable}", "→x", "\\begin{longtable}{ll}\n  A & B \\\\\n  \\endhead\n  x| & d \\\\\n\\end{longtable}"},
        {"\\begin{tabular}{ll}\n  a & b \\\\|\n\\end{tabular}", "←x", "\\begin{tabular}{ll}\n  a & x| \\\\\n\\end{tabular}"},
        {"\\begin{gather}\n  x|\n\\end{gather}", "⇧", "\\begin{gather}\n  x \\\\\n  |\n\\end{gather}"},
        // Lists.
        {"\\begin{description}\n  \\item[A] b|\n\\end{description}", "⏎⏎", "\\begin{description}\n  \\item[A] b\n\\end{description}\n|"},
        {"\\begin{description}\n  \\item[A|]\n\\end{description}", "⇧", "\\begin{description}\n  \\item[A]\n  |\n\\end{description}"},
        {"\\begin{itemize}\n  \\item a\n  second line|\n\\end{itemize}", "⏎", "\\begin{itemize}\n  \\item a\n  second line\n  \\item |\n\\end{itemize}"},
        {"\\begin{itemize}\n  \\item a\n  \\item b|\n\\end{document}", "→", "\\begin{itemize}\n  \\item a\n  \\begin{itemize}\n    \\item b|\n  \\end{itemize}\n\\end{document}"},
        {"\\begin{itemize}\n    \\item a\n    \\begin{itemize}\n        \\setlength{\\itemsep}{0pt}\n        \\item b|\n    \\end{itemize}\n\\end{itemize}", "←", "\\begin{itemize}\n    \\item a\n        \\setlength{\\itemsep}{0pt}\n    \\item b|\n\\end{itemize}"},
        {"\\begin{tasks}(2)|", "⏎", "\\begin{tasks}(2)\n    \\task |\n\\end{tasks}"},
        // Marks: Shift+Tab goes back, a closing brace typed by hand does not lose the next mark.
        {"|", "\\fra⏎a→b←", "\\frac{a|}{b}"},
        {"|", "\\fra⏎\\sqr⏎x}→", "\\frac{\\sqrt{x}}{|}"},
        {"|", "\\fra⏎\\left(x\\right)→", "\\frac{\\left(x\\right)}{|}"},
        // Suggestions stay out of the way.
        {"\\begin{tabular}{ll}\n  a & \\frac| \\\\\n\\end{tabular}", "␣⇧", "\\begin{tabular}{ll}\n  a & \\frac \\\\\n  | &  \\\\\n\\end{tabular}"},
        {"Hello |", "\\sect↶⏎", "Hello \n|"},
        {"% TODO |", "\\fra⏎", "% TODO \\fra\n|"},
        {"\\begin{verbatim}\n|\n\\end{verbatim}", "{\\fra⏎", "\\begin{verbatim}\n{\\fra\n|\n\\end{verbatim}"},
        {"|", "\\alph⏎⏎", "\\alpha\n|"},
        {"\\label{eq:a}\n\\ref{eq|old}", "␣⏎", "\\label{eq:a}\n\\ref{eq:a}|"},
        {"\\begin{ite|}\n  \\item a\n\\end{itemize}", "␣⏎", "\\begin{itemize}|\n  \\item a\n\\end{itemize}"},
        // Undo and redo: one step per command, the cursor where it was.
        {"\\begin{itemize}\n  \\item a\n  \\item b|\n\\end{itemize}", "→↶", "\\begin{itemize}\n  \\item a\n  \\item b|\n\\end{itemize}"},
        {"\\begin{itemize}\n  \\item a\n  \\item b|\n\\end{itemize}", "→↶↷", "\\begin{itemize}\n  \\item a\n  \\begin{itemize}\n    \\item b|\n  \\end{itemize}\n\\end{itemize}"},
        {"|", "\\(x\\)↶", "\\(x\\|\\)"},
        // Halves written ahead go together.
        {"|", "\\[⌫", "|"},
        {"|", "\\left\\{⌫", "|"},
        {"|", "$$[0,1)$$", "$$[0,1)$$|"},
        {"|", "\\[⏎x⏎\\]", "\\[\n    x\n\\]|"},
    };
    for (const Case &c : latex)
    {
        set(c.from);
        press(c.keys);
        QVERIFY2(now() == QString::fromUtf8(c.to), qPrintable(QString("%1  +  %2  gave\n%3").arg(QString::fromUtf8(c.from), QString::fromUtf8(c.keys), now())));
        press("⎋");
    }
    const Case typst[] = {
        {"- a|", "⏎b", "- a\n- b|"},
        {"1. a|", "⏎", "1. a\n2. |"},
        {"- a\n- |", "⏎", "- a\n|"},
        {"+ a|", "⇧b", "+ a\n  b|"},
        {"$\n  x = 1\n|", "$", "$\n  x = 1\n$|"},
        {"|", "$50%$", "$50%$|"},
        {"// see |", "#le⏎", "// see #le\n|"},
        {"\\begin{itemize}\n  \\item a|", "⇧", "\\begin{itemize}\n  \\item a\n  |"},
    };
    for (const Case &c : typst)
    {
        set(c.from, true);
        press(c.keys);
        QVERIFY2(now() == QString::fromUtf8(c.to), qPrintable(QString("Typst: %1  +  %2  gave\n%3").arg(QString::fromUtf8(c.from), QString::fromUtf8(c.keys), now())));
        press("⎋");
    }
    QCOMPARE(Editor::spellingText("50% of #let it // no\nword", true).simplified(), "50% of it word");

    set("\\begin{tabular}{ll}\n  a & b|\n\\end{tabular}");
    QTest::keyClick(&editor, Qt::Key_Tab, Qt::ShiftModifier); // not turned into Backtab by the system
    QCOMPARE(editor.textCursor().selectedText(), "a");

    // An input method that commits while suggestions are open closes them, so Enter does not replace its text.
    set("|");
    press("\\sect");
    QVERIFY(completer->popup()->isVisible());
    QInputMethodEvent commit;
    commit.setCommitString("tiếng");
    QCoreApplication::sendEvent(&editor, &commit);
    QVERIFY(!completer->popup()->isVisible());
    press("⏎");
    QCOMPARE(now(), "\\secttiếng\n|");

    // Copied cells: rows inside a table, a quote that is only an inch sign, wide characters.
    set("\\begin{tabular}{ll}\n  a & b \\\\|\n\\end{tabular}");
    QVERIFY(editor.insertCells({{"c", "d"}}));
    QCOMPARE(now(), "\\begin{tabular}{ll}\n  a & b \\\\\n  c & d \\\\|\n\\end{tabular}");
    QCOMPARE(Editor::cellsOf("TV\t\"27 inch\nPC\t10"), (QList<QStringList>{{"TV", "\"27 inch"}, {"PC", "10"}}));
    set("\\begin{tabular}{ll}\n  tie\u0302\u0301ng & x \\\\\n  abcdefg| & y \\\\\n\\end{tabular}");
    QVERIFY(editor.alignColumns());
    QCOMPARE(editor.document()->findBlockByNumber(1).text(), "  tie\u0302\u0301ng   & x \\\\");
}

// What changes the layout must not lose the place, and folds must not hide an edit.
void Tests::editorPlace()
{
    Editor editor;
    editor.resize(700, 500);
    editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor));
    QString text;
    for (int i = 0; i < 300; ++i) text += QString("Paragraph %1 is long enough to take more than one line when the text is wrapped in this narrow window.\n").arg(i);
    editor.setPlainText(text);
    editor.goToLine(200);
    QCoreApplication::processEvents();
    const auto visible = [&] { return editor.viewport()->rect().contains(editor.cursorRect()) && editor.lineNumber() == 200; };
    QVERIFY(visible());
    editor.setWordWrap(!editor.wordWrap()); QCoreApplication::processEvents(); QVERIFY(visible());
    editor.setWordWrap(!editor.wordWrap()); QCoreApplication::processEvents(); QVERIFY(visible());
    editor.resize(420, 300); QCoreApplication::processEvents(); QVERIFY(visible());
    QFont font = editor.font(); font.setPointSizeF(font.pointSizeF() + 6);
    editor.setEditorFont(font); QCoreApplication::processEvents(); QVERIFY(visible());
    editor.hide(); editor.resize(700, 400); editor.show(); QCoreApplication::processEvents(); QVERIFY(visible());
    QVERIFY(editor.replaceAll("Paragraph", "A much longer beginning of the paragraph", {}) == 300); QCoreApplication::processEvents(); QVERIFY(visible());
    editor.undoText(); QCoreApplication::processEvents(); QVERIFY(visible());
    // A wheel still rolling does not fight a key.
    QWheelEvent wheel(QPointF(50, 50), editor.viewport()->mapToGlobal(QPointF(50, 50)), {}, {0, 240}, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(editor.viewport(), &wheel);
    QTest::keyClick(&editor, Qt::Key_Home, Qt::ControlModifier);
    QTest::qWait(200);
    QCOMPARE(editor.verticalScrollBar()->value(), 0);

    editor.setPlainText("\\section{One}\nbody\nlast\n\\section{Two}\nend");
    editor.goToLine(1);
    editor.toggleFold(0);
    editor.moveCursor(QTextCursor::EndOfBlock);
    QTest::keyClick(&editor, Qt::Key_Delete);
    QVERIFY(!editor.isFolded(0)); // the joined line is in sight
    editor.undoText();
    editor.goToLine(1);
    editor.toggleFold(0);
    editor.toggleComment();
    QVERIFY(!editor.isFolded(0));
    editor.setPlainText("  % one\n\n  % two");
    editor.selectAll();
    editor.toggleComment();
    QCOMPARE(editor.toPlainText(), "  one\n\n  two");
}

void Tests::listsAndUndo()
{
    Editor editor;
    editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor));
    auto *completer = editor.findChild<QCompleter *>();
    const auto now = [&] { return editor.toPlainText().insert(editor.textCursor().position(), '|'); };
    // Every action runs three times: at the end of a long text, wrapped and not, where the view must stay, and on its own.
    const bool wrap = editor.lineWrapMode() != QTextEdit::NoWrap;
    QString above, filler;
    for (int i = 0; i < 80; ++i) filler += QString("Paragraph %1 is long enough to take more than one line when the text is wrapped.\n").arg(i);
    const auto start = [&](int pass) { above = pass ? filler : QString(); editor.setWordWrap(pass ? pass == 1 : wrap); };
    // Runs an action from a text with | as the cursor, then undoes and redoes it.
    const auto check = [&](const char *name, const QString &from, const QString &to, auto action, int steps = 1)
    {
        QTest::keyClick(&editor, Qt::Key_Escape);
        completer->popup()->hide();
        editor.setPlainText(above + QString(from).remove('|'));
        auto cursor = editor.textCursor();
        cursor.setPosition(int(above.size() + from.indexOf('|')));
        const int other = int(above.size() + from.lastIndexOf('|')) - 1; // a second | is the other end of a selection
        if (from.count('|') == 2) cursor.setPosition(other, QTextCursor::KeepAnchor);
        editor.setTextCursor(cursor);
        QCoreApplication::processEvents(); // the whole text gets its layout
        editor.ensureCursorVisible();
        const auto body = [&] { return editor.toPlainText().mid(above.size()); };
        const int top = editor.verticalScrollBar()->value();
        const auto moved = [&]
        {
            const bool shown = editor.viewport()->rect().intersects(editor.cursorRect());
            return !shown || std::abs(editor.verticalScrollBar()->value() - top) > editor.viewport()->height();
        };
        action();
        completer->popup()->hide();
        QCoreApplication::processEvents(); // the wrap indents settle
        completer->popup()->hide();
        const QString done = to.contains('|') ? now().mid(above.size()) : body();
        if (done != to) return QString("%1: gave\n%2\nnot\n%3").arg(name, done, to);
        if (moved()) return QString("%1: the view jumped from %2 to %3").arg(name).arg(top).arg(editor.verticalScrollBar()->value());
        const QString text = body(), before = QString(from).remove('|');
        for (int round = 0; round < 2 && steps; ++round)
        {
            for (int i = 0; i < steps; ++i) editor.undoText();
            QCoreApplication::processEvents();
            if (body() != before) return QString("%1: undo %2 gave\n%3").arg(name).arg(round).arg(body());
            if (moved()) return QString("%1: the view jumped on undo from %2 to %3").arg(name).arg(top).arg(editor.verticalScrollBar()->value());
            const int at = editor.textCursor().blockNumber() - int(above.count('\n')), was = int(before.left(from.indexOf('|')).count('\n'));
            if (std::abs(at - was) > int(before.count('\n', Qt::CaseSensitive)) / 2 + 1) return QString("%1: undo left the cursor on line %2").arg(name).arg(at);
            for (int i = 0; i < steps; ++i) editor.redoText();
            QCoreApplication::processEvents();
            if (body() != text) return QString("%1: redo %2 gave\n%3").arg(name).arg(round).arg(body());
            if (moved()) return QString("%1: the view jumped on redo from %2 to %3").arg(name).arg(top).arg(editor.verticalScrollBar()->value());
        }
        return QString();
    };
    QStringList wrong;
#define ROUND(...) for (int pass : {2, 1, 0}) if (const QString fault = (start(pass), check(__VA_ARGS__)); !fault.isEmpty()) wrong << fault
    const auto key = [&](Qt::Key k, Qt::KeyboardModifiers m = {}) { return [&editor, k, m] { QTest::keyClick(&editor, k, m); }; };
    const auto type = [&](const QString &text) { return [&editor, text] { QTest::keyClicks(&editor, text); }; };
    const auto tab = key(Qt::Key_Tab), back = key(Qt::Key_Backtab), next = key(Qt::Key_Return, Qt::ShiftModifier), enter = key(Qt::Key_Return);

    const QString nested = "\\begin{itemize}\n  \\item one\n  \\begin{itemize}\n    \\item tw|o\n  \\end{itemize}\n\\end{itemize}";
    const QString flat = "\\begin{itemize}\n  \\item one\n  \\item tw|o\n\\end{itemize}";
    ROUND("nest", flat, nested, tab);
    ROUND("unnest", nested, flat, back);
    ROUND("the first item cannot go in", "\\begin{itemize}\n  \\item |\n\\end{itemize}", "\\begin{itemize}\n  \\item |\n\\end{itemize}", tab, 0);
    ROUND("nest joins the list above",
        "\\begin{itemize}\n  \\item a\n    \\begin{itemize}\n      \\item b\n    \\end{itemize}\n  \\item c|\n    more\n  \\item d\n\\end{itemize}",
        "\\begin{itemize}\n  \\item a\n    \\begin{itemize}\n      \\item b\n      \\item c|\n        more\n    \\end{itemize}\n  \\item d\n\\end{itemize}", tab);
    ROUND("unnest from the middle",
        "\\begin{itemize}\n  \\item a\n    \\begin{enumerate}[i.]\n      \\item b\n      \\item |c\n      \\item d\n    \\end{enumerate}\n\\end{itemize}",
        "\\begin{itemize}\n  \\item a\n    \\begin{enumerate}[i.]\n      \\item b\n    \\end{enumerate}\n  \\item |c\n  \\begin{enumerate}[i.]\n    \\item d\n  \\end{enumerate}\n\\end{itemize}", back);
    ROUND("empty item leaves the inner list",
        "\\begin{itemize}\n  \\item a\n    \\begin{itemize}\n      \\item b\n      \\item |\n    \\end{itemize}\n\\end{itemize}",
        "\\begin{itemize}\n  \\item a\n    \\begin{itemize}\n      \\item b\n    \\end{itemize}\n  \\item |\n\\end{itemize}", enter);
    ROUND("empty item leaves the list", "  \\begin{itemize}\n    \\item a\n    \\item |\n  \\end{itemize}\nx", "  \\begin{itemize}\n    \\item a\n  \\end{itemize}\n  |\nx", enter);
    ROUND("next item", "\\begin{itemize}\n  \\item a|\n\\end{itemize}", "\\begin{itemize}\n  \\item a\n  \\item |\n\\end{itemize}", enter);
    ROUND("line in an item", "\\begin{itemize}\n  \\item a|\n\\end{itemize}", "\\begin{itemize}\n  \\item a\n  |\n\\end{itemize}", next);
    ROUND("next item after a second line", "\\begin{itemize}\n  \\item a\n  b|\n\\end{itemize}", "\\begin{itemize}\n  \\item a\n  b\n  \\item |\n\\end{itemize}", enter);
    ROUND("break an item", "\\begin{itemize}\n  \\item a|b\n\\end{itemize}", "\\begin{itemize}\n  \\item a\n  |b\n\\end{itemize}", next);
    ROUND("two items from one", "\\begin{itemize}\n  \\item a|b\n\\end{itemize}", "\\begin{itemize}\n  \\item a\n  \\item |b\n\\end{itemize}", enter);
    ROUND("Enter leaves the list", "\\begin{itemize}\n  \\item a\n  \\item |\n\\end{itemize}", "\\begin{itemize}\n  \\item a\n\\end{itemize}\n|", enter);
    ROUND("next labelled item", "\\begin{description}\n  \\item[a] b|\n\\end{description}", "\\begin{description}\n  \\item[a] b\n  \\item[|] \n\\end{description}", enter);
    // Tab in the other environments: spaces up to the next column, whole selected lines, cells.
    ROUND("text in a centre", "\\begin{center}\n|x\n\\end{center}", "\\begin{center}\n    |x\n\\end{center}", tab);
    ROUND("selected items", "\\begin{itemize}\n|\\item a\n\\item b|\n\\end{itemize}", "\\begin{itemize}\n    \\item a\n    \\item b\n\\end{itemize}", tab);
    ROUND("raw text", "\\begin{verbatim}\n\\item a\n|\\item b\n\\end{verbatim}", "\\begin{verbatim}\n\\item a\n    |\\item b\n\\end{verbatim}", tab);

    ROUND("new row", "\\begin{tabular}{ll}\n  a & b|\n\\end{tabular}", "\\begin{tabular}{ll}\n  a & b \\\\\n  | &  \\\\\n\\end{tabular}", next);
    ROUND("row by Tab", "\\begin{tabular}{ll}\n  a & b| \\\\\n\\end{tabular}", "\\begin{tabular}{ll}\n  a & b \\\\\n  | &  \\\\\n\\end{tabular}", tab);
    ROUND("align columns", "\\begin{tabular}{ll}\n  a|&b\\\\\n  ccc&d\\\\\n  e&f\\\\\n\\end{tabular}", "\\begin{tabular}{ll}\n  a   & b \\\\\n  ccc & d \\\\\n  e   & f \\\\\n\\end{tabular}", [&] { editor.alignColumns(); });
    ROUND("cells", "x|", "x\\begin{tabular}{ll}\n    \\hline\n    a & b \\\\\n    \\hline\n\\end{tabular}", [&] { editor.insertCells(Editor::cellsOf("a\tb")); });
    ROUND("table", "|", "\\begin{tabular}{l}\n    \\hline\n    | \\\\\n    \\hline\n     \\\\\n    \\hline\n\\end{tabular}", [&] { editor.insertTable(2, 1, false); });
    ROUND("rename", "\\begin{a}\n|\n\\end{a}", "\\begin{bb}\n|\n\\end{bb}", [&] { editor.renameEnvironment("bb"); });
    ROUND("wrap", "|a\nb|", "\\begin{quote}\n    a\n    b\n\\end{quote}", [&] { editor.wrapInEnvironment("quote"); });
    ROUND("move up", "a\nb\nc|", "a\nc|\nb", [&] { editor.moveLines(-1); });
    ROUND("move down at the end", "a\nb\nc|", "a\nb\nc|", [&] { editor.moveLines(1); }, 0);
    ROUND("move two down", "|a\nb|\nc", "c\na\nb", [&] { editor.moveLines(1); });
    ROUND("duplicate", "a|\nb", "a\na|\nb", [&] { editor.duplicateLines(); });
    ROUND("delete", "a\nb|\nc", "a\n|c", [&] { editor.deleteLines(); });
    ROUND("comment", "|a\nb|", "% a\n% b", [&] { editor.toggleComment(); });
    ROUND("indent", "|a\nb|", "    a\n    b", tab);
    ROUND("outdent", "|    a\n    b|", "a\nb", back);
    ROUND("enter", "  a|", "  a\n  |", key(Qt::Key_Return));
    ROUND("enter closes", "\\begin{itemize}|", "\\begin{itemize}\n    \\item |\n\\end{itemize}", key(Qt::Key_Return));
    ROUND("enter in braces", "\\a{|}", "\\a{\n    |\n}", key(Qt::Key_Return));
    ROUND("close environment", "\\begin{a}\n|", "\\begin{a}\n\\end{a}|", [&] { editor.closeEnvironment(); });
    ROUND("dollars", "a |", "a $|$", type("$"));
    ROUND("dollars around", "|a b|", "$a b$|", type("$"));
    ROUND("quotes around", "|a b|", "``a b''|", type("\""));
    ROUND("brackets around", "|a b|", "(a b)|", type("("));
    ROUND("\\left", "\\left|", "\\left(|\\right)", type("("));
    ROUND("delete a pair", "a $|$", "a |", key(Qt::Key_Backspace));
    ROUND("bold", "|a b|", "\\textbf{a b}|", [&] { editor.insertTemplate("\\textbf{•}"); });
    ROUND("replace all", "|a a", "b b", [&] { editor.replaceAll("a", "b"); });
    ROUND("completion", "\\begin{itemi|", "\\begin{itemize}\n    \\item |\n\\end{itemize}", [&]
    {
        QTest::keyClick(&editor, Qt::Key_Space, Qt::ControlModifier);
        QTest::keyClick(completer->popup(), Qt::Key_Return);
    });
    // \\end typed by hand over the one Enter wrote.
    ROUND("second end", "\\begin{abstract}\n    x\n|\n\\end{abstract}\ny", "\\begin{abstract}\n    x\n\\end{abstract}|\ny", type("\\end{abstract}"), 0);
    ROUND("end of the inner list", "\\begin{a}\n\\begin{a}\n|\n\\end{a}", "\\begin{a}\n\\begin{a}\n\\end{a}|\n\\end{a}", type("\\end{a}"), 0);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong.join("\n\n")));
    // Typed text comes back word by word or whole, but always to the same text.
    ROUND("several", "|", "\\begin{itemize}\n    \\item a\n    \\item b|\n\\end{itemize}", [&]
    {
        type("\\begin{itemize}")(); completer->popup()->hide(); enter(); type("a")(); enter(); type("b")();
    }, 0);
    while (editor.document()->isUndoAvailable()) editor.undoText();
    QCOMPARE(editor.toPlainText(), "");
    while (editor.document()->isRedoAvailable()) editor.redoText();
    QCOMPARE(editor.toPlainText(), "\\begin{itemize}\n    \\item a\n    \\item b\n\\end{itemize}");
    // After undoing a snippet Tab is Tab again.
    ROUND("undone snippet", "|", "\\frac{|}{}", [&] { editor.insertTemplate("\\frac{•}{•}"); });
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong.join("\n\n")));
    editor.undoText(); tab();
    QCOMPARE(now(), "    |");
#undef ROUND
}

void Tests::picturesAndFileNames()
{
    QTemporaryDir dir;
    QVERIFY(QDir(dir.path()).mkpath("chapters") && QDir(dir.path()).mkpath("images"));
    write(dir.filePath("main.tex"), "\\input{chapters/one}\n");
    write(dir.filePath("chapters/one.tex"), "% !TeX root = ../main.tex\n");
    write(dir.filePath("refs.bib"), "");
    QImage picture(8, 8, QImage::Format_RGB32);
    picture.fill(Qt::red);
    QVERIFY(picture.save(dir.filePath("images/plot.png")));
    Editor editor;
    editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor));
    auto *completer = editor.findChild<QCompleter *>();
    const auto offered = [&](const QString &text)
    {
        editor.setPlainText(text);
        editor.moveCursor(QTextCursor::End);
        QTest::keyClick(&editor, Qt::Key_Space, Qt::ControlModifier);
        const bool shown = completer->popup()->isVisible();
        const QString first = shown ? completer->currentCompletion() : QString();
        completer->popup()->hide();
        return first;
    };
    QSignalSpy notices(&editor, &Editor::notice);
    QApplication::clipboard()->setImage(picture);
    editor.paste(); // no folder yet
    QCOMPARE(notices.size(), 1);
    QVERIFY(editor.toPlainText().isEmpty());

    editor.setProperty("path", dir.filePath("chapters/one.tex"));
    QCOMPARE(offered("\\includegraphics[width=3cm]{im"), "images/plot.png");
    QCOMPARE(offered("\\input{"), "main");
    QCOMPARE(offered("\\bibliography{r"), "refs");
    QCOMPARE(offered("\\addbibresource{r"), "refs.bib");
    editor.clear();
    editor.paste();
    QVERIFY(QFileInfo::exists(dir.filePath("images/image.png")));
    QVERIFY(editor.toPlainText().contains("{images/image.png}"));
    QCOMPARE(editor.textCursor().block().text().trimmed(), "\\caption{}");
    editor.clear();
    editor.paste(); // never over an existing file
    QVERIFY(QFileInfo::exists(dir.filePath("images/image-2.png")));
}

void Tests::pasteIsOneUndoStep()
{
    Editor editor;
    editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor));
    // Each paste is a step of its own, also after an edit elsewhere and with wrapped, indented lines.
    for (const QString &pasted : {"word", "\\section{Costs}\n", "one\ntwo", "  one\n  two\n"})
        for (bool wrap : {true, false})
            for (bool settle : {true, false})
            {
                editor.setWordWrap(wrap);
                editor.setPlainText("  \\section{Costs}\n  body\n  end");
                const auto place = [&](int line, int column)
                {
                    auto cursor = editor.textCursor();
                    cursor.setPosition(editor.document()->findBlockByNumber(line).position() + column);
                    editor.setTextCursor(cursor);
                    if (settle) QCoreApplication::processEvents();
                };
                if (settle) QCoreApplication::processEvents();
                place(0, 16);
                QTest::keyClicks(&editor, " and food");
                if (settle) QCoreApplication::processEvents();
                const QString edited = editor.toPlainText();
                place(2, 5);
                QApplication::clipboard()->setText(pasted);
                editor.paste();
                if (settle) QCoreApplication::processEvents();
                const QString full = editor.toPlainText();
                QVERIFY(full != edited);
                editor.undoText();
                QVERIFY2(editor.toPlainText() == edited, qPrintable(QString("wrap %1 settle %2 %3\n%4").arg(wrap).arg(settle).arg(pasted, editor.toPlainText())));
                editor.redoText();
                QCOMPARE(editor.toPlainText(), full);
                editor.undoText();
                editor.undoText();
                QCOMPARE(editor.toPlainText(), "  \\section{Costs}\n  body\n  end");
            }
}

void Tests::escapedBrackets()
{
    Editor editor;
    editor.setPlainText("{\\}");
    auto cursor = editor.textCursor();
    cursor.setPosition(2);
    editor.setTextCursor(cursor);
    QTest::keyClicks(&editor, "}");
    QCOMPARE(editor.toPlainText(), "{\\}}");
    for (int count = 0; count <= 4; ++count)
    {
        const QString prefix(count, '\\');
        editor.setPlainText(prefix);
        editor.moveCursor(QTextCursor::End);
        QTest::keyClicks(&editor, "{");
        const bool isEscaped = count % 2;
        QCOMPARE(editor.toPlainText(), prefix + (isEscaped ? "{" : "{}"));
        QCOMPARE(editor.extraSelections().size(), isEscaped ? 0 : 2);
        QTest::keyClick(&editor, Qt::Key_Backspace);
        QCOMPARE(editor.toPlainText(), prefix);
        editor.undoText();
        QCOMPARE(editor.toPlainText(), prefix + (isEscaped ? "{" : "{}"));
        editor.redoText();
        QCOMPARE(editor.toPlainText(), prefix);
    }
}

void Tests::editorAidsAndOutline()
{
    Editor editor;
    editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor));
    QTest::keyClicks(&editor, "  \\textbf{x");
    QCOMPARE(editor.toPlainText(), "  \\textbf{x}");
    QCOMPARE(editor.extraSelections().size(), 2);
    QTest::keyClicks(&editor, "}");
    QCOMPARE(editor.toPlainText(), "  \\textbf{x}");
    QCOMPARE(editor.extraSelections().size(), 2);
    QTest::keyClick(&editor, Qt::Key_Return);
    QCOMPARE(editor.toPlainText(), "  \\textbf{x}\n  ");
    QCOMPARE(editor.extraSelections().size(), 0);
    QTest::keyClicks(&editor, "\\{(");
    QCOMPARE(editor.toPlainText(), "  \\textbf{x}\n  \\{()");
    QTest::keyClick(&editor, Qt::Key_Backspace);
    QCOMPARE(editor.toPlainText(), "  \\textbf{x}\n  \\{");

    const auto entries = Editor::outline(
        "\\section{Intro}\n\\label{sec:intro}\n% \\section{Hidden}\n% TODO: fix\n"
        "\\subsection*{Deep \\emph{x}}\n\\input{chap}\n\\chapter{Next}");
    QCOMPARE(entries.size(), 6);
    QCOMPARE(entries[0].title, "Intro");
    QCOMPARE(entries[0].level, 2);
    QCOMPARE(entries[1].kind, OutlineEntry::Label);
    QCOMPARE(entries[2].kind, OutlineEntry::Todo);
    QCOMPARE(entries[2].title, "fix");
    QCOMPARE(entries[3].title, "Deep \\emph{x}");
    QCOMPARE(entries[3].line, 5);
    QCOMPARE(entries[4].kind, OutlineEntry::Include);
    QCOMPARE(entries[5].level, 1);

    Window window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.currentEditor()->setPlainText("\\section{A}\n\\subsection{B}\n\\label{b}\n\\section{C}");
    QTRY_COMPARE(window.outlineView()->topLevelItemCount(), 2);
    auto *b = window.outlineView()->topLevelItem(0)->child(0);
    QCOMPARE(b->text(0), "B");
    QCOMPARE(b->childCount(), 1);
    window.outlineView()->itemClicked(b, 0);
    QCOMPARE(window.currentEditor()->lineNumber(), 2);
    QCOMPARE(window.outlineView()->currentItem(), b);
}

void Tests::workspaceTree()
{
    QTemporaryDir dir;
    QVERIFY(QDir(dir.path()).mkpath("chapters"));
    QVERIFY(QDir(dir.path()).mkpath(".folitex-build"));
    write(dir.filePath("main.tex"), "\\section{Main}\n");
    write(dir.filePath("chapters/one.tex"), "one");
    write(dir.filePath("main.log"), "ignored"); // build clutter stays hidden
    write(dir.filePath(".folitex-build/main.pdf"), "ignored");

    Window window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(!window.filesView()->isVisible());
    window.openWorkspace(dir.path() + "/"); // a trailing slash still names the root folder row
    QVERIFY(window.filesView()->isVisible());
    auto *rootRow = window.findChild<QToolButton *>("rootButton");
    QVERIFY(rootRow);
    QCOMPARE(rootRow->text(), QFileInfo(dir.path()).fileName());
    QCoreApplication::processEvents(); // Let the newly shown sidebar settle before measuring it.
    int rootTop = rootRow->mapTo(&window, QPoint()).y();
    rootRow->click(); // collapses the tree, like VS Code's root folder row
    QVERIFY(!window.filesView()->isVisible());
    QTest::qWait(50); // let the layout settle
    QCOMPARE(rootRow->mapTo(&window, QPoint()).y(), rootTop); // the row stays where it was
    rootRow->click();
    QVERIFY(window.filesView()->isVisible());
    QVERIFY(window.windowTitle().contains("FoliTeX"));
    auto *model = qobject_cast<QFileSystemModel *>(window.filesView()->model());
    auto root = window.filesView()->rootIndex();
    QTRY_COMPARE(model->rowCount(root), 2);
    QStringList names;
    for (int row = 0; row < model->rowCount(root); ++row) names << model->fileName(model->index(row, 0, root));
    names.sort();
    QCOMPARE(names, QStringList({"chapters", "main.tex"}));
    // Collapse Folders is enabled only while a folder is open, and closes them all.
    QAction *collapse = nullptr;
    for (auto *action : window.findChild<QToolButton *>("explorerAdd")->menu()->actions()) if (action->text() == "Collapse folders") collapse = action;
    QVERIFY(collapse && !collapse->isEnabled());
    QModelIndex chapters = model->index(dir.filePath("chapters"));
    window.filesView()->expand(chapters);
    QVERIFY(collapse->isEnabled());
    collapse->trigger();
    QVERIFY(!window.filesView()->isExpanded(chapters) && !collapse->isEnabled());
    auto main = model->index(dir.filePath("main.tex"));
    window.filesView()->clicked(main);
    QCOMPARE(window.currentEditor()->property("path").toString(), QFileInfo(dir.filePath("main.tex")).absoluteFilePath());
    QCOMPARE(window.filesView()->currentIndex(), main);
    QVERIFY(window.windowTitle().contains(QFileInfo(dir.path()).fileName()));

    // Two tabs named main.tex show their distinguishing folder, dimmed, after the name.
    write(dir.filePath("chapters/main.tex"), "two");
    QVERIFY(window.openSource(dir.filePath("chapters/main.tex")));
    auto *tabBar = window.findChild<QTabWidget *>("editorTabs")->tabBar();
    auto hint = [&](int index) { auto *label = qobject_cast<QLabel *>(tabBar->tabButton(index, QTabBar::RightSide)); return label ? label->text() : QString(); };
    QCOMPARE(tabBar->count(), 2);
    QCOMPARE(hint(0), QFileInfo(dir.path()).fileName());
    QCOMPARE(hint(1), "chapters");
    tabBar->tabButton(1, QTabBar::LeftSide)->findChild<QToolButton *>()->click();
    QCOMPARE(tabBar->count(), 1);
    QCOMPARE(hint(0), QString()); // no longer ambiguous
}

void Tests::externalEditsReload()
{
    QTemporaryDir dir;
    QString path = dir.filePath("main.tex");
    write(path, "\\section{A}\r\nold line\r\nkeep\u00a0me\r\n");
    // Like editors and AI tools that save atomically: write a temporary file, then rename it over.
    auto replace = [&](const QByteArray &bytes)
    {
        write(dir.filePath("tmp"), bytes);
        QFile::remove(path);
        QVERIFY(QFile::rename(dir.filePath("tmp"), path));
    };
    Window window;
    QVERIFY(window.openSource(path));
    auto *editor = window.currentEditor();
    editor->goToLine(3, 2);
    replace("\\section{A}\r\nnew line from AI\r\nkeep\u00a0me\r\n");
    QTRY_VERIFY_WITH_TIMEOUT(editor->toPlainText().contains("new line from AI"), 3000);
    QVERIFY(!editor->document()->isModified());
    QCOMPARE(editor->textCursor().blockNumber(), 2);
    QCOMPARE(editor->textCursor().positionInBlock(), 2);
    QVERIFY(editor->document()->toRawText().contains(QChar(0x00a0)));

    replace("\\section{A}\r\nsecond change\r\nkeep\u00a0me\r\n");
    QTRY_VERIFY_WITH_TIMEOUT(editor->toPlainText().contains("second change"), 3000);
    editor->undo();
    QVERIFY(editor->toPlainText().contains("new line from AI"));

    editor->textCursor().insertText("mine ");
    replace("\\section{B}\r\n");
    QTest::qWait(600);
    QVERIFY(editor->toPlainText().contains("mine "));
    QVERIFY(!editor->toPlainText().contains("section{B}"));
    QVERIFY(editor->document()->isModified());
}

void Tests::recreatedFileReloads()
{
    QTemporaryDir dir;
    QString path = dir.filePath("main.tex");
    write(path, "\\section{Original}\n");
    Window window;
    QVERIFY(window.openSource(path));
    auto *editor = window.currentEditor();
    QCOMPARE(editor->toPlainText(), QString("\\section{Original}\n"));

    QVERIFY(QFile::remove(path));
    QTest::qWait(300);

    write(path, "\\section{Recreated}\n");
    QTRY_VERIFY_WITH_TIMEOUT(editor->toPlainText().contains("Recreated"), 3000);
}

void Tests::externalFormatReload()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("main.tex");
    write(path, "same\ntext\n");
    Window window;
    QVERIFY(window.openSource(path));
    auto *editor = window.currentEditor();
    const QByteArray changed = QByteArray::fromHex("efbbbf") + "same\r\ntext\r\n";
    write(path, changed);
    QTest::qWait(600);
    QVERIFY(editor->property("bom").toBool());
    QCOMPARE(editor->property("lineEnding").toString(), "\r\n");
    QVERIFY(!editor->document()->isModified());
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText("mine");
    for (auto *action : window.actions()) if (action->text() == "Save") action->trigger();
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), changed + "mine");
    file.close();
    QCOMPARE(window.recentFiles().first(), path);

    // A detected conflict must still ask even when a writer preserves the timestamp.
    editor->insertPlainText(" local");
    const QDateTime savedTime = editor->property("mtime").toDateTime();
    write(path, "external\n");
    QVERIFY(file.open(QIODevice::ReadWrite));
    QVERIFY(file.setFileTime(savedTime, QFileDevice::FileModificationTime));
    file.close();
    QTRY_VERIFY(editor->property("conflict").toBool());
    bool asked = false;
    QTimer timer;
    connect(&timer, &QTimer::timeout, &window, [&]
    {
        if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
        { asked = true; box->done(QMessageBox::No); }
    });
    timer.start(10);
    for (auto *action : window.actions()) if (action->text() == "Save") action->trigger();
    QVERIFY(asked);
    QVERIFY(editor->document()->isModified());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), QByteArray("external\n"));
}

void Tests::saveAsOpenTab()
{
    QTemporaryDir dir;
    const QString first = dir.filePath("first.tex"), second = dir.filePath("second.tex");
    write(first, "first\n");
    write(second, "second\n");
    Window window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.openSource(second));
    auto *other = window.currentEditor();
    other->insertPlainText("unsaved ");
    const QString alias = dir.filePath("alias.tex");
    QVERIFY(QFile::link(second, alias));
    QVERIFY(window.openSource(alias));
    QCOMPARE(window.currentEditor(), other);
    QVERIFY(window.openSource(first));
    auto *editor = window.currentEditor();
    bool blocked = false;
    QTimer timer;
    connect(&timer, &QTimer::timeout, &window, [&]
    {
        auto *modal = QApplication::activeModalWidget();
        if (auto *dialog = qobject_cast<QFileDialog *>(modal))
        {
            dialog->setOption(QFileDialog::DontConfirmOverwrite);
            if (auto *name = dialog->findChild<QLineEdit *>("fileNameEdit")) name->setText(alias);
            QMetaObject::invokeMethod(dialog, "accept", Qt::QueuedConnection);
        }
        else if (auto *box = qobject_cast<QMessageBox *>(modal))
        { blocked = box->text().contains("already open"); box->done(QMessageBox::Ok); }
    });
    timer.start(10);
    for (auto *action : window.actions()) if (action->text() == "Save as…") action->trigger();
    QVERIFY(blocked);
    QCOMPARE(editor->property("path").toString(), first);
    QCOMPARE(other->toPlainText(), "unsaved second\n");
    QFile file(second);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), QByteArray("second\n"));
}

void Tests::pdfFindNavigation()
{
    QTemporaryDir dir;
    QString path = dir.filePath("matches.pdf");
    {
        QPdfWriter writer(path);
        writer.setResolution(72);
        QPainter painter(&writer);
        for (int page = 0; page < 3; ++page)
        {
            if (page) writer.newPage();
            painter.drawText(QPointF(60, 100), "needle needle");
        }
    }
    Window window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *viewer = window.pdfView();
    QAction *toggle = nullptr, *previous = nullptr, *next = nullptr;
    for (auto *action : window.actions())
    {
        if (action->text() == "Toggle PDF") toggle = action;
        if (action->text() == "Find previous") previous = action;
        if (action->text() == "Find next") next = action;
    }
    QVERIFY(toggle && previous && next);
    toggle->trigger();
    QVERIFY(!viewer->isVisible());
    window.openPdf(path);
    QVERIFY(viewer->isVisible());
    QTRY_COMPARE(viewer->pageCount(), 3);
    viewer->goToPage(2);
    QSignalSpy matches(viewer, &PdfView::matchChanged);
    viewer->find("needle", true, Poppler::Page::IgnoreCase);
    QTRY_COMPARE(matches.size(), 1);
    QCOMPARE(matches.last().at(1).toInt(), 6);
    QCOMPARE(viewer->currentMatch(), 3); // last match on the current page
    viewer->setFocus();
    QTest::keyClick(viewer, Qt::Key_F, Qt::ControlModifier);
    auto *input = window.findChild<QWidget *>("pdfFindBar")->findChild<QLineEdit *>();
    QVERIFY(input);
    input->setText("needle");
    previous->trigger();
    QCOMPARE(viewer->currentMatch(), 2);
    next->trigger();
    QCOMPARE(viewer->currentMatch(), 3);
    viewer->find("");
    QCOMPARE(viewer->currentMatch(), -1);
    QCOMPARE(matches.last().at(1).toInt(), -1);
}

void Tests::pdfInteraction()
{
    // Without any installed font QPdfWriter produces no extractable text (minimal containers).
    if (QFontDatabase::families().isEmpty()) QSKIP("No fonts installed");
    QTemporaryDir dir;
    QString path = dir.filePath("text.pdf");
    {
        QPdfWriter writer(path);
        writer.setPageSize(QPageSize(QPageSize::A4));
        writer.setResolution(72);
        QPainter painter(&writer);
        painter.setFont(QFont("DejaVu Sans", 40));
        painter.drawText(QPointF(60, 420), "Hello wide world");
    }
    PdfView viewer;
    viewer.resize(700, 900);
    viewer.show();
    QVERIFY(QTest::qWaitForWindowExposed(&viewer));
    QSignalSpy loaded(&viewer, &PdfView::documentReady);
    viewer.open(path);
    QTRY_COMPARE_WITH_TIMEOUT(loaded.size(), 1, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(viewer.cachedTiles() > 0 && viewer.renderingIdle(), 5000); // scroll bars settled
    auto *area = viewer.viewport();
    double scale = (area->width() - 48) / QPageSize(QPageSize::A4).size(QPageSize::Point).width();
    int y = qRound(24 + 405 * scale - viewer.verticalScrollBar()->value());
    QTest::mousePress(area, Qt::LeftButton, {}, QPoint(30, y));
    QTest::qWait(300); // text extraction runs on the renderer thread
    QTest::mouseMove(area, QPoint(area->width() - 30, y));
    QTest::mouseRelease(area, Qt::LeftButton, {}, QPoint(area->width() - 30, y));
    QCOMPARE(viewer.selectedText(), "Hello wide world");
    QTest::keyClick(&viewer, Qt::Key_C, Qt::ControlModifier);
    QCOMPARE(QGuiApplication::clipboard()->text(), "Hello wide world");
    QPointF word(24 + 80 * scale, y);
    QMouseEvent doubleClick(QEvent::MouseButtonDblClick, word, area->mapToGlobal(word), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(area, &doubleClick);
    QCOMPARE(viewer.selectedText(), "Hello");
    QSignalSpy source(&viewer, &PdfView::sourceRequested);
    QTest::mouseClick(area, Qt::LeftButton, Qt::ControlModifier, QPoint(area->width() / 2, y));
    QCOMPARE(source.size(), 1);
    QCOMPARE(source.first().at(0).toInt(), 1);
    QVERIFY(qAbs(source.first().at(2).toDouble() - 405) < 2);
    QStringList words = source.first().at(3).toStringList();
    int clicked = source.first().at(4).toInt();
    QVERIFY(clicked >= 0 && clicked < words.size());
    QCOMPARE(words.join(' '), "Hello wide world");
    QSignalSpy matches(&viewer, &PdfView::matchChanged);
    viewer.find("WIDE", false, Poppler::Page::IgnoreCase);
    QTRY_COMPARE_WITH_TIMEOUT(matches.size(), 1, 5000);
    QCOMPARE(matches.first().at(1).toInt(), 1);
    QCOMPARE(viewer.currentMatch(), 0);
    viewer.find("WIDE", false, Poppler::Page::IgnoreCase); // wraps to the same single match
    QCOMPARE(viewer.currentMatch(), 0);
    viewer.find("WIDE"); // case-sensitive: a new search
    QTRY_COMPARE_WITH_TIMEOUT(matches.size(), 3, 5000);
    QCOMPARE(matches.last().at(1).toInt(), 0);
}

void Tests::pdfBlankSelection()
{
    QTemporaryDir dir;
    QString path = dir.filePath("blank-selection.pdf");
    {
        QPdfWriter writer(path);
        writer.setResolution(72);
        QPainter painter(&writer);
        painter.drawRect(QRectF(60, 60, 100, 100)); // an image-only page has no selectable words
    }
    PdfView viewer;
    viewer.resize(700, 900);
    viewer.show();
    viewer.open(path);
    QTRY_VERIFY_WITH_TIMEOUT(viewer.cachedTiles() > 0 && viewer.renderingIdle(), 5000);
    auto *area = viewer.viewport();
    QSignalSpy requested(&viewer, &PdfView::textRequested);
    QTest::mouseMove(area, QPoint(100, 100));
    QTRY_COMPARE(requested.size(), 1);
    QTest::qWait(300); // extraction is queued on the renderer thread
    QTest::mouseDClick(area, Qt::LeftButton, {}, QPoint(100, 100));
    QVERIFY(viewer.selectedText().isEmpty());
    QVERIFY(!area->grab().isNull()); // painting an empty selection must not index word -1
    QTest::mousePress(area, Qt::LeftButton, {}, QPoint(100, 100));
    QTest::mouseMove(area, QPoint(200, 100));
    QTest::mouseRelease(area, Qt::LeftButton, {}, QPoint(200, 100));
    QVERIFY(viewer.selectedText().isEmpty());
    QVERIFY(!area->grab().isNull());
}

void Tests::pdfZeroPages()
{
    QTemporaryDir dir;
    QString path = dir.filePath("zero-pages.pdf");
    QByteArray data = "%PDF-1.4\n";
    int catalog = data.size();
    data += "1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>\nendobj\n";
    int pages = data.size();
    data += "2 0 obj\n<< /Type /Pages /Kids [] /Count 0 >>\nendobj\n";
    int xref = data.size();
    data += "xref\n0 3\n0000000000 65535 f \n";
    data += QByteArray::number(catalog).rightJustified(10, '0') + " 00000 n \n";
    data += QByteArray::number(pages).rightJustified(10, '0') + " 00000 n \n";
    data += "trailer\n<< /Size 3 /Root 1 0 R >>\nstartxref\n" + QByteArray::number(xref) + "\n%%EOF\n";
    write(path, data);
    PdfView viewer;
    QSignalSpy failed(&viewer, &PdfView::loadFailed);
    QSignalSpy loaded(&viewer, &PdfView::documentReady);
    viewer.open(path);
    QTRY_VERIFY_WITH_TIMEOUT(!failed.isEmpty() || !loaded.isEmpty(), 5000);
    QCOMPARE(failed.size(), 1);
    QVERIFY(loaded.isEmpty());
    QCOMPARE(viewer.pageCount(), 0);
}

void Tests::pdfStaleTiles()
{
    QTemporaryDir dir;
    QString path = dir.filePath("many-pages.pdf");
    {
        QPdfWriter writer(path);
        writer.setResolution(72);
        QPainter painter(&writer);
        for (int page = 0; page < 240; ++page)
        {
            if (page) QVERIFY(writer.newPage());
            painter.drawRect(QRectF(60, 60, 100, 100));
        }
    }
    PdfView viewer;
    viewer.resize(700, 650);
    QSignalSpy loaded(&viewer, &PdfView::documentReady);
    QSignalSpy requested(&viewer, &PdfView::tileRequested);
    viewer.show();
    viewer.open(path);
    QTRY_COMPARE_WITH_TIMEOUT(loaded.size(), 1, 5000);
    QCOMPARE(viewer.pageCount(), 240);
    QTRY_VERIFY_WITH_TIMEOUT(viewer.cachedTiles() > 0 && viewer.renderingIdle(), 5000);
    QVERIFY(!requested.isEmpty());
    Tile obsolete = qvariant_cast<Tile>(requested.last().first());
    viewer.goToPage(240);
    QCOMPARE(viewer.currentPage(), 240);
    for (double zoom : {0.5, 4.0, 2.0, 1.0}) viewer.setZoom(zoom);
    viewer.open(path);
    QTRY_COMPARE_WITH_TIMEOUT(loaded.size(), 2, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(viewer.cachedTiles() > 0 && viewer.renderingIdle(), 5000);
    QVERIFY(viewer.cacheLimitKiB() <= 128 * 1024);
    QVERIFY(viewer.cacheKiB() <= viewer.cacheLimitKiB());
    QImage image(16, 16, QImage::Format_ARGB32);
    image.fill(Qt::red);
    const int count = viewer.cachedTiles(), cost = viewer.cacheKiB();
    QVERIFY(QMetaObject::invokeMethod(&viewer, "tileFinished", Qt::DirectConnection, Q_ARG(Tile, obsolete), Q_ARG(QImage, image)));
    QCOMPARE(viewer.cachedTiles(), count);
    QCOMPARE(viewer.cacheKiB(), cost);
    Tile wrongDpi = qvariant_cast<Tile>(requested.last().first());
    ++wrongDpi.dpi1000;
    QVERIFY(QMetaObject::invokeMethod(&viewer, "tileFinished", Qt::DirectConnection, Q_ARG(Tile, wrongDpi), Q_ARG(QImage, image)));
    QCOMPARE(viewer.cachedTiles(), count);
    QCOMPARE(viewer.cacheKiB(), cost);
}

void Tests::rebuildKeepsWarnings()
{
    // A successful build with warnings, then F5 again without changes: latexmk does nothing and
    // keeps the old log, which must still be read.
    if (QStandardPaths::findExecutable("latexmk").isEmpty()) QSKIP("latexmk unavailable");
    QTemporaryDir dir;
    QString main = dir.filePath("main.tex");
    write(main, "\\documentclass{article}\n\\begin{document}\nSee \\ref{missing}.\n\\end{document}\n");
    Window window;
    window.show();
    QVERIFY(window.openSource(main));
    QAction *build = nullptr;
    for (auto *action : window.actions()) if (action->shortcut() == QKeySequence("F5")) build = action;
    auto *button = window.findChild<QPushButton *>("editorAction");
    auto *view = window.findChild<QTreeWidget *>("problems");
    for (int run = 0; run < 2; ++run)
    {
        if (run) QTest::qWait(1500); // a later F5, as people press it
        build->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(!button->toolTip().startsWith("Stop"), 60000);
        QCOMPARE(view->topLevelItemCount(), 1); // main.tex with its warnings
        QVERIFY(view->topLevelItem(0)->childCount() > 0);
    }
}

void Tests::packageErrorProblems()
{
    // An error raised while a package loads is reported in the system .sty; it must land on
    // the project file that loaded the package, not open the system file.
    QTemporaryDir project, system;
    write(project.filePath("main.tex"), "x");
    write(system.filePath("pkg.sty"), "x");
    QString log = QString("(%1\n(%2\n%2:1005: Package keyval Error: bogus undefined.\n)\n)\n")
        .arg(project.filePath("main.tex"), system.filePath("pkg.sty"));
    auto problems = BuildRunner::parseLog(log, project.path());
    QCOMPARE(problems.size(), 1);
    QCOMPARE(QFileInfo(problems[0].file), QFileInfo(project.filePath("main.tex")));
    QCOMPARE(problems[0].line, 0);
    QVERIFY(problems[0].error && problems[0].message.startsWith("pkg.sty: Package keyval Error"));
}

void Tests::logPathsWithParentheses()
{
    QTemporaryDir project;
    QString main = project.filePath("main (draft).tex");
    QString chapter = project.filePath("chapter (draft).tex");
    write(main, "\\documentclass{article}\n");
    write(chapter, "See \\ref{missing}.\n");
    const QString warning = "LaTeX Warning: Reference `missing' on page 1 undefined on input line 1.\n";
    QString log = "(./main (draft).tex\n(./chapter (draft).tex\n" + warning + warning
        + ")\nLaTeX Warning: There were undefined references.\n)\n";
    const auto problems = BuildRunner::parseLog(log, project.path());
    QCOMPARE(problems.size(), 2);
    QCOMPARE(problems[0].file, chapter);
    QCOMPARE(problems[0].line, 1);
    QCOMPARE(problems[1].file, main);
    QCOMPARE(problems[1].line, 0);
}

void Tests::buildProblems()
{
    if (QStandardPaths::findExecutable("latexmk").isEmpty()) QSKIP("latexmk unavailable");
    QTemporaryDir dir;
    QVERIFY(QDir(dir.path()).mkpath("sections"));
    QString main = dir.filePath("main.tex"), results = dir.filePath("sections/results.tex");
    write(main, "\\documentclass{article}\n\\usepackage{graphicx}\n\\begin{document}\nSee Table~\\ref{tab:missing}.\n"
                "\\input{sections/results}\n\\noindent\\hbox to 2\\textwidth{Too wide}\n\\end{document}\n");
    write(results, "Results here.\n\\tabel{oops}\nMore text.\n\\begin{itemize}\n\\end{enumerate}\n");
    BuildRunner runner;
    QSignalSpy done(&runner, &BuildRunner::finished);
    QVERIFY(runner.start(main, "pdfLaTeX"));
    QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 60000);
    QVERIFY(!done.at(0).at(0).toBool());
    QFile logFile(dir.filePath(".folitex-build/main.log"));
    QVERIFY(logFile.open(QIODevice::ReadOnly));
    auto problems = BuildRunner::parseLog(QString::fromUtf8(logFile.readAll()), dir.path());
    auto find = [&](const QString &file, int line, bool error, const QString &text)
    {
        return std::any_of(problems.cbegin(), problems.cend(), [&](const Problem &p)
        {
            return QFileInfo(p.file) == QFileInfo(file) && p.line == line && p.error == error && p.message.contains(text);
        });
    };
    QString all;
    for (const auto &p : problems) all += QString("%1:%2 %3 %4\n").arg(p.file).arg(p.line).arg(p.error ? "E" : "W", p.message);
    QVERIFY2(find(results, 2, true, "Undefined control sequence.  \\tabel"), qPrintable(all));
    QVERIFY2(find(results, 5, true, "ended by \\end{enumerate}"), qPrintable(all));
    // Warnings carry no file name; it comes from the file the log has open.
    QVERIFY2(find(main, 4, false, "Reference `tab:missing'"), qPrintable(all));
    QVERIFY2(find(main, 6, false, "Overfull \\hbox (345.0pt too wide)"), qPrintable(all));
    QVERIFY2(std::none_of(problems.cbegin(), problems.cend(), [](const Problem &p) { return !p.file.startsWith(QDir::tempPath()); }), qPrintable(all));

    // In the window: a failed build opens Problems, F8 walks them, editors show squiggles.
    Window window;
    window.resize(1100, 700);
    window.resize(1600, 900); // room for the filter
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.openSource(main));
    QAction *build = nullptr, *next = nullptr;
    for (auto *action : window.actions())
    {
        if (action->shortcut() == QKeySequence("F5")) build = action;
        if (action->shortcut() == QKeySequence("F8")) next = action;
    }
    QVERIFY(build && next);
    build->trigger();
    auto *panel = window.findChild<QTabWidget *>("bottomPanel");
    auto *view = window.findChild<QTreeWidget *>("problems");
    QTRY_VERIFY_WITH_TIMEOUT(panel->isVisible() && view->topLevelItemCount() == 2, 60000);
    QCOMPARE(panel->currentWidget(), view);
    // The failed build still wrote a PDF; it is shown.
    QCOMPARE(QFileInfo(window.pdfView()->path()), QFileInfo(BuildRunner::pdfPath(main)));
    // The filter keeps matching problems (or every problem of a matching file).
    auto *filter = window.findChild<QLineEdit *>("problemFilter");
    filter->setText("tabel");
    int shown = 0;
    for (QTreeWidgetItemIterator it(view); *it; ++it) shown += (*it)->parent() && !(*it)->isHidden();
    QCOMPARE(shown, 1);
    filter->clear();
    next->trigger(); // the first error, not the warning about main.tex line 4 before it
    QCOMPARE(QFileInfo(window.currentEditor()->property("path").toString()), QFileInfo(results));
    QCOMPARE(window.currentEditor()->lineNumber(), 2);
    auto squiggles = window.currentEditor()->extraSelections();
    QVERIFY(std::any_of(squiggles.cbegin(), squiggles.cend(), [](const QTextEdit::ExtraSelection &s)
    {
        return s.format.underlineStyle() == QTextCharFormat::WaveUnderline && s.cursor.block().blockNumber() == 1;
    }));
    // From there in log order, round to the warnings.
    for (int i = 1; i < window.m_problems.size(); ++i) next->trigger();
    QCOMPARE(window.currentEditor()->property("path").toString(), QFileInfo(main).absoluteFilePath());
    QCOMPARE(window.currentEditor()->lineNumber(), 4);
}

void Tests::menuBarToggle()
{
#ifdef Q_OS_WIN
    FoliTeXStyle style(QStyleFactory::create("Fusion"));
#endif
    Window window;
    auto *menuBar = window.findChild<QMenuBar *>();
#ifdef Q_OS_WIN
    QVERIFY(menuBar);
    menuBar->setStyle(&style);
#endif
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QAction *toggle = nullptr;
    for (auto *action : window.actions()) if (action->text() == "Menu bar") toggle = action;
#ifdef Q_OS_WIN
    auto *build = window.findChild<QPushButton *>("editorAction");
    auto *topBar = window.findChild<QWidget *>("topBar");
    QVERIFY(menuBar && topBar && build && toggle && toggle->isCheckable() && toggle->isChecked());
    QVERIFY(window.menuBarShown() && menuBar->isVisible());
    QCOMPARE(menuBar->parentWidget(), topBar);
    QCOMPARE(topBar->parentWidget(), window.centralWidget());
    QCOMPARE(topBar->geometry().top(), 0);
    QCOMPARE(topBar->width(), window.centralWidget()->width());
    QVERIFY(topBar->mapTo(&window, QPoint(0, topBar->height())).y() <= build->mapTo(&window, QPoint()).y());
    QVERIFY(!window.findChild<QToolButton *>("menuButton"));
    const QIcon icon(":/folitex.ico");
    QVERIFY(icon.availableSizes().contains(QSize(16, 16)));
    QVERIFY(!icon.pixmap(32, 32).isNull());

    auto *editor = window.currentEditor();
    editor->setFocus();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto *nativeWindow = window.windowHandle();
    const auto pressAlt = [nativeWindow] { QTest::keyClick(nativeWindow, Qt::Key_Alt); };
    pressAlt();
    QVERIFY(!window.menuBarShown() && !menuBar->isVisible() && build->isVisible() && !toggle->isChecked());
    QCOMPARE(QApplication::focusWidget(), editor);
    QTest::keyClick(nativeWindow, 'a');
    QVERIFY(editor->toPlainText().contains("a"));
    const bool wrap = window.wordWrap();
    QTest::keyClick(nativeWindow, Qt::Key_Z, Qt::AltModifier);
    QCOMPARE(window.wordWrap(), !wrap);
    QVERIFY(!menuBar->isVisible());
    QTest::keyClick(nativeWindow, Qt::Key_Alt, Qt::ShiftModifier);
    QTest::keyClick(nativeWindow, Qt::Key_Alt, Qt::ControlModifier);
    QVERIFY(!menuBar->isVisible());
    pressAlt();
    QVERIFY(window.menuBarShown() && menuBar->isVisible() && toggle->isChecked());
    QTest::keyClick(nativeWindow, Qt::Key_F, Qt::ControlModifier);
    auto *find = qobject_cast<QLineEdit *>(QApplication::focusWidget());
    QVERIFY(find);
    QCOMPARE(find->accessibleName(), QString("Find"));
    pressAlt();
    QCOMPARE(QApplication::focusWidget(), find);
    QVERIFY(!menuBar->isVisible());
    find->clear();
    QTest::keyClick(nativeWindow, 'b');
    QCOMPARE(find->text(), QString("b"));
    pressAlt();
    QCOMPARE(QApplication::focusWidget(), find);
    QVERIFY(menuBar->isVisible());
    QTest::keyClick(nativeWindow, Qt::Key_Escape);
    auto *fileMenu = menuBar->actions().front()->menu();
    QVERIFY(fileMenu);
    fileMenu->setStyle(&style);
    editor->setFocus();
    QTest::keyClick(nativeWindow, Qt::Key_F, Qt::AltModifier);
    QTRY_VERIFY(fileMenu->isVisible());
    QVERIFY(fileMenu->windowHandle());
    QTest::keyPress(fileMenu->windowHandle(), Qt::Key_Alt);
    QTRY_VERIFY(!fileMenu->isVisible());
    QTest::keyRelease(nativeWindow, Qt::Key_Alt);
    QVERIFY(menuBar->isVisible());
    QTRY_COMPARE(QApplication::focusWidget(), editor);
    QTest::keyPress(nativeWindow, Qt::Key_Alt);
    QTest::mouseClick(editor->viewport(), Qt::LeftButton, Qt::AltModifier, QPoint(10, 10));
    QTest::keyRelease(nativeWindow, Qt::Key_Alt);
    QVERIFY(menuBar->isVisible());
    QTest::keyPress(nativeWindow, Qt::Key_Alt);
    const QPoint at(10, 10);
    QWheelEvent wheel(at, editor->viewport()->mapToGlobal(at), {}, {0, 120},
                      Qt::NoButton, Qt::AltModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(editor->viewport(), &wheel);
    QTest::keyRelease(nativeWindow, Qt::Key_Alt);
    QVERIFY(menuBar->isVisible());
    const QPoint inWindow = editor->viewport()->mapTo(&window, at);
    QTest::mousePress(nativeWindow, Qt::LeftButton, Qt::NoModifier, inWindow);
    pressAlt();
    QTest::mouseRelease(nativeWindow, Qt::LeftButton, Qt::NoModifier, inWindow);
    QVERIFY(menuBar->isVisible());
    emit menuBar->triggered(toggle);
    QVERIFY(menuBar->isVisible());
    toggle->trigger();
    QVERIFY(!window.menuBarShown() && !menuBar->isVisible());

    // In Focus, reveal only a temporary menu, then restore the normal toolbar state.
    window.toggleZen();
    QVERIFY(!menuBar->isVisible() && !build->isVisible());
    pressAlt();
    QVERIFY(menuBar->isVisible() && !build->isVisible());
    pressAlt();
    QVERIFY(!menuBar->isVisible() && !build->isVisible());
    pressAlt();
    QVERIFY(menuBar->isVisible());
    emit menuBar->triggered(toggle);
    QVERIFY(!menuBar->isVisible());
    pressAlt();
    QVERIFY(menuBar->isVisible());
    window.toggleZen();
    QVERIFY(!window.menuBarShown() && !menuBar->isVisible() && build->isVisible() && !toggle->isChecked());
    QCOMPARE(menuBar->parentWidget(), topBar);
    pressAlt();
    QVERIFY(menuBar->isVisible());
    window.toggleZen();
    window.toggleZen();
    QVERIFY(menuBar->isVisible() && toggle->isChecked());
    QCOMPARE(menuBar->parentWidget(), topBar);
#else
    QVERIFY(menuBar && toggle && toggle->isCheckable() && !toggle->isChecked());
    QVERIFY(!window.menuBarShown() && !menuBar->isVisible());
    // The menu button offers the same menus.
    auto *button = window.findChild<QToolButton *>("menuButton");
    QVERIFY(button && button->isVisible());
    QCOMPARE(button->menu()->actions(), menuBar->actions());
    toggle->trigger();
    QVERIFY(window.menuBarShown() && menuBar->isVisible() && !button->isVisible());
    toggle->trigger();
    QVERIFY(!window.menuBarShown() && !menuBar->isVisible() && button->isVisible());
    auto *editor = window.currentEditor();
    editor->setFocus();
    // A lone Alt reveals the hidden menu bar, a second one hides it again.
    QTest::keyPress(editor, Qt::Key_Alt);
    QTest::keyRelease(editor, Qt::Key_Alt);
    QVERIFY(menuBar->isVisible());
    QTest::keyPress(editor, Qt::Key_Alt);
    QTest::keyRelease(editor, Qt::Key_Alt);
    QVERIFY(!menuBar->isVisible());
    // Alt as a modifier (Alt+Z) does not reveal it.
    QTest::keyPress(editor, Qt::Key_Alt);
    QTest::keyClick(editor, Qt::Key_Z, Qt::AltModifier);
    QTest::keyRelease(editor, Qt::Key_Alt);
    QVERIFY(!menuBar->isVisible());
    // Using an item of the revealed menu hides it again.
    QTest::keyPress(editor, Qt::Key_Alt);
    QTest::keyRelease(editor, Qt::Key_Alt);
    QVERIFY(menuBar->isVisible());
    // A shortcut of a menu item (here Alt+Z) is not a menu choice; the bar stays.
    bool wrap = window.wordWrap();
    QTest::keyClick(editor, Qt::Key_Z, Qt::AltModifier);
    QCOMPARE(window.wordWrap(), !wrap);
    QVERIFY(menuBar->isVisible());
    emit menuBar->triggered(toggle);
    QVERIFY(!menuBar->isVisible());
    window.setMenuBarShown(true);
    QVERIFY(menuBar->isVisible() && toggle->isChecked());
    // Focus hides the row too; there a lone Alt shows it until used.
    window.toggleZen();
    QVERIFY(!menuBar->isVisible());
    QTest::keyPress(editor, Qt::Key_Alt);
    QTest::keyRelease(editor, Qt::Key_Alt);
    QVERIFY(menuBar->isVisible());
    emit menuBar->triggered(toggle);
    QVERIFY(!menuBar->isVisible());
    window.toggleZen();
    QVERIFY(menuBar->isVisible());
#endif
}

void Tests::packageCompletion()
{
    Editor editor;
    editor.show();
    auto *completer = editor.findChild<QCompleter *>();
    auto offered = [&](const QString &text)
    {
        editor.setPlainText(text);
        editor.moveCursor(QTextCursor::End);
        QTest::keyClick(&editor, Qt::Key_Space, Qt::ControlModifier);
        return static_cast<QStringListModel *>(completer->model())->stringList();
    };
    // Curated words appear only once the package is loaded.
    QVERIFY(!offered("\\documentclass{article}\n\\q").contains("\\qty{•}{•}"));
    QVERIFY(offered("\\documentclass{article}\n\\usepackage{amsmath,siunitx}\n\\q").contains("\\qty{•}{•}"));
    QVERIFY(offered("\\documentclass{beamer}\n\\begin{").contains("alertblock{•}"));
    // Packages without curated data contribute their \newcommand-style definitions.
    if (QStandardPaths::findExecutable("kpsewhich").isEmpty()) QSKIP("TeX Live is not installed");
    QStringList cancel = offered("\\usepackage{cancel}\n\\canc");
    QVERIFY(std::any_of(cancel.cbegin(), cancel.cend(), [](const QString &word) { return word.startsWith("\\cancelto"); }));
}

void Tests::tabScrolling()
{
    QTemporaryDir dir;
    Window window;
    window.resize(900, 600);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    for (int i = 0; i < 8; ++i)
    {
        QString path = dir.filePath(QString("chapter-with-a-long-name-%1.tex").arg(i));
        write(path, "x");
        QVERIFY(window.openSource(path));
    }
    auto *bar = window.findChild<QTabWidget *>("editorTabs")->tabBar();
    // Names stay whole; the bar is scrolled so the newest (current) tab is visible.
    QVERIFY(bar->findChild<QToolButton *>("ScrollRightButton"));
    QTRY_VERIFY(bar->tabRect(0).x() < 0);
    QVERIFY(bar->tabRect(bar->currentIndex()).right() <= bar->width());
    int before = bar->tabRect(0).x();
    QPointF inside(bar->width() / 2.0, bar->height() / 2.0);
    QWheelEvent up(inside, bar->mapToGlobal(inside), {}, QPoint(0, 360), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(bar, &up);
    QTRY_VERIFY(bar->tabRect(0).x() > before);
    QCOMPARE(bar->currentIndex(), 7); // the wheel scrolls, it does not switch tabs
}

void Tests::undoWithWrapIndent()
{
    // Wrap-indent format steps must not trap Ctrl+Z or eat the redo history.
    Editor editor;
    editor.resize(400, 300);
    editor.setWordWrap(true);
    editor.show();
    editor.setPlainText("first line\nsecond");
    QTest::qWait(20);
    editor.moveCursor(QTextCursor::Start);
    QStringList states{editor.toPlainText()};
    QTest::keyClick(&editor, Qt::Key_Tab);
    QTest::qWait(20);
    states << editor.toPlainText();
    QTest::keyClick(&editor, Qt::Key_Tab);
    QTest::qWait(20);
    states << editor.toPlainText();
    editor.moveCursor(QTextCursor::EndOfBlock);
    QTest::keyClick(&editor, Qt::Key_Return);
    QTest::qWait(20);
    states << editor.toPlainText();
    double space = QFontMetricsF(editor.font()).horizontalAdvance(' ');
    for (int i = states.size() - 2; i >= 0; --i)
    {
        QTest::keyClick(&editor, Qt::Key_Z, Qt::ControlModifier);
        QTest::qWait(20);
        QCOMPARE(editor.toPlainText(), states[i]);
    }
    QVERIFY(editor.document()->isRedoAvailable());
    for (int i = 1; i < states.size(); ++i)
    {
        QTest::keyClick(&editor, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
        QTest::qWait(20);
        QCOMPARE(editor.toPlainText(), states[i]);
    }
    // Margins match the text again after the round trip.
    QTRY_VERIFY(qAbs(editor.document()->firstBlock().blockFormat().leftMargin() - 8 * space) < 0.5);
}

void Tests::inverseSearchWord()
{
    // SyncTeX reports \end{frame} (line 7) for every word of a beamer frame.
    Editor editor;
    editor.setPlainText("\\begin{frame}{Intro}\n"
                        "    \\centering Placeholder for ``the part''.\n"
                        "    Second part here, with the part again.\n"
                        "\\end{frame}\n"
                        "\\begin{frame}\n"
                        "    the part\n"
                        "\\end{frame}\n");
    auto at = [&] { return std::pair(editor.textCursor().blockNumber() + 1, editor.textCursor().positionInBlock()); };
    editor.goToWord(4, {"Placeholder", "for", "\u201cthe", "part\u201d."}, 3);
    QCOMPARE(at(), std::pair(2, 37)); // "part" next to "Placeholder for the", not the later ones
    editor.goToWord(4, {"Second", "part", "here,"}, 1);
    QCOMPARE(at(), std::pair(3, 11));
    editor.goToWord(4, {"centering"}, 0); // command names are not text
    QCOMPARE(at(), std::pair(4, 0));
    editor.goToWord(7, {"the", "part"}, 1); // only inside the frame SyncTeX named
    QCOMPARE(at(), std::pair(6, 8));
    editor.goToWord(4, {}, -1);
    QCOMPARE(at(), std::pair(4, 0));
}

void Tests::sessionRestore()
{
    QTemporaryDir dir;
    write(dir.filePath("a.tex"), "first file\nsecond line\n");
    write(dir.filePath("b.tex"), "other");
    QVariantMap session;
    {
        Window window;
        QVERIFY(window.openSource(dir.filePath("a.tex")));
        auto cursor = window.currentEditor()->textCursor();
        cursor.setPosition(14);
        window.currentEditor()->setTextCursor(cursor);
        QVERIFY(window.openSource(dir.filePath("b.tex")));
        QVERIFY(window.openSource(dir.filePath("a.tex"))); // switches back to the open tab
        session = window.session();
        QCOMPARE(window.recentFiles().first(), QFileInfo(dir.filePath("a.tex")).absoluteFilePath());
        QCOMPARE(window.recentFiles().size(), 2);
    }
    QFile::remove(dir.filePath("b.tex")); // a file deleted since is skipped
    write(dir.filePath("c.tex"), "c");
    session["files"] = session["files"].toStringList() << dir.filePath("c.tex");
    Window window;
    window.restoreSession(session);
    auto *tabs = window.findChild<QTabWidget *>("editorTabs");
    QCOMPARE(tabs->count(), 2);
    QCOMPARE(window.currentEditor()->property("path").toString(), QFileInfo(dir.filePath("a.tex")).absoluteFilePath());
    QCOMPARE(window.currentEditor()->textCursor().position(), 14);
}

void Tests::projectReferences()
{
    // Only the root is open; labels and keys come from the files it includes.
    QTemporaryDir dir;
    QVERIFY(QDir(dir.path()).mkpath("sections") && QDir(dir.path()).mkpath("refs"));
    write(dir.filePath("main.tex"), "\\documentclass{article}\n\\addbibresource{refs/lib.bib}\n\\begin{document}\n"
                                    "\\input{sections/one}\n% \\input{ghost}\n\\end{document}\n");
    write(dir.filePath("sections/one.tex"), "\\section{One}\\label{sec:one}\n\\include{sections/two}\n");
    write(dir.filePath("sections/two.tex"), "\\label{sec:two}\n");
    write(dir.filePath("ghost.tex"), "\\label{sec:ghost}\n");
    write(dir.filePath("refs/lib.bib"), "@article{knuth84,\n  title={Literate programming}\n}\n");
    Window window;
    window.show();
    QVERIFY(window.openSource(dir.filePath("main.tex")));
    auto *editor = window.currentEditor();
    auto *completer = editor->findChild<QCompleter *>();
    auto offered = [&](const QString &text)
    {
        editor->moveCursor(QTextCursor::End);
        editor->insertPlainText(text);
        QTest::keyClick(editor, Qt::Key_Space, Qt::ControlModifier);
        return static_cast<QStringListModel *>(completer->model())->stringList();
    };
    QStringList labels = offered("\\ref{");
    QVERIFY(labels.contains("sec:one") && labels.contains("sec:two"));
    QVERIFY(!labels.contains("sec:ghost")); // commented out
    QVERIFY(offered("}\n\\cite{").contains("knuth84"));
}

void Tests::mathAndImagePreview()
{
    Editor editor;
    editor.setPlainText("Cost \\$5 and $x^2$ or \\(a+b\\) and $$c$$.\n"
                        "\\begin{align*}\n  a &= b \\\\[2pt]\n  c &= d\n\\end{align*}\n"
                        "Text \\[ \\int f \\] end % $not$\n");
    auto at = [&](int line, int column) { return editor.document()->findBlockByNumber(line - 1).position() + column; };
    QCOMPARE(editor.mathAt(at(1, 2)), QString());
    QCOMPARE(editor.mathAt(at(1, 15)), "$x^2$");
    QCOMPARE(editor.mathAt(at(1, 25)), "\\(a+b\\)");
    QCOMPARE(editor.mathAt(at(1, 37)), "\\[c\\]");
    QCOMPARE(editor.mathAt(at(4, 3)), "\\begin{align*}\n  a &= b \\\\[2pt]\n  c &= d\n\\end{align*}");
    QCOMPARE(editor.mathAt(at(6, 9)), "\\[ \\int f \\]");
    QCOMPARE(editor.mathAt(at(6, 20)), QString());
    QCOMPARE(editor.mathAt(at(6, 27)), QString()); // in a comment
    // Figures resolve through \graphicspath; bitmaps need no rendering.
    QTemporaryDir dir;
    QVERIFY(QDir(dir.path()).mkpath("figs"));
    QImage(40, 20, QImage::Format_RGB32).save(dir.filePath("figs/plot.png"));
    write(dir.filePath("main.tex"), "\\graphicspath{{figs/}}\n\\includegraphics[width=3cm]{plot}\n");
    Window window;
    QVERIFY(window.openSource(dir.filePath("main.tex")));
    auto *source = window.currentEditor();
    QCOMPARE(source->imageAt(source->document()->findBlockByNumber(1).position() + 30), QDir::cleanPath(dir.filePath("figs/plot.png")));
    QPixmap figure = source->preview(source->document()->findBlockByNumber(1).position() + 30);
    QCOMPARE(figure.deviceIndependentSize(), QSizeF(40, 20));
    QCOMPARE(figure.devicePixelRatio(), source->devicePixelRatioF()); // drawn 1:1 on screen pixels, not blurred
    if (QStandardPaths::findExecutable("pdflatex").isEmpty() || QStandardPaths::findExecutable("pdftocairo").isEmpty())
        QSKIP("pdflatex or pdftocairo is not installed");
    QSignalSpy ready(&editor, &Editor::previewReady);
    QVERIFY(editor.preview(at(1, 15)).isNull()); // renders in the background
    QTRY_COMPARE_WITH_TIMEOUT(ready.size(), 1, 20000);
    QPixmap formula = editor.preview(at(1, 15));
    QVERIFY(!formula.isNull());
    QCOMPARE(formula.devicePixelRatio(), editor.devicePixelRatioF());
}

void Tests::presentation()
{
    QTemporaryDir dir;
    QString path = dir.filePath("slides.pdf");
    {
        QPdfWriter writer(path);
        writer.setPageSize(QPageSize(QSizeF(160, 90), QPageSize::Millimeter));
        QPainter painter(&writer);
        writer.newPage(); writer.newPage();
    }
    PdfView viewer;
    viewer.resize(800, 600);
    viewer.setPresentation(true);
    viewer.goToPage(2); // before loading, as Window::present does
    QSignalSpy loaded(&viewer, &PdfView::documentReady);
    viewer.show();
    QVERIFY(QTest::qWaitForWindowExposed(&viewer));
    viewer.open(path);
    QTRY_COMPARE_WITH_TIMEOUT(loaded.size(), 1, 5000);
    QCOMPARE(viewer.pageCount(), 3);
    QCOMPARE(viewer.currentPage(), 2);
    QCOMPARE(viewer.verticalScrollBar()->value(), viewer.viewport()->height()); // one screen per page
    // The pages before and after are rendered ahead, so stepping never shows a blank page.
    QTRY_VERIFY_WITH_TIMEOUT(viewer.renderingIdle() && viewer.cachedTiles() == 3, 5000);
    QTest::keyClick(&viewer, Qt::Key_Right);
    QCOMPARE(viewer.currentPage(), 3);
    QTest::keyClick(&viewer, Qt::Key_Space);
    QCOMPARE(viewer.currentPage(), 3); // stays on the last page
    QTest::keyClick(&viewer, Qt::Key_2); // a number and Enter
    QTest::keyClick(&viewer, Qt::Key_Return);
    QCOMPARE(viewer.currentPage(), 2);
    const auto centre = [&] { return viewer.viewport()->grab().toImage().pixelColor(viewer.viewport()->rect().center()); };
    QTRY_COMPARE(centre(), QColor(Qt::white));
    QTest::keyClick(&viewer, Qt::Key_B);
    QCOMPARE(centre(), QColor(Qt::black));
    QTest::keyClick(&viewer, Qt::Key_Space); // back, on the same slide
    QCOMPARE(centre(), QColor(Qt::white));
    QCOMPARE(viewer.currentPage(), 2);
    QTest::keyClick(&viewer, Qt::Key_Space);
    QCOMPARE(viewer.currentPage(), 3);
    QTest::mouseClick(viewer.viewport(), Qt::LeftButton);
    QCOMPARE(viewer.currentPage(), 3);
    QTest::keyClick(&viewer, Qt::Key_Home);
    QCOMPARE(viewer.currentPage(), 1);
    QWheelEvent down(QPointF(100, 100), viewer.mapToGlobal(QPointF(100, 100)), {}, QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(viewer.viewport(), &down);
    QCOMPARE(viewer.currentPage(), 2);
    QTest::keyClick(&viewer, Qt::Key_Escape);
    QVERIFY(!viewer.isVisible());
}

void Tests::syntaxColors()
{
    Editor editor;
    editor.setPlainText("\\begin{align}\n"                      // 1
                        "  a &= \\text{if} b % note\n"            // 2
                        "\\end{align}\n"                          // 3
                        "\\section{Title}\\label{key} $x$ \\$\n"   // 4
                        "\\begin{verbatim}\n"                     // 5
                        "\\raw{ $ % \n"                           // 6
                        "\\end{verbatim} \\includegraphics[width=1cm]{fig}\n"); // 7
    auto color = [&](int line, int column)
    {
        auto block = editor.document()->findBlockByNumber(line - 1);
        for (const auto &range : block.layout()->formats())
            if (column >= range.start && column < range.start + range.length) return range.format.foreground().color().name().toUpper();
        return QString("plain");
    };
    auto bold = [&](int line, int column)
    {
        for (const auto &range : editor.document()->findBlockByNumber(line - 1).layout()->formats())
            if (column >= range.start && column < range.start + range.length) return range.format.fontWeight() == QFont::Bold;
        return false;
    };
    QCOMPARE(color(1, 1), themeColor("#B294BB").name().toUpper());   // \begin
    QCOMPARE(color(1, 8), themeColor("#7DC4B4").name().toUpper());   // align
    QCOMPARE(color(1, 6), themeColor("#C8B466").name().toUpper());   // { at depth 0
    QCOMPARE(color(2, 2), themeColor("#A8C98A").name().toUpper());   // math continues on the next line
    QCOMPARE(color(2, 4), themeColor("#CDB483").name().toUpper());   // &
    QCOMPARE(color(2, 13), "plain");    // \text{if} is text inside math
    QCOMPARE(color(2, 19), themeColor("#6F9080").name().toUpper());  // comment
    QCOMPARE(color(3, 6), themeColor("#7DC4B4").name().toUpper());   // \end{align} ends math
    QCOMPARE(color(4, 2), themeColor("#DCDCAA").name().toUpper());   // \section: bold, heading colour
    QVERIFY(bold(4, 2) && !bold(4, 10));
    QCOMPARE(color(4, 10), "plain");    // heading text stays plain
    QCOMPARE(color(4, 22), "plain");    // label key stays plain
    QCOMPARE(color(4, 28), themeColor("#A8C98A").name().toUpper());  // $x$
    QCOMPARE(color(4, 31), themeColor("#7FA8C9").name().toUpper());  // \$ is an escape, not math
    QCOMPARE(color(6, 1), "plain");     // verbatim stays raw: no command, math or comment
    QCOMPARE(color(6, 9), "plain");
    QCOMPARE(color(7, 6), themeColor("#7DC4B4").name().toUpper());   // \end{verbatim} itself
    QCOMPARE(color(7, 43), "plain");    // the file after [width=1cm]
    editor.setPlainText("text \\"); // a backslash being typed at the end of a line once hung the scan
    QCOMPARE(color(1, 5), "plain");    // A stray { colours only its paragraph: the blank line resets the depth.
    editor.setPlainText("{ open\n\n{x}");
    QCOMPARE(color(3, 0), themeColor("#C8B466").name().toUpper());
    QCOMPARE(editor.document()->findBlockByNumber(2).userState() & 0xFF, 0);
    // The hover popup is a window of its own; it hides with its tab.
    QStackedWidget tabs;
    auto *other = new Editor;
    auto *first = new Editor;
    tabs.addWidget(first);
    tabs.addWidget(other);
    tabs.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tabs));
    auto *popup = first->findChild<QLabel *>("preview");
    popup->show();
    tabs.setCurrentWidget(other);
    QVERIFY(!popup->isVisible());
}

void Tests::explorerOperations()
{
    QTemporaryDir dir;
    // The trash goes to a folder of the test, never the user's.
    QVERIFY(QDir(dir.path()).mkpath("data"));
    QByteArray dataHome = qgetenv("XDG_DATA_HOME");
    qputenv("XDG_DATA_HOME", dir.filePath("data").toUtf8());
    auto restore = qScopeGuard([dataHome] { if (dataHome.isEmpty()) qunsetenv("XDG_DATA_HOME"); else qputenv("XDG_DATA_HOME", dataHome); });
    QString root = QDir::cleanPath(dir.path());
    Window window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.openWorkspace(root);
    auto *model = static_cast<QFileSystemModel *>(window.filesView()->model());
    auto inlineEditor = [&] { return window.filesView()->findChild<QLineEdit *>(); };
    // New file: named inline with the extension left out of the selection, then opened.
    QString created = window.newEntry(root, false);
    QCOMPARE(created, root + "/untitled.tex");
    QTRY_VERIFY(inlineEditor() && inlineEditor()->isVisible());
    QTRY_COMPARE(inlineEditor()->selectedText(), "untitled");
    inlineEditor()->setText("chapter.tex");
    QTest::keyClick(inlineEditor(), Qt::Key_Return);
    QTRY_VERIFY(QFileInfo::exists(root + "/chapter.tex") && !QFileInfo::exists(created));
    QCOMPARE(window.currentEditor()->property("path").toString(), root + "/chapter.tex");
    // Renaming an open file moves its tab along.
    QVERIFY(model->setData(model->index(root + "/chapter.tex"), "intro.tex"));
    QCOMPARE(window.currentEditor()->property("path").toString(), root + "/intro.tex");
    // Typing the extension as well does not give it twice.
    window.newEntry(root, false);
    QTRY_VERIFY(inlineEditor() && inlineEditor()->isVisible());
    QTRY_COMPARE(inlineEditor()->selectedText(), "untitled");
    inlineEditor()->insert("note.tex");
    QTest::keyClick(inlineEditor(), Qt::Key_Return);
    QTRY_VERIFY(QFileInfo::exists(root + "/note.tex"));
    QVERIFY(!QFileInfo::exists(root + "/note.tex.tex"));
    window.closeTab(window.m_tabs->currentIndex());
    // Escape takes back what was just created.
    for (bool isFolder : {false, true})
    {
        const QString cancelled = window.newEntry(root, isFolder);
        QTRY_VERIFY(inlineEditor() && inlineEditor()->isVisible());
        QVERIFY(QFileInfo::exists(cancelled));
        QTest::keyClick(inlineEditor(), Qt::Key_Escape);
        QTRY_VERIFY(!QFileInfo::exists(cancelled));
        QTRY_VERIFY(!inlineEditor());
    }
    // A new folder; renaming it moves the tabs of the files inside.
    QString folder = window.newEntry(root, true);
    QCOMPARE(folder, root + "/New Folder");
    QTRY_VERIFY(inlineEditor() && inlineEditor()->isVisible());
    QTest::keyClick(inlineEditor(), Qt::Key_Return);
    write(folder + "/part.tex", "x");
    QVERIFY(window.openSource(folder + "/part.tex"));
    QVERIFY(model->setData(model->index(folder), "parts"));
    QCOMPARE(window.currentEditor()->property("path").toString(), root + "/parts/part.tex");
    // Delete moves to the trash; unmodified tabs close, a tab with unsaved edits stays.
    window.currentEditor()->insertPlainText("unsaved ");
    auto *tabs = window.findChild<QTabWidget *>("editorTabs");
    QCOMPARE(tabs->count(), 2);
    QVERIFY(window.deleteEntry(root + "/intro.tex", false));
    QCOMPARE(tabs->count(), 1);
    QVERIFY(window.deleteEntry(root + "/parts", false));
    QCOMPARE(tabs->count(), 1);
    QCOMPARE(window.currentEditor()->property("path").toString(), root + "/parts/part.tex");
    QVERIFY(!QFileInfo::exists(root + "/intro.tex") && !QFileInfo::exists(root + "/parts"));
    QCOMPARE(QDir(dir.filePath("data/Trash/files")).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).size(), 2);
    QVERIFY(!window.deleteEntry(root, false)); // never the workspace itself
}

void Tests::buildOnSave()
{
    if (QStandardPaths::findExecutable("latexmk").isEmpty()) QSKIP("latexmk is not installed");
    QTemporaryDir dir;
    write(dir.filePath("main.tex"), "\\documentclass{article}\n\\begin{document}\nHi\n\\end{document}\n");
    write(dir.filePath("refs.bib"), "@misc{a, title={A}}\n");
    Window window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.setBuildOnSave(true);
    QAction *save = nullptr;
    for (auto *action : window.actions()) if (action->text() == "Save") save = action;
    QVERIFY(save);
    auto status = [&] (const QString &text)
    {
        const auto labels = window.findChildren<QLabel *>();
        return std::any_of(labels.cbegin(), labels.cend(), [&](QLabel *label) { return label->text() == text; });
    };
    auto edit = [&](const QString &path)
    {
        QVERIFY(window.openSource(path));
        window.currentEditor()->moveCursor(QTextCursor::End);
        window.currentEditor()->insertPlainText("%\n");
        save->trigger();
    };
    // A .bib never builds itself; with nothing built yet there is nothing to rebuild.
    edit(dir.filePath("refs.bib"));
    QVERIFY(status("Open the main .tex file and press F5 to build."));
    edit(dir.filePath("main.tex"));
    QVERIFY(status("Building…"));
    QTRY_VERIFY_WITH_TIMEOUT(!status("Building…"), 60000);
    QVERIFY(QFileInfo::exists(dir.filePath(".folitex-build/main.pdf")));
    // Saving the .bib now rebuilds main.tex.
    edit(dir.filePath("refs.bib"));
    QVERIFY(status("Building…"));
    QTRY_VERIFY_WITH_TIMEOUT(!status("Building…"), 60000);
}

void Tests::buildSavesAuxiliaryTabs()
{
    QTemporaryDir dir;
    const QString mainPath = dir.filePath("main.tex");
    const QString styPath = dir.filePath("custom.sty");
    const QString bibPath = dir.filePath("refs.bib");

    write(mainPath, "\\documentclass{article}\n\\usepackage{custom}\n\\bibliography{refs}\n\\begin{document}\nHi\n\\end{document}\n");
    write(styPath, "% original sty\n");
    write(bibPath, "% original bib\n");

    QCOMPARE(BuildRunner::rootFile(styPath), mainPath);
    QCOMPARE(BuildRunner::rootFile(bibPath), mainPath);

    Window window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QVERIFY(window.openSource(mainPath));
    QVERIFY(window.openSource(styPath));
    auto *styEditor = window.currentEditor();
    styEditor->insertPlainText("% edit in sty\n");
    QVERIFY(styEditor->document()->isModified());

    QVERIFY(window.openSource(bibPath));
    auto *bibEditor = window.currentEditor();
    bibEditor->insertPlainText("% edit in bib\n");
    QVERIFY(bibEditor->document()->isModified());

    // Switch back to main.tex
    QVERIFY(window.openSource(mainPath));

    window.build();
    if (window.m_runner.running()) window.m_runner.stop();

    // Verify both auxiliary tabs were saved
    QVERIFY(!styEditor->document()->isModified());
    QVERIFY(!bibEditor->document()->isModified());

    QFile styFile(styPath);
    QVERIFY(styFile.open(QIODevice::ReadOnly));
    QVERIFY(QString::fromUtf8(styFile.readAll()).contains("edit in sty"));

    QFile bibFile(bibPath);
    QVERIFY(bibFile.open(QIODevice::ReadOnly));
    QVERIFY(QString::fromUtf8(bibFile.readAll()).contains("edit in bib"));
}

void Tests::folding()
{
    Editor editor;
    editor.resize(500, 400);
    editor.show();
    editor.setPlainText("\\section{One}\n"                 // 1
                        "\\begin{itemize} % \\end{itemize}\n" // 2: the comment does not close it
                        "  \\item a\n"                       // 3
                        "  \\begin{itemize}\\item x\\end{itemize}\n" // 4: closed on its line
                        "\\end{itemize}\n"                   // 5
                        "\n"                                 // 6
                        "\\subsection{Sub}\n"                // 7
                        "text\n"                             // 8
                        "\n"                                 // 9
                        "\\section{Two}\n"                   // 10
                        "end\n");                            // 11
    auto line = [&](int number) { return editor.document()->findBlockByNumber(number - 1); };
    // foldEnd() gives 0-based block numbers: line 4 is block 3.
    QCOMPARE(editor.foldEnd(line(2)), 3);  // through the line before \end, which stays visible
    QCOMPARE(editor.foldEnd(line(4)), -1);
    QCOMPARE(editor.foldEnd(line(1)), 7);  // the section ends before \section{Two}, blank lines stay
    QCOMPARE(editor.foldEnd(line(7)), 7);  // ...and \subsection{Sub} at its text
    QCOMPARE(editor.foldEnd(line(8)), -1);
    QVERIFY(editor.toggleFold(0)); // block numbers are 0-based: line 1
    QVERIFY(editor.isFolded(0));
    for (int number = 2; number <= 8; ++number) QVERIFY(!line(number).isVisible());
    QVERIFY(line(9).isVisible() && line(10).isVisible());
    QVERIFY(!editor.document()->isModified() && !editor.document()->isUndoAvailable()); // not an edit
    QCOMPARE(editor.toPlainText().count('\n'), 11); // the text is untouched
    // Moving the cursor into folded lines (find, go to line) unfolds them.
    editor.goToLine(3);
    QVERIFY(line(3).isVisible() && !editor.isFolded(0));
    // Fold at the cursor picks the innermost range; unfold all restores everything.
    editor.foldAtCursor();
    QVERIFY(editor.isFolded(1) && !line(3).isVisible() && line(5).isVisible());
    QCOMPARE(editor.textCursor().blockNumber(), 1); // the cursor leaves the hidden lines
    editor.toggleFold(0);
    editor.unfoldAll();
    for (int number = 1; number <= 11; ++number) QVERIFY(line(number).isVisible());
    // Hidden lines whose first line was edited away still unfold from the line above.
    editor.toggleFold(1);
    QTextCursor cursor(line(2));
    cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    cursor.insertText("plain");
    QVERIFY(editor.isFolded(1));
    QVERIFY(editor.toggleFold(1) && line(3).isVisible());
}

void Tests::fontThemeAndTemplates()
{
    Window window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *first = window.currentEditor();
    QFont font("Monospace");
    font.setPointSizeF(15);
    window.setEditorFont(font);
    QCOMPARE(first->font().pointSizeF(), 15.0);
    QCOMPARE(first->tabStopDistance(), QFontMetricsF(first->font()).horizontalAdvance(' ') * 4);
    // Ctrl+wheel resizes the text in every editor, new ones included.
    QPointF middle(100, 100);
    QWheelEvent zoom(middle, first->viewport()->mapToGlobal(middle), {}, QPoint(0, 240), Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(first->viewport(), &zoom);
    QCOMPARE(window.editorFont().pointSizeF(), 17.0);
    // Templates open as a new modified document with the first placeholder selected.
    const auto templates = Window::builtinTemplates();
    auto beamer = std::find_if(templates.cbegin(), templates.cend(), [](const auto &entry) { return entry.first == "Beamer presentation"; });
    QVERIFY(beamer != templates.cend());
    auto *editor = window.newFromTemplate(beamer->second);
    QCOMPARE(editor->font().pointSizeF(), 17.0);
    QVERIFY(editor->toPlainText().startsWith("\\documentclass{beamer}"));
    QVERIFY(!editor->toPlainText().contains(QChar(0x2022)));
    QVERIFY(editor->document()->isModified());
    QVERIFY(editor->textCursor().block().text().startsWith("\\title{"));
    for (const auto &[name, text] : templates)
        QVERIFY2(text.contains("\\begin{document}") && text.endsWith("\\end{document}\n"), qPrintable(name));
    // Tokens resolve per theme; colours that are not tokens pass through.
    QCOMPARE(themeColor("#0E1514"), QColor("#1C1C1E"));
    QCOMPARE(themeColor("#123456"), QColor("#123456"));
    setLightTheme(true);
    auto reset = qScopeGuard([] { setLightTheme(false); });
    QCOMPARE(themeColor("#0e1514"), QColor("#FFFFFF"));
    QCOMPARE(themed("a { background:#0E1514; color:#dde4e2; }"), "a { background:#FFFFFF; color:#1D1D1F; }");
    // Each colour in the text is resolved exactly once.
    QCOMPARE(themed("#324B48 #CCE8E4"), "#E2E2E6 #1D1D1F");
    // Every colour in the sources is a token (or a resolved value): an unmapped background stays
    // dark under text that turned dark, as the command palette once did.
    QSet<QString> known;
    QFile map(SOURCE_DIR "/src/editor.cpp");
    QVERIFY(map.open(QIODevice::ReadOnly));
    auto rows = QRegularExpression(R"rx(\{"(#[0-9A-F]{6})", \{"(#[0-9A-F]{6})", "(#[0-9A-F]{6})"\}\})rx").globalMatch(QString::fromUtf8(map.readAll()));
    while (rows.hasNext()) { auto row = rows.next(); known << row.captured(1) << row.captured(2) << row.captured(3); }
    QVERIFY(known.size() > 40);
    for (const QString &name : QDir(SOURCE_DIR "/src").entryList({"*.cpp"})) // SVG resources carry fixed colours and bypass the map
    {
        QFile source(QString(SOURCE_DIR "/src/") + name);
        QVERIFY(source.open(QIODevice::ReadOnly));
        auto colours = QRegularExpression("#[0-9A-Fa-f]{6}\\b").globalMatch(QString::fromUtf8(source.readAll()));
        while (colours.hasNext())
        {
            const QString colour = colours.next().captured().toUpper();
            QVERIFY2(known.contains(colour), qPrintable(name + " uses " + colour + ", which is not a colour token"));
        }
    }
}

void Tests::continueList()
{
    Editor editor;
    auto enter = [&] { QTest::keyClick(&editor, Qt::Key_Return); };
    editor.setPlainText("\\begin{itemize}\n  \\item first");
    editor.moveCursor(QTextCursor::End);
    enter();
    QTest::keyClicks(&editor, "second");
    QCOMPARE(editor.toPlainText(), "\\begin{itemize}\n  \\item first\n  \\item second");
    // From the continuation line of a long item, and with \task (tasks package).
    editor.setPlainText("\\begin{tasks}\n\\task one\n    more of one");
    editor.moveCursor(QTextCursor::End);
    enter();
    QCOMPARE(editor.toPlainText(), "\\begin{tasks}\n\\task one\n    more of one\n\\task ");
    // Nested lists: after an inner list, the outer list continues.
    editor.setPlainText("\\begin{enumerate}\n  \\item outer\n    \\begin{itemize}\n      \\item inner\n    \\end{itemize}\n    rest of outer");
    editor.moveCursor(QTextCursor::End);
    enter();
    QVERIFY(editor.toPlainText().endsWith("rest of outer\n  \\item "));
    // Inside the inner list it continues the inner one.
    editor.setPlainText("\\begin{enumerate}\n  \\item outer\n    \\begin{itemize}\n      \\item inner");
    editor.moveCursor(QTextCursor::End);
    enter();
    QVERIFY(editor.toPlainText().endsWith("\\item inner\n      \\item "));
    // An environment opened and closed on the item's own line does not hide that item.
    editor.setPlainText("\\begin{itemize}\n  \\item see \\begin{math}x\\end{math}");
    editor.moveCursor(QTextCursor::End);
    enter();
    QVERIFY(editor.toPlainText().endsWith("\\end{math}\n  \\item "));
    // A commented-out \end does not close the list.
    editor.setPlainText("\\begin{itemize}\n  \\item one\n  % \\end{itemize}\n  more");
    editor.moveCursor(QTextCursor::End);
    enter();
    QVERIFY(editor.toPlainText().endsWith("more\n  \\item "));
    // Right after \begin{itemize}: its first item, one level deeper.
    editor.setPlainText("  \\begin{itemize}");
    editor.moveCursor(QTextCursor::End);
    enter();
    QCOMPARE(editor.toPlainText(), "  \\begin{itemize}\n      \\item \n  \\end{itemize}");
    // Outside a list it is a plain newline that keeps the indentation (no U+2028).
    editor.setPlainText("\\begin{center}\n  text");
    editor.moveCursor(QTextCursor::End);
    enter();
    QCOMPARE(editor.toPlainText(), "\\begin{center}\n  text\n  ");
}

void Tests::tabIndent()
{
    Editor editor;
    editor.setPlainText("a\n  b\n\nc");
    editor.moveCursor(QTextCursor::Start);
    editor.moveCursor(QTextCursor::End, QTextCursor::KeepAnchor);
    QTest::keyClick(&editor, Qt::Key_Tab);
    QCOMPARE(editor.toPlainText(), "    a\n      b\n\n    c"); // empty lines stay empty
    QVERIFY(editor.textCursor().hasSelection());
    QTest::keyClick(&editor, Qt::Key_Backtab, Qt::ShiftModifier);
    QCOMPARE(editor.toPlainText(), "a\n  b\n\nc");
    QTest::keyClick(&editor, Qt::Key_Backtab, Qt::ShiftModifier);
    QCOMPARE(editor.toPlainText(), "a\nb\n\nc");
    editor.undo();
    QCOMPARE(editor.toPlainText(), "a\n  b\n\nc"); // one undo step per Shift+Tab
    // Caret only: Tab pads to the next multiple of four, Shift+Tab outdents the line.
    editor.setPlainText("ab");
    editor.moveCursor(QTextCursor::End);
    QTest::keyClick(&editor, Qt::Key_Tab);
    QCOMPARE(editor.toPlainText(), "ab  ");
    editor.setPlainText("\t\tx");
    editor.moveCursor(QTextCursor::End);
    QTest::keyClick(&editor, Qt::Key_Backtab, Qt::ShiftModifier);
    QCOMPARE(editor.toPlainText(), "\tx");
    QCOMPARE(editor.textCursor().positionInBlock(), 2);
}

void Tests::findReplace()
{
    Editor editor;
    editor.setPlainText("foo bar Foo baz foo");
    QVERIFY(editor.findText("foo"));
    QCOMPARE(editor.textCursor().selectionStart(), 0);
    QVERIFY(editor.replaceNext("foo", "x"));
    QCOMPARE(editor.toPlainText(), "x bar Foo baz foo");
    QCOMPARE(editor.textCursor().selectionStart(), 6); // next match selected, case-insensitive
    QVERIFY(editor.findText("foo", QTextDocument::FindBackward)); // wraps backwards to the last match
    QCOMPARE(editor.textCursor().selectionStart(), 14);
    QCOMPARE(editor.replaceAll("foo", "foofoo"), 2);
    QCOMPARE(editor.toPlainText(), "x bar foofoo baz foofoo");
    editor.undo();
    QCOMPARE(editor.toPlainText(), "x bar Foo baz foo");
    QVERIFY(!editor.findText("absent"));
    editor.moveCursor(QTextCursor::End);
    const int position = editor.textCursor().position();
    QVERIFY(!editor.findText("absent"));
    QCOMPARE(editor.textCursor().position(), position);
    editor.setPlainText("Foo foo food");
    int current = 0;
    QCOMPARE(editor.countMatches("foo", {}, &current), 3);
    QCOMPARE(current, -1);
    QCOMPARE(editor.countMatches("foo", QTextDocument::FindCaseSensitively | QTextDocument::FindWholeWords), 1);
    QVERIFY(editor.findText("foo", QTextDocument::FindCaseSensitively));
    QCOMPARE(editor.countMatches("foo", QTextDocument::FindCaseSensitively, &current), 2);
    QCOMPARE(current, 0);
    // A case-sensitive replace leaves a selected "Foo" alone.
    auto cursor = editor.textCursor();
    cursor.setPosition(0);
    cursor.setPosition(3, QTextCursor::KeepAnchor);
    editor.setTextCursor(cursor);
    editor.replaceNext("foo", "x", QTextDocument::FindCaseSensitively);
    QCOMPARE(editor.toPlainText(), "Foo foo food");

    Window window;
    window.resize(1000, 700);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.currentEditor()->setFocus();
    QTest::keyClick(window.currentEditor(), Qt::Key_H, Qt::ControlModifier);
    auto *widget = window.findChild<QWidget *>("findWidget");
    QVERIFY(widget && widget->isVisible());
    // It is a row of its own above the text and as wide, so it never covers a line.
    QTRY_VERIFY(widget->mapTo(&window, QPoint(0, widget->height())).y() <= window.currentEditor()->mapTo(&window, QPoint()).y());
    QCOMPARE(widget->width(), window.m_tabs->width());
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
    QVERIFY(!widget->isVisible());
    window.pdfView()->setFocus();
    QTest::keyClick(window.pdfView(), Qt::Key_F, Qt::ControlModifier);
    auto *pdfBar = window.findChild<QWidget *>("pdfFindBar");
    QVERIFY(pdfBar && pdfBar->isVisible() && !widget->isVisible());
}

void Tests::wordWrap()
{
    Window window;
    window.resize(900, 600);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *first = window.currentEditor();
    first->setPlainText(QString("word ").repeated(400));
    QTRY_VERIFY(first->horizontalScrollBar()->maximum() > 0);
    QAction *wrap = nullptr;
    for (auto *action : window.actions()) if (action->shortcut() == QKeySequence("Alt+Z")) wrap = action;
    QVERIFY(wrap && wrap->isCheckable());
    wrap->trigger();
    QVERIFY(window.wordWrap() && first->wordWrap());
    QTRY_COMPARE(first->horizontalScrollBar()->maximum(), 0);
    QTRY_VERIFY(first->document()->documentLayout()->documentSize().height() > 200);
    QTest::keyClick(first, Qt::Key_N, Qt::ControlModifier);
    QVERIFY(window.currentEditor() != first && window.currentEditor()->wordWrap());
    wrap->trigger();
    QVERIFY(!first->wordWrap() && !window.currentEditor()->wordWrap());
    // Ctrl+J opens the build log under the editor only, not under the PDF.
    QAction *logAction = nullptr;
    for (auto *action : window.actions()) if (action->shortcut() == QKeySequence("Ctrl+J")) logAction = action;
    QVERIFY(logAction);
    auto *log = window.findChild<QTabWidget *>("bottomPanel");
    QVERIFY(!log->isVisible()); // closed until there is something to show
    logAction->trigger();
    QTRY_VERIFY(log && log->isVisible() && log->width() > 0);
    auto *editorTabs = window.findChild<QTabWidget *>("editorTabs");
    int logLeft = log->mapTo(&window, QPoint()).x(), tabsLeft = editorTabs->mapTo(&window, QPoint()).x();
    QCOMPARE(logLeft, tabsLeft);
    QCOMPARE(log->width(), editorTabs->width());
    QVERIFY(log->mapTo(&window, QPoint()).y() > editorTabs->mapTo(&window, QPoint()).y() + editorTabs->height() - 1);
    logAction->trigger();
    // Each tab has its own close button (VS Code style), which closes that tab.
    auto *tabs = window.findChild<QTabWidget *>("editorTabs");
    int count = tabs->count();
    auto *close = tabs->tabBar()->tabButton(count - 1, QTabBar::LeftSide)->findChild<QToolButton *>();
    QVERIFY(close);
    close->click();
    QCOMPARE(tabs->count(), count - 1);

    // Wrapped lines continue under the first non-blank character.
    Editor indented;
    indented.resize(320, 400);
    indented.setWordWrap(true);
    indented.show();
    QVERIFY(QTest::qWaitForWindowExposed(&indented));
    QString text = "    " + QString("word ").repeated(40);
    indented.setPlainText(text);
    double space = QFontMetricsF(indented.font()).horizontalAdvance(' ');
    auto margin = [&](int block) { return indented.document()->findBlockByNumber(block).blockFormat().leftMargin(); };
    QTRY_VERIFY(qAbs(margin(0) - 4 * space) < 0.5);
    QTRY_VERIFY(indented.document()->firstBlock().layout()->lineCount() > 1);
    auto *layout = indented.document()->firstBlock().layout();
    QVERIFY(qAbs(layout->lineAt(1).x() - layout->lineAt(0).x() - 4 * space) < 0.5);
    QCOMPARE(indented.toPlainText(), text);
    QVERIFY(!indented.document()->isModified());
    QVERIFY(!indented.document()->isUndoAvailable());
    indented.moveCursor(QTextCursor::End);
    QTest::keyClick(&indented, Qt::Key_Return); // auto-indent keeps four spaces
    QTest::keyClicks(&indented, "  x");
    QTRY_VERIFY(qAbs(margin(1) - 6 * space) < 0.5);
    while (indented.document()->isUndoAvailable()) indented.undo();
    QCOMPARE(indented.toPlainText(), text);
    QTRY_VERIFY(qAbs(margin(0) - 4 * space) < 0.5);
    QVERIFY(!indented.document()->isModified());
}

void Tests::kineticScroll()
{
    Editor editor;
    editor.resize(600, 300);
    editor.setPlainText(QString("test line\n").repeated(2000));
    editor.show();
    QTest::qWait(30);
    auto *bar = editor.verticalScrollBar();
    auto send = [&](QPoint pixels, Qt::ScrollPhase phase, ulong time)
    {
        QWheelEvent event(QPointF(30, 30), QPointF(30, 30), pixels, QPoint(), Qt::NoButton, Qt::NoModifier, phase, false);
        event.setTimestamp(time);
        QApplication::sendEvent(editor.viewport(), &event);
    };
    // A quick flick: five 20 px steps 10 ms apart, fingers lifted right after.
    send({}, Qt::ScrollBegin, 1000);
    for (int i = 0; i < 5; ++i) send(QPoint(0, -20), Qt::ScrollUpdate, 1010 + 10 * i);
    QCOMPARE(bar->value(), 100);
    send({}, Qt::ScrollEnd, 1058);
    QTRY_VERIFY_WITH_TIMEOUT(bar->value() > 300, 1000);
    // Fingers rested before lifting: no inertia.
    send({}, Qt::ScrollBegin, 5000);
    int start = bar->value();
    send(QPoint(0, -20), Qt::ScrollUpdate, 5010);
    send({}, Qt::ScrollEnd, 5300);
    QTest::qWait(150);
    QCOMPARE(bar->value(), start + 20);
}

void Tests::touchpadPixels()
{
    Editor editor;
    editor.resize(600, 300);
    editor.setPlainText(QString("test line\n").repeated(500));
    editor.show();
    QTest::qWait(30);
    auto *bar = editor.verticalScrollBar();
    QVERIFY(bar->maximum() > 300);
    QWheelEvent event(QPointF(30, 30), QPointF(30, 30), QPoint(0, -17), QPoint(), Qt::NoButton,
        Qt::NoModifier, Qt::ScrollUpdate, false);
    QApplication::sendEvent(editor.viewport(), &event);
    QCOMPARE(bar->value(), 17);
}

void Tests::wheelAnimation()
{
    Editor editor;
    editor.resize(600, 300);
    editor.setPlainText(QString("test line\n").repeated(500));
    editor.show(); QTest::qWait(30);
    auto *bar = editor.verticalScrollBar();
    QWheelEvent event(QPointF(30, 30), QPointF(30, 30), QPoint(), QPoint(0, -120), Qt::NoButton,
        Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(editor.viewport(), &event);
    QCOMPARE(bar->value(), 0);
    QTest::qWait(55);
    QVERIFY(bar->value() > 0 && bar->value() < 72);
    QTRY_COMPARE_WITH_TIMEOUT(bar->value(), 72, 600);
    // Qt on Wayland sends both deltas for a wheel notch; the notch must use the wheel step, not 15 px.
    QWheelEvent wayland(QPointF(30, 30), QPointF(30, 30), QPoint(0, -15), QPoint(0, -120), Qt::NoButton,
        Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(editor.viewport(), &wayland);
    QTRY_COMPARE_WITH_TIMEOUT(bar->value(), 144, 600);
}

// A page about as high as the view used to show and hide the scroll bar for ever, leaving it blank.
void Tests::pageThatJustFits()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("one.pdf");
    {
        QPdfWriter writer(path);
        writer.setPageSize(QPageSize(QPageSize::A5));
        QPainter(&writer).drawText(QPointF(600, 800), "One page");
    }
    PdfView viewer;
    viewer.resize(560, 700);
    viewer.show();
    QSignalSpy loaded(&viewer, &PdfView::documentReady);
    viewer.open(path);
    QTRY_COMPARE_WITH_TIMEOUT(loaded.size(), 1, 5000);
    int layouts = 0;
    connect(viewer.verticalScrollBar(), &QScrollBar::rangeChanged, this, [&] { ++layouts; });
    for (int height = 700; height <= 860; ++height)
    {
        layouts = 0;
        viewer.resize(560, height);
        for (int i = 0; i < 12; ++i) QCoreApplication::processEvents();
        QVERIFY2(layouts < 6, qPrintable(QString("height %1: laid out %2 times").arg(height).arg(layouts)));
    }
}

void Tests::tiledPdf()
{
    QTemporaryDir dir;
    QString path = dir.filePath("sample.pdf");
    {
        QPdfWriter writer(path);
        writer.setResolution(72);
        QPainter painter(&writer);
        for (int i = 0; i < 8; ++i)
        {
            painter.drawText(QPointF(60, 80), QString("Page %1: Unicode and vector text.").arg(i + 1));
            if (i < 7) writer.newPage();
        }
    }
    PdfView viewer;
    viewer.resize(700, 650);
    viewer.show();
    QSignalSpy loaded(&viewer, &PdfView::documentReady);
    viewer.open(path);
    QTRY_COMPARE_WITH_TIMEOUT(loaded.size(), 1, 5000);
    QCOMPARE(viewer.pageCount(), 8);
    QTRY_VERIFY_WITH_TIMEOUT(viewer.cachedTiles() > 0, 5000);
    QVERIFY(viewer.cacheKiB() <= 32 * 1024);
    viewer.goToPage(7);
    QCOMPARE(viewer.currentPage(), 7);
    // Another width, or a while hidden, leaves the reader on the same page.
    viewer.goToPage(5);
    for (int width : {420, 900, 300, 700})
    {
        viewer.resize(width, 650);
        QTRY_COMPARE(viewer.width(), width);
        QCOMPARE(viewer.currentPage(), 5);
    }
    viewer.hide();
    viewer.resize(500, 650);
    viewer.show();
    QTRY_COMPARE(viewer.currentPage(), 5);
    viewer.resize(700, 650);
    viewer.goToPage(7);
    for (double zoom : {0.5, 1.0, 2.0, 4.0})
    {
        viewer.setZoom(zoom);
        QTest::qWait(80);
        QVERIFY(viewer.cacheKiB() <= 32 * 1024);
    }
    viewer.open(path);
    QTRY_COMPARE_WITH_TIMEOUT(loaded.size(), 2, 5000);
    QCOMPARE(viewer.pageCount(), 8);

    // Visit every page, then return to page 1: trimming keeps only pages near the view.
    viewer.setZoom(1);
    QTest::qWait(250); // the DPI change settles
    // repaint() queues the visible tiles; renderingIdle() alone is true before the first paint.
    auto show = [&](int page)
    {
        viewer.goToPage(page);
        viewer.viewport()->repaint();
        QTRY_VERIFY_WITH_TIMEOUT(viewer.renderingIdle(), 5000);
    };
    for (int page = 1; page <= 8; ++page) show(page);
    show(1);
    int full = viewer.cachedTiles();
    viewer.trimCache();
    QVERIFY2(viewer.cachedTiles() < full, qPrintable(QString("%1 tiles before, %2 after").arg(full).arg(viewer.cachedTiles())));
    QVERIFY(viewer.cachedTiles() > 0);
    // What is on screen survives: repainting needs no new render.
    quint64 requests = viewer.renderRequests();
    viewer.viewport()->repaint();
    QTest::qWait(100);
    QCOMPARE(viewer.renderRequests(), requests);
}

void Tests::darkPdfPages()
{
    QTemporaryDir dir;
    QString path = dir.filePath("dark.pdf");
    {
        QPdfWriter writer(path);
        writer.setResolution(72);
        QPainter painter(&writer);
        painter.drawText(QPointF(60, 80), "Dark pages");
    }
    PdfView viewer;
    viewer.resize(700, 650);
    viewer.show();
    QSignalSpy loaded(&viewer, &PdfView::documentReady);
    viewer.open(path);
    QTRY_COMPARE_WITH_TIMEOUT(loaded.size(), 1, 5000);
    viewer.viewport()->repaint();
    QTRY_VERIFY_WITH_TIMEOUT(viewer.renderingIdle(), 5000);
    auto paper = [&] { return viewer.viewport()->grab().toImage().pixelColor(350, 400); };
    viewer.viewport()->repaint();
    QCOMPARE(paper(), QColor(Qt::white));
    viewer.setDarkPages(true);
    QVERIFY(paper().lightness() < 60); // at once, before the page is drawn again
    viewer.viewport()->repaint();
    QTRY_VERIFY_WITH_TIMEOUT(viewer.renderingIdle(), 5000);
    QVERIFY(paper().lightness() < 60);
    viewer.setDarkPages(false);
    QCOMPARE(paper(), QColor(Qt::white));
}

// Dark pages keep the colours of figures, a document reopens where it was left, and jumps can be taken back.
void Tests::readingPdf()
{
    QTemporaryDir dir;
    const auto make = [&](const QString &name, int pages)
    {
        QPdfWriter writer(dir.filePath(name));
        writer.setPageSize(QPageSize(QPageSize::A5));
        writer.setResolution(72);
        QPainter painter(&writer);
        for (int i = 0; i < pages; ++i)
        {
            if (i) writer.newPage();
            painter.fillRect(0, 0, 420, 595, i ? Qt::white : Qt::blue);
            painter.drawText(QPointF(60, 80), QString("Page %1").arg(i + 1));
        }
        return dir.filePath(name);
    };
    const QString longer = make("long.pdf", 30), other = make("other.pdf", 3);
    Window window;
    window.resize(1400, 800);
    window.show();
    auto *viewer = window.pdfView();
    QSignalSpy loaded(viewer, &PdfView::documentReady);
    const auto open = [&](const QString &path)
    {
        loaded.clear();
        window.openPdf(path);
        return QTest::qWaitFor([&] { return loaded.size() == 1; }, 5000);
    };
    QVERIFY(open(longer));
    viewer->setDarkPages(true);
    viewer->viewport()->repaint();
    QTRY_VERIFY_WITH_TIMEOUT(viewer->renderingIdle(), 5000);
    const QColor blue = viewer->viewport()->grab().toImage().pixelColor(viewer->viewport()->width() / 2, 400);
    QVERIFY2(blue.blue() > 180 && blue.red() < 60, qPrintable(blue.name()));

    auto *box = window.findChild<QSpinBox *>("pageBox");
    QVERIFY(box);
    viewer->setZoom(1.5);
    viewer->goToPage(17);
    QCOMPARE(viewer->currentPage(), 17);
    QVERIFY(open(other));
    QCOMPARE(viewer->currentPage(), 1);
    QCOMPARE(box->value(), 1);
    QCOMPARE(viewer->zoom(), 1.0);
    QVERIFY(open(longer));
    QCOMPARE(viewer->currentPage(), 17);
    QCOMPARE(box->value(), 17);
    QCOMPARE(viewer->zoom(), 1.5); // each document its own
    viewer->fitWidth();
    auto *pane = window.m_pdfPane;
    for (int i = 0; i < 2; ++i)
    {
        pane->hide();
        QTest::qWait(20);
        pane->show();
        QTest::qWait(20);
        QCOMPARE(viewer->currentPage(), 17);
    }

    // Zooming keeps the middle of the page in the middle.
    viewer->setZoom(2);
    auto *across = viewer->horizontalScrollBar();
    QVERIFY(across->maximum() > 0);
    QVERIFY(std::abs(across->value() - across->maximum() / 2) <= 1);
    viewer->fitWidth();
    QCOMPARE(viewer->currentPage(), 17);
    // A copy of the PDF where the user wants it.
    const QString copy = dir.filePath("handed-in.pdf");
    window.savePdf(copy);
    QFile first(longer), second(copy);
    QVERIFY(first.open(QIODevice::ReadOnly) && second.open(QIODevice::ReadOnly));
    QCOMPARE(second.readAll(), first.readAll());

    // The page box: the whole number, on Enter; too large means the last page; Escape means no.
    const auto enter = [&](const QString &text, Qt::Key key)
    {
        box->setFocus();
        box->selectAll();
        QTest::keyClicks(box, text);
        QTest::keyClick(box, key);
    };
    enter("25", Qt::Key_Return);
    QCOMPARE(viewer->currentPage(), 25);
    enter("999", Qt::Key_Return);
    QCOMPARE(viewer->currentPage(), 30);
    enter("4", Qt::Key_Escape);
    QCOMPARE(viewer->currentPage(), 30);
    QCOMPARE(box->text(), "30");
    QVERIFY(viewer->goBack());
    QCOMPARE(viewer->currentPage(), 25);
    QVERIFY(viewer->goBack());
    QCOMPARE(viewer->currentPage(), 17);
    QVERIFY(!viewer->goBack());
}

void Tests::navigationHistory()
{
    QTemporaryDir dir;
    QByteArray text;
    for (int i = 1; i <= 80; ++i) text += "line " + QByteArray::number(i) + "\n";
    write(dir.filePath("a.tex"), text);
    write(dir.filePath("b.tex"), "other\n");
    Window window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QToolButton *back = nullptr, *forward = nullptr;
    for (auto *button : window.findChildren<QToolButton *>("navButton")) (button->toolTip().startsWith("Go back") ? back : forward) = button;
    QVERIFY(back && forward);
    QVERIFY(window.openSource(dir.filePath("a.tex")));
    auto *editor = window.currentEditor();
    editor->goToLine(2);
    editor->goToLine(5); // a small move is not a place to return to
    QVERIFY(!back->isEnabled());
    editor->goToLine(60);
    QVERIFY(back->isEnabled());
    QVERIFY(!forward->isEnabled());
    back->click();
    QCOMPARE(editor->lineNumber(), 5);
    QVERIFY(forward->isEnabled());
    forward->click();
    QCOMPARE(editor->lineNumber(), 60);
    // Switching tabs counts as a move; back returns to the first tab, and a closed tab is skipped.
    QVERIFY(window.openSource(dir.filePath("b.tex")));
    QVERIFY(window.currentEditor() != editor);
    back->click();
    QCOMPARE(window.currentEditor(), editor);
    QCOMPARE(editor->lineNumber(), 60);
}

void Tests::quickOpenAndCommands()
{
    QCOMPARE(Palette::score("Build / stop", "xyz"), 0);
    QVERIFY(Palette::score("Build / stop", "bs") > 0);
    QVERIFY(Palette::score("xpdf", "pdf") > Palette::score("xpxdxf", "pdf")); // consecutive letters win
    QTemporaryDir dir;
    QVERIFY(QDir(dir.path()).mkpath("chapters"));
    QVERIFY(QDir(dir.path()).mkpath(".folitex-build"));
    write(dir.filePath("main.tex"), "\\section{Main}\n");
    write(dir.filePath("chapters/one.tex"), "one");
    write(dir.filePath(".folitex-build/hidden.tex"), "hidden");
    write(dir.filePath("picture.png"), "x");
    Window window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.openWorkspace(dir.path());
    auto trigger = [&](const QString &name)
    {
        for (QAction *action : window.actions()) if (action->text() == name) { action->trigger(); return true; }
        return false;
    };
    auto *palette = window.findChild<Palette *>();
    auto *list = palette->findChild<QListWidget *>();
    auto *input = palette->findChild<QLineEdit *>();
    QVERIFY(trigger("Quick open…"));
    QVERIFY(palette->isVisible());
    QStringList names;
    for (int row = 0; row < list->count(); ++row) names << list->item(row)->text();
    QVERIFY(names.contains("main.tex") && names.contains("chapters/one.tex"));
    QVERIFY(!names.join(' ').contains("hidden") && !names.join(' ').contains("picture"));
    QTest::keyClicks(input, "one");
    QCOMPARE(list->item(0)->text(), QString("chapters/one.tex"));
    QTest::keyClick(input, Qt::Key_Return);
    QVERIFY(!palette->isVisible());
    QCOMPARE(window.currentEditor()->property("path").toString(), dir.filePath("chapters/one.tex"));
    QCOMPARE(window.focusWidget(), window.currentEditor()); // ready to type
    QVERIFY(trigger("Command palette…"));
    QTest::keyClick(input, Qt::Key_Escape);
    QCOMPARE(window.focusWidget(), window.currentEditor());
    // Commands come from the menus and run the real action.
    QVERIFY(trigger("Command palette…"));
    QTest::keyClicks(input, "word wrap");
    QVERIFY(list->count() >= 1);
    bool wrapped = window.wordWrap();
    QTest::keyClick(input, Qt::Key_Return);
    QCOMPARE(window.wordWrap(), !wrapped);
    QTest::keyClick(input, Qt::Key_Escape);
    QVERIFY(!palette->isVisible());
    QTest::keyClick(&window, Qt::Key_K, Qt::ControlModifier); // the real shortcut, not the action
    QVERIFY(palette->isVisible());
    QTest::keyClick(input, Qt::Key_Escape);
}

void Tests::selectionBarAndFocusMode()
{
    Editor editor;
    editor.resize(500, 300);
    editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor));
    editor.setPlainText("hello world");
    auto *bar = editor.findChild<QFrame *>("selectionBar");
    QVERIFY(bar && !bar->isVisible());
    auto cursor = editor.textCursor();
    cursor.setPosition(0);
    cursor.setPosition(5, QTextCursor::KeepAnchor);
    editor.setTextCursor(cursor);
    QTest::mouseRelease(editor.viewport(), Qt::LeftButton);
    QVERIFY(bar->isVisible());
    QToolButton *bold = nullptr;
    for (auto *button : bar->findChildren<QToolButton *>()) if (button->text() == "B") bold = button;
    QVERIFY(bold);
    bold->click();
    QCOMPARE(editor.toPlainText(), QString("\\textbf{hello} world"));
    QVERIFY(!bar->isVisible());
    // Typing hides it again.
    cursor = editor.textCursor();
    cursor.select(QTextCursor::WordUnderCursor);
    editor.setTextCursor(cursor);
    QTest::mouseRelease(editor.viewport(), Qt::LeftButton);
    QTest::keyClick(&editor, Qt::Key_Right);
    QVERIFY(!bar->isVisible());
    // View > Selection toolbar off: a mouse selection shows nothing.
    Editor::selectionBarEnabled = false;
    cursor.select(QTextCursor::WordUnderCursor);
    editor.setTextCursor(cursor);
    QTest::mouseRelease(editor.viewport(), Qt::LeftButton);
    QVERIFY(!bar->isVisible());
    Editor::selectionBarEnabled = true;

    Window window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *footer = window.findChild<QWidget *>("editorFooter"), *header = window.findChild<QWidget *>("editorHeader");
    QVERIFY(footer->isVisible() && header->isVisible());
    auto toggle = [&]
    {
        for (QAction *action : window.actions()) if (action->text() == "Focus") { action->trigger(); return; }
        QFAIL("no Focus action");
    };
    toggle();
    QVERIFY(!footer->isVisible() && !header->isVisible());
    QVERIFY(window.currentEditor() == nullptr || window.currentEditor()->isVisible());
    toggle();
    QVERIFY(footer->isVisible() && header->isVisible());

    // "Name · Key" tooltips show the key as a chip; Esc leaves focus mode from the editor.
    auto *build = window.findChild<QPushButton *>("editorAction");
    QVERIFY(build && build->toolTip().contains("F5"));
    QHelpEvent help(QEvent::ToolTip, QPoint(5, 5), build->mapToGlobal(QPoint(5, 5)));
    QApplication::sendEvent(build, &help);
    QVERIFY(QToolTip::text().contains("background-color") && QToolTip::text().contains("F5"));
    QToolTip::hideText();
    QTemporaryDir focusDir;
    write(focusDir.filePath("f.tex"), "text\n");
    QVERIFY(window.openSource(focusDir.filePath("f.tex")));
    toggle();
    QVERIFY(!footer->isVisible() && !header->isVisible());
    window.currentEditor()->setFocus();
    QTest::keyClick(window.currentEditor(), Qt::Key_Escape);
    QVERIFY(footer->isVisible() && header->isVisible());
}

void Tests::honestEmptyStates()
{
    Window window;
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    // Before any build the Problems panel promises nothing and stays out of the way.
    auto *panel = window.findChild<QTabWidget *>("bottomPanel");
    QCOMPARE(window.findChild<QLabel *>("emptyTitle")->text(), QString("No problems yet"));
    QVERIFY(!panel->isVisible());
    window.findChild<QToolButton *>("panelToggle")->click();
    QTRY_VERIFY(panel->isVisible() && panel->height() > 100);
    // No PDF: the page counter says so and the zoom controls are off; only Focus stays.
    auto *bar = window.findChild<QWidget *>("pdfBar");
    QVERIFY(bar);
    for (auto *child : bar->findChildren<QToolButton *>()) QCOMPARE(child->isVisible(), child->objectName() == "focusButton");
    // An empty Untitled tab offers the ways in; typing hides them.
    for (QAction *action : window.actions()) if (action->text() == "New document" && !window.currentEditor()) action->trigger();
    QVERIFY(window.currentEditor());
    auto *welcome = window.findChild<QFrame *>("welcome");
    QVERIFY(welcome && welcome->isVisible());
    QTest::keyClicks(window.currentEditor(), "x");
    QVERIFY(!welcome->isVisible());
    // One document has no tab row; the header names it and marks unsaved changes.
    auto *title = window.findChild<QLabel *>("documentTitle");
    auto *tabBar = window.m_tabs->tabBar();
    QVERIFY(!tabBar->isVisible());
    QCOMPARE(title->text(), QString("Untitled — Edited"));
    window.newDocument();
    QVERIFY(tabBar->isVisible());
    QCOMPARE(title->text(), QString("Untitled"));
    // More files than fit: a button lists them all.
    QVERIFY(!window.m_tabList->isVisible());
    for (int i = 0; i < 12; ++i) window.newDocument();
    QTRY_VERIFY(window.m_tabList->isVisible());
    emit window.m_tabList->menu()->aboutToShow();
    QCOMPARE(window.m_tabList->menu()->actions().size(), 14);
    QCOMPARE(window.m_tabList->menu()->actions().first()->text(), QString("Untitled — Edited"));
    window.m_tabList->menu()->actions().first()->trigger();
    QCOMPARE(window.m_tabs->currentIndex(), 0);
    while (window.m_tabs->count() > 2) window.closeTab(2);
    window.m_tabs->setCurrentIndex(1);
    QTRY_VERIFY(!window.m_tabList->isVisible());
    // The first tab keeps its unsaved mark, at a size one can see and hit.
    auto *mark = tabBar->tabButton(0, QTabBar::LeftSide)->findChild<QToolButton *>("tabClose");
    QVERIFY(mark && mark->isVisible());
    QTRY_VERIFY(mark->visibleRegion().boundingRect().size() == QSize(20, 20));
}

void Tests::buildFailureEmptyProblemsState()
{
    Window window;
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *title = window.findChild<QLabel *>("emptyTitle");
    auto *text = window.findChild<QLabel *>("emptyText");
    QVERIFY(title && text);

    QCOMPARE(title->text(), QString("No problems yet"));
    QVERIFY(!window.m_panel->isVisible());

    window.showPanel();
    QVERIFY(window.m_panel->isVisible());

    // Build failure with empty problems
    window.setProblems({}, "/fake/dir", false);
    QCOMPARE(title->text(), QString("Build failed"));
    QCOMPARE(text->text(), QString("The build failed without reporting specific file errors. Check the Output tab for details."));
    QVERIFY(window.m_panel->isVisible());

    // Build success with empty problems
    window.setProblems({}, "/fake/dir", true);
    QCOMPARE(title->text(), QString("No problems"));
    QVERIFY(!window.m_panel->isVisible());
}

void Tests::panelMaximizeAndRestore()
{
    Window window;
    window.resize(1000, 700);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    window.showPanel();
    QVERIFY(window.m_tabs->isVisible());
    QVERIFY(window.m_panel->isVisible());
    QVERIFY(window.m_panelMaximize);

    // Initial state: not maximized
    QCOMPARE(window.m_panelMaximize->toolTip(), QString("Maximize panel"));

    // Check actions on Output tab
    window.m_panel->setCurrentIndex(1); // Output tab
    QVERIFY(window.m_panelMaximize->isVisible());
    if (window.m_problemFilter) QVERIFY(!window.m_problemFilter->isVisible());
    if (window.m_collapseProblems) QVERIFY(!window.m_collapseProblems->isVisible());

    // Maximize panel
    window.toggleMaximizePanel();
    QVERIFY(!window.m_tabs->isVisible());
    QVERIFY(window.m_panel->isVisible());
    QCOMPARE(window.m_panelMaximize->toolTip(), QString("Restore panel"));
    QVERIFY(window.m_panel->height() > 200);

    // Restore panel
    window.toggleMaximizePanel();
    QVERIFY(window.m_tabs->isVisible());
    QCOMPARE(window.m_panelMaximize->toolTip(), QString("Maximize panel"));
    QVERIFY(window.m_tabs->height() > 50);

    // Maximize panel, then switch back to editor via openSource
    window.toggleMaximizePanel();
    QVERIFY(!window.m_tabs->isVisible());
    QTemporaryDir dir;
    QString path = dir.filePath("test.tex");
    write(path, "hello\n");
    QVERIFY(window.openSource(path));
    QVERIFY(window.m_tabs->isVisible());
    QCOMPARE(window.m_panelMaximize->toolTip(), QString("Maximize panel"));
}

void Tests::compilation()
{
    if (QStandardPaths::findExecutable("latexmk").isEmpty()) QSKIP("latexmk unavailable");
    QTemporaryDir dir(QDir::tempPath() + "/folitex file spaces-XXXXXX");
    QVERIFY(dir.isValid());
    QString path = dir.filePath("main file.tex");
    write(path, "\\documentclass{article}\n\\begin{document}\nHello $x^2+1$.\n\\end{document}\n");
    BuildRunner runner;
    QSignalSpy done(&runner, &BuildRunner::finished);
    QVERIFY(runner.start(path, "pdfLaTeX"));
    QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 30000);
    QVERIFY(done.at(0).at(0).toBool());
    QVERIFY(QFileInfo::exists(BuildRunner::pdfPath(path)));
    QVERIFY(QFileInfo::exists(QFileInfo(path).absolutePath() + "/.folitex-build/main file.synctex.gz"));
    QProcess synctex;
    synctex.start("synctex", {"view", "-i", "3:0:" + path, "-o", BuildRunner::pdfPath(path)});
    QVERIFY(synctex.waitForFinished(5000));
    QString output = QString::fromUtf8(synctex.readAllStandardOutput());
    QVERIFY(output.contains("Page:1"));
    auto x = QRegularExpression(R"(^x:([\d.eE+\-]+))", QRegularExpression::MultilineOption).match(output);
    auto y = QRegularExpression(R"(^y:([\d.eE+\-]+))", QRegularExpression::MultilineOption).match(output);
    QVERIFY(x.hasMatch() && y.hasMatch());
    QString point = "1:" + x.captured(1) + ':' + y.captured(1) + ':' + BuildRunner::pdfPath(path);
    synctex.start("synctex", {"edit", "-o", point});
    QVERIFY(synctex.waitForFinished(5000));
    QString back = QString::fromUtf8(synctex.readAllStandardOutput());
    QVERIFY(back.contains("main file.tex") && back.contains("Line:3"));
}

void Tests::buildBoundaryCases_data()
{
    QTest::addColumn<QString>("engine");
    QTest::addColumn<QString>("executable");
    QTest::newRow("pdfLaTeX") << QString("pdfLaTeX") << QString("pdflatex");
    QTest::newRow("LuaLaTeX") << QString("LuaLaTeX") << QString("lualatex");
    QTest::newRow("XeLaTeX") << QString("XeLaTeX") << QString("xelatex");
}

void Tests::buildBoundaryCases()
{
    QFETCH(QString, engine);
    QFETCH(QString, executable);
    if (QStandardPaths::findExecutable("latexmk").isEmpty()) QSKIP("latexmk unavailable");
    if (QStandardPaths::findExecutable(executable).isEmpty()) QSKIP(qPrintable(executable + " unavailable"));
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir(dir.path()).mkdir("chapters"));
    const QString chapter = dir.filePath("chapters/intro.tex");
    write(chapter, "% !TeX root = ../missing.tex\n");
    QVERIFY(BuildRunner::rootFile(chapter).isEmpty());
    BuildRunner runner;
    QSignalSpy done(&runner, &BuildRunner::finished);
    QString said;
    connect(&runner, &BuildRunner::output, this, [&](const QString &text) { said += text; });
    QVERIFY(!runner.start(chapter, engine));
    QCOMPARE(done.size(), 1);
    QVERIFY(!done.first().at(0).toBool());
    QVERIFY(!runner.running());

    const QByteArray valid = "\\documentclass{article}\n\\begin{document}\nHello.\n\\end{document}\n";
    const QString unicodeRoot = dir.filePath("Bản thảo.tex");
    write(unicodeRoot, valid);
    write(chapter, QString("% !TeX root = ../Bản thảo.tex\n").toUtf8());
    QCOMPARE(BuildRunner::rootFile(chapter), unicodeRoot);

    const QString main = dir.filePath("main file.tex");
    const QList<QByteArray> sources = {valid, valid,
        "\\documentclass{article}\n\\begin{document}\n\\undefinedAuditCommand\n\\end{document}\n",
        "\\documentclass{article}\n\\usepackage{folitex-audit-nonexistent-package}\n\\begin{document}Hello.\\end{document}\n"};
    for (int i = 0; i < sources.size(); ++i)
    {
        if (i == 1) QVERIFY(QDir(dir.filePath(".folitex-build")).removeRecursively());
        write(main, sources[i]);
        done.clear();
        said.clear();
        QVERIFY(runner.start(main, engine));
        QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 12000);
        QVERIFY2(done.first().at(0).toBool() == (i < 2), qPrintable(said.right(3000)));
        QVERIFY(!runner.running());
        if (i < 2) QVERIFY(QFileInfo::exists(BuildRunner::pdfPath(main)));
        else
        {
            QFile log(dir.filePath(".folitex-build/main file.log"));
            QVERIFY(log.open(QIODevice::ReadOnly));
            const QByteArray text = log.readAll();
            QVERIFY2(text.contains(i == 2 ? "Undefined control sequence" : "folitex-audit-nonexistent-package"), qPrintable(said.right(3000)));
        }
    }
}

void Tests::cancellationKeepsUnrelatedProcess()
{
#ifdef Q_OS_UNIX
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString command = dir.filePath("latexmk");
    write(command, "#!/bin/sh\ntrap '' TERM\nexec sleep 30\n");
    QVERIFY(QFile::setPermissions(command, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
    const QString source = dir.filePath("hung.tex");
    write(source, "\\documentclass{article}\n");
    QProcess unrelated;
    unrelated.start("sleep", {"30"});
    QVERIFY(unrelated.waitForStarted(3000));
    auto cleanup = qScopeGuard([&] { unrelated.kill(); unrelated.waitForFinished(3000); });
    const QByteArray oldPath = qgetenv("PATH");
    auto restore = qScopeGuard([&] { qputenv("PATH", oldPath); });
    qputenv("PATH", dir.path().toUtf8() + ':' + oldPath);
    BuildRunner runner;
    QSignalSpy done(&runner, &BuildRunner::finished);
    QVERIFY(runner.start(source, "pdfLaTeX"));
    for (int i = 0; i < 5; ++i) QVERIFY(!runner.start(source, "pdfLaTeX"));
    QTest::qWait(100);
    QVERIFY(runner.running());
    runner.stop();
    runner.stop();
    QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 5000);
    QVERIFY(!runner.running());
    QVERIFY(runner.cancelled());
    QCOMPARE(unrelated.state(), QProcess::Running);
#else
    QSKIP("Process-group cancellation is Unix-specific");
#endif
}

void Tests::utf8AndInvalidInput()
{
    QTemporaryDir dir;
    auto path = dir.filePath("unicode.tex");
    write(path, QString("\\section{Đạo hàm và tích phân}\n").toUtf8());
    Window window;
    QVERIFY(window.openSource(path));
    QVERIFY(window.currentEditor()->toPlainText().contains("Đạo hàm"));
    write(dir.filePath("invalid.tex"), QByteArray("\xff\xfe\x80", 3));
    QVERIFY(!window.openSource(dir.filePath("invalid.tex")));
    for (const QByteArray &tail : {QByteArray::fromHex("41e282"), QByteArray::fromHex("41c3"), QByteArray::fromHex("41f09f92")})
    {
        write(dir.filePath("truncated.tex"), tail);
        QVERIFY(!window.openSource(dir.filePath("truncated.tex")));
    }
    write(dir.filePath("unicode-separator.tex"), QString("A\u2028B").toUtf8());
    QVERIFY(!window.openSource(dir.filePath("unicode-separator.tex")));
    QVERIFY(window.currentEditor()->toPlainText().contains("Đạo hàm"));
}

void Tests::pdfErrors()
{
    QTemporaryDir dir;
    QString path = dir.filePath("invalid.pdf");
    write(path, "not a PDF");
    PdfView viewer;
    QSignalSpy failed(&viewer, &PdfView::loadFailed);
    viewer.open(path);
    QTRY_COMPARE_WITH_TIMEOUT(failed.size(), 1, 5000);
    QCOMPARE(viewer.pageCount(), 0);
}

void Tests::sourceRoundtrip()
{
    QTemporaryDir dir;
    QString path = dir.filePath("unicode-bom.tex");
    QByteArray original = QByteArray::fromHex("efbbbf") + QString("a\u00a0b\r\n").toUtf8();
    write(path, original);
    Window window;
    QVERIFY(window.openSource(path));
    auto *editor = window.currentEditor();
    QVERIFY(editor->document()->toRawText().contains(QChar(0x00a0)));
    auto cursor = editor->textCursor(); cursor.movePosition(QTextCursor::End); cursor.insertText("% saved");
    bool saved = false;
    for (auto *action : window.actions())
        if (action->shortcut() == QKeySequence::Save) { action->trigger(); saved = true; break; }
    QVERIFY(saved);
    QFile file(path); QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), original + "% saved");
}

void Tests::mixedNewlinesRejected()
{
    QTemporaryDir dir;
    Window window;
    window.currentEditor()->setPlainText("keep this buffer");
    for (const QByteArray &bytes : {QByteArray("first\r\nsecond\n"), QByteArray("first\rsecond\n"),
            QByteArray("first\r\nsecond\r")})
    {
        const QString path = dir.filePath("mixed.tex");
        write(path, bytes);
        QVERIFY(!window.openSource(path));
        QCOMPARE(window.currentEditor()->toPlainText(), "keep this buffer");
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), bytes);
    }
}

void Tests::immediateCancellation()
{
#ifdef Q_OS_UNIX
    QTemporaryDir dir;
    QString command = dir.filePath("latexmk");
    write(command, "#!/bin/sh\nsleep 20\n");
    QVERIFY(QFile::setPermissions(command, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
    QString source = dir.filePath("cancel.tex"); write(source, "cancel test");
    QByteArray oldPath = qgetenv("PATH");
    auto restore = qScopeGuard([&] { qputenv("PATH", oldPath); });
    qputenv("PATH", dir.path().toUtf8() + ':' + oldPath);
    BuildRunner runner;
    QSignalSpy finished(&runner, &BuildRunner::finished);
    QVERIFY(runner.start(source, "pdfLaTeX"));
    runner.stop();
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 5000);
    QVERIFY(!runner.running());
    QVERIFY(runner.start(source, "pdfLaTeX"));
    QTest::qWait(50);
    runner.stop();
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 5000);
    QVERIFY(!runner.running());
#endif
}

void Tests::largePdfViewport()
{
    QTemporaryDir dir;
    QString path = dir.filePath("large-viewport.pdf");
    {
        QPdfWriter writer(path); writer.setResolution(72);
        QPainter painter(&writer); painter.drawText(QPointF(60, 80), "Large viewport, vector text.");
    }
    QCOMPARE(PdfView::renderDensity({1280, 800}, 1.25), 1.25);
    QVERIFY(PdfView::renderDensity({9000, 6000}, 2) < 2);
    QVERIFY(PdfView::renderDensity({9000, 6000}, 2) > 0);
    PdfView viewer;
    viewer.resize(3840, 2160); viewer.show(); viewer.open(path);
    QTRY_VERIFY_WITH_TIMEOUT(viewer.cachedTiles() > 0 && viewer.renderingIdle(), 12000);
    QVERIFY(viewer.cacheLimitKiB() <= 128 * 1024);
    QVERIFY(viewer.cacheKiB() <= viewer.cacheLimitKiB());
    quint64 requests = viewer.renderRequests();
    QTest::qWait(200);
    QCOMPARE(viewer.renderRequests(), requests);
}

void Tests::failedTileDoesNotSpin()
{
    QTemporaryDir dir;
    QString path = dir.filePath("render-failure.pdf");
    { QPdfWriter writer(path); QPainter painter(&writer); painter.drawText(100, 100, "Test"); }
    PdfView viewer;
    viewer.resize(500, 400);
    QSignalSpy requested(&viewer, &PdfView::tileRequested);
    QSignalSpy failed(&viewer, &PdfView::loadFailed);
    viewer.show(); viewer.open(path);
    QTRY_VERIFY_WITH_TIMEOUT(!requested.isEmpty(), 5000);
    Tile tile = qvariant_cast<Tile>(requested.first().at(0));
    QVERIFY(QMetaObject::invokeMethod(&viewer, "tileFinished", Qt::DirectConnection, Q_ARG(Tile, tile), Q_ARG(QImage, QImage())));
    QTRY_VERIFY_WITH_TIMEOUT(!failed.isEmpty() && viewer.renderingIdle(), 5000);
    quint64 attempts = viewer.renderRequests();
    QTest::qWait(200);
    QCOMPARE(viewer.renderRequests(), attempts);
}

void Tests::cancellationCleansOrphanCompiler()
{
#ifdef Q_OS_UNIX
    QTemporaryDir dir;
    QString command = dir.filePath("latexmk");
    QString childFile = dir.filePath("child.pid");
    QByteArray script = "#!/bin/sh\ntrap 'exit 0' TERM\nsh -c 'trap \"\" TERM; exec sleep 20' &\necho $! > \"" + childFile.toUtf8() + "\"\nwait\n";
    write(command, script);
    QVERIFY(QFile::setPermissions(command, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
    QString source = dir.filePath("orphan.tex"); write(source, "cancellation test");
    QByteArray oldPath = qgetenv("PATH");
    auto restore = qScopeGuard([&] { qputenv("PATH", oldPath); });
    qputenv("PATH", dir.path().toUtf8() + ':' + oldPath);
    BuildRunner runner;
    QSignalSpy finished(&runner, &BuildRunner::finished);
    QVERIFY(runner.start(source, "pdfLaTeX"));
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(childFile), 3000);
    QFile pidFile(childFile); QVERIFY(pidFile.open(QIODevice::ReadOnly));
    int pid = pidFile.readAll().trimmed().toInt(); QVERIFY(pid > 0);
    auto cleanup = qScopeGuard([&] { if (pid > 0) ::kill(pid, SIGKILL); });
    QTest::qWait(50);
    runner.stop();
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 3000);
    auto alive = [pid]
    {
        QFile status(QString("/proc/%1/status").arg(pid));
        if (!status.open(QIODevice::ReadOnly)) return false;
        return !status.readAll().contains("State:\tZ");
    };
    QTRY_VERIFY_WITH_TIMEOUT(!alive(), 4000);
#endif
}

void Tests::selfSaveNoFalseConflict()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("doc.tex");
    write(path, "initial\n");
    Window window;
    QVERIFY(window.openSource(path));
    auto *editor = window.currentEditor();
    QVERIFY(editor);

    // Save and immediately type again before a delayed file-watcher event arrives.
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText("saved\n");
    QVERIFY(window.save(editor));
    editor->insertPlainText("unsaved\n");
    window.m_changedSources.insert(path);
    window.reloadSource(editor);
    QVERIFY(!editor->property("conflict").toBool());
    QCOMPARE(editor->toPlainText(), QString("initial\nsaved\nunsaved\n"));

    // A genuine external edit while modified still marks a conflict.
    write(path, "external\n");
    window.reloadSource(editor);
    QVERIFY(editor->property("conflict").toBool());
    QCOMPARE(editor->toPlainText(), QString("initial\nsaved\nunsaved\n"));
}

void Tests::shortcutGuardsUnfocusedEditor()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("main.tex");
    write(path, "hello world\n");
    Window window;
    window.resize(900, 600);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.openSource(path));
    auto *editor = window.currentEditor();
    QVERIFY(editor);

    // Focus a non-editor widget and simulate a shortcut-triggered editor action.
    window.m_pdf->setFocus();
    QTRY_VERIFY(!editor->hasFocus());

    QAction *toggleComment = nullptr;
    for (auto *action : window.findChildren<QAction *>())
        if (action->text() == "Toggle comment") { toggleComment = action; break; }
    QVERIFY(toggleComment);

    window.m_viaShortcut = true;
    toggleComment->trigger();
    window.m_viaShortcut = false;
    QCOMPARE(editor->toPlainText(), QString("hello world\n"));

    // Menu invocation (not via shortcut) still works.
    toggleComment->trigger();
    QCOMPARE(editor->toPlainText(), QString("% hello world\n"));

#ifdef FOLITEX_TERMINAL
    // ShortcutOverride inside QTermWidget is accepted so control chords reach the terminal.
    auto *term = new QTermWidget(0, window.m_agent);
    QKeyEvent overrideEvt(QEvent::ShortcutOverride, Qt::Key_C, Qt::ControlModifier);
    overrideEvt.ignore();
    QVERIFY(window.eventFilter(term, &overrideEvt));
    QVERIFY(overrideEvt.isAccepted());
    delete term;
#endif
}

void Tests::buildPreparesReferencedSubdirs()
{
    QTemporaryDir dir;
    QVERIFY(QDir(dir.path()).mkpath("building"));
    QVERIFY(QDir(dir.path()).mkpath("sections/sub"));
    QVERIFY(QDir(dir.path()).mkpath("unrelated/deep"));
    write(dir.filePath("building/ch1.tex"), "\\input{sections/sub/part}\n");
    write(dir.filePath("sections/sub/part.tex"), "hello\n");
    write(dir.filePath("main.tex"), "\\documentclass{article}\n\\begin{document}\n\\include{building/ch1}\n\\end{document}\n");

    BuildRunner runner;
    QVERIFY(runner.start(dir.filePath("main.tex"), "pdflatex"));
    runner.stop();
    QDir buildDir(dir.filePath(".folitex-build"));
    QVERIFY(buildDir.exists("building"));
    QVERIFY(buildDir.exists("sections/sub"));
    QVERIFY(!buildDir.exists("unrelated"));
}

void Tests::inverseSyncRelativePath()
{
#ifdef Q_OS_WIN
    QSKIP("shell script stand-in for synctex");
#else
    QTemporaryDir bin, project;
    QVERIFY(QDir(project.path()).mkpath("chapters"));
    QVERIFY(QDir(project.path()).mkpath(".folitex-build"));
    const QString chapter = project.filePath("chapters/ch1.tex");
    write(chapter, "line one\nline two\nline three\n");
    const QString pdfPath = project.filePath(".folitex-build/main.pdf");
    write(pdfPath, "%PDF-1.4\n");

    QFile fake(bin.filePath("synctex"));
    QVERIFY(fake.open(QIODevice::WriteOnly));
    fake.write("#!/bin/sh\nprintf 'Input:chapters/ch1.tex\\nLine:2\\n'\n");
    fake.close();
    fake.setPermissions(fake.permissions() | QFileDevice::ExeOwner);

    const QByteArray oldPath = qgetenv("PATH");
    auto restore = qScopeGuard([&] { qputenv("PATH", oldPath); });
    qputenv("PATH", bin.path().toUtf8() + ":" + oldPath);

    Window window;
    window.m_pdf->open(pdfPath);
    window.inverseSync(1, 10, 10, {}, -1);
    QTRY_VERIFY_WITH_TIMEOUT(window.currentEditor() && window.currentEditor()->property("path").toString() == QFileInfo(chapter).absoluteFilePath(), 3000);
    QCOMPARE(window.currentEditor()->textCursor().blockNumber(), 1);
#endif
}

void Tests::presentationPrefetchRespectsCacheBudget()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("slides.pdf");
    {
        QPdfWriter writer(path);
        writer.setPageSize(QPageSize(QSizeF(160, 90), QPageSize::Millimeter));
        QPainter painter(&writer);
        writer.newPage();
        writer.newPage();
    }
    PdfView viewer;
    // 5K-class viewport where 3 slides exceed the 128 MiB cache ceiling; prefetch must not thrash.
    viewer.resize(5120, 2880);
    viewer.setPresentation(true);
    viewer.goToPage(2);
    QSignalSpy loaded(&viewer, &PdfView::documentReady);
    viewer.show();
    QVERIFY(QTest::qWaitForWindowExposed(&viewer));
    viewer.open(path);
    QTRY_COMPARE_WITH_TIMEOUT(loaded.size(), 1, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(viewer.renderingIdle(), 10000);
    QVERIFY(viewer.cacheKiB() <= viewer.cacheLimitKiB());
    const quint64 requestsAfterIdle = viewer.renderRequests();
    viewer.viewport()->update();
    QTest::qWait(80);
    QVERIFY(viewer.renderingIdle());
    QCOMPARE(viewer.renderRequests(), requestsAfterIdle);
}

void Tests::pdfReloadPreservesViewAndSwitchResets()
{
    QTemporaryDir dir;
    auto makePdf = [](const QString &path, int pages)
    {
        QPdfWriter writer(path);
        writer.setPageSize(QPageSize(QPageSize::A4));
        QPainter painter(&writer);
        for (int i = 1; i < pages; ++i) writer.newPage();
    };
    const QString a = dir.filePath("a.pdf");
    const QString b = dir.filePath("b.pdf");
    makePdf(a, 3);
    makePdf(b, 2);

    PdfView viewer;
    viewer.resize(500, 400);
    QSignalSpy loaded(&viewer, &PdfView::documentReady);
    QSignalSpy failed(&viewer, &PdfView::loadFailed);
    viewer.show();
    QVERIFY(QTest::qWaitForWindowExposed(&viewer));
    viewer.open(a);
    QTRY_COMPARE_WITH_TIMEOUT(loaded.size(), 1, 5000);
    viewer.goToPage(2);
    QVERIFY(viewer.verticalScrollBar()->value() > 0);
    QTRY_VERIFY_WITH_TIMEOUT(viewer.renderingIdle() && viewer.cachedTiles() > 0, 5000);

    // Corrupt same-path reload keeps existing pages and cache intact.
    write(a, "not a pdf");
    viewer.open(a);
    QCOMPARE(viewer.pageCount(), 3);
    QVERIFY(viewer.cachedTiles() > 0);
    QTRY_COMPARE_WITH_TIMEOUT(failed.size(), 1, 5000);
    QCOMPARE(viewer.pageCount(), 3);
    QVERIFY(viewer.cachedTiles() > 0);

    // Valid same-path reload succeeds cleanly.
    makePdf(a, 3);
    viewer.open(a);
    QTRY_COMPARE_WITH_TIMEOUT(loaded.size(), 2, 5000);
    QCOMPARE(viewer.pageCount(), 3);

    // Switching to a different PDF resets scroll position and presentation slide.
    viewer.setPresentation(true);
    viewer.goToPage(3);
    QCOMPARE(viewer.currentPage(), 3);
    viewer.setPresentation(false);
    viewer.goToPage(2);
    QVERIFY(viewer.verticalScrollBar()->value() > 0);
    viewer.open(b);
    QCOMPARE(viewer.verticalScrollBar()->value(), 0);
    QTRY_COMPARE_WITH_TIMEOUT(loaded.size(), 3, 5000);
    QCOMPARE(viewer.pageCount(), 2);
    viewer.setPresentation(true);
    QCOMPARE(viewer.currentPage(), 1);
}

void Tests::programmaticScrollStopsSmoothScroll()
{
    // Editor: goToLine stops an in-flight wheel animation.
    Editor editor;
    editor.resize(600, 300);
    editor.setPlainText(QString("line\n").repeated(500));
    editor.show();
    QTest::qWait(30);
    QWheelEvent wheel(QPointF(30, 30), QPointF(30, 30), QPoint(), QPoint(0, -120), Qt::NoButton,
        Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(editor.viewport(), &wheel);
    editor.goToLine(300);
    const int editorTarget = editor.verticalScrollBar()->value();
    QVERIFY(editorTarget > 500);
    QTest::qWait(150);
    QCOMPARE(editor.verticalScrollBar()->value(), editorTarget);

    // PdfView: goToPage and setZoom stop an in-flight wheel animation.
    QTemporaryDir dir;
    const QString path = dir.filePath("multi.pdf");
    {
        QPdfWriter writer(path);
        writer.setPageSize(QPageSize(QPageSize::A4));
        QPainter painter(&writer);
        writer.newPage();
        writer.newPage();
        writer.newPage();
    }
    PdfView viewer;
    viewer.resize(500, 400);
    QSignalSpy loaded(&viewer, &PdfView::documentReady);
    viewer.show();
    QVERIFY(QTest::qWaitForWindowExposed(&viewer));
    viewer.open(path);
    QTRY_COMPARE_WITH_TIMEOUT(loaded.size(), 1, 5000);

    QApplication::sendEvent(viewer.viewport(), &wheel);
    viewer.goToPage(3);
    const int pdfTarget = viewer.verticalScrollBar()->value();
    QVERIFY(pdfTarget > 400);
    QTest::qWait(150);
    QCOMPARE(viewer.verticalScrollBar()->value(), pdfTarget);

    QApplication::sendEvent(viewer.viewport(), &wheel);
    viewer.setZoom(1.5);
    const int zoomTarget = viewer.verticalScrollBar()->value();
    QTest::qWait(150);
    QCOMPARE(viewer.verticalScrollBar()->value(), zoomTarget);
}

void Tests::gutterGeometryTracksFontAndLines()
{
    Editor editor;
    editor.resize(500, 300);
    editor.show();
    QTest::qWait(20);
    QWidget *gutter = nullptr;
    for (auto *child : editor.findChildren<QWidget *>(Qt::FindDirectChildrenOnly))
        if (child != editor.viewport() && !qobject_cast<QScrollBar *>(child) && child->isVisible()
            && child->x() == 0 && child->height() == editor.viewport()->height())
        { gutter = child; break; }
    QVERIFY(gutter);

    editor.setPlainText("1\n2\n3\n");
    const int smallWidth = gutter->width();
    QCOMPARE(smallWidth, editor.viewport()->x());

    editor.setPlainText(QString("x\n").repeated(1200));
    const int manyLinesWidth = gutter->width();
    QCOMPARE(manyLinesWidth, editor.viewport()->x());
    QVERIFY(manyLinesWidth > smallWidth);

    QFont bigger = editor.font();
    bigger.setPointSize(bigger.pointSize() + 10);
    editor.setEditorFont(bigger);
    const int bigFontWidth = gutter->width();
    QCOMPARE(bigFontWidth, editor.viewport()->x());
    QVERIFY(bigFontWidth > manyLinesWidth);
}

void Tests::fontZoomDoesNotWipeRedo()
{
    Editor editor;
    editor.resize(400, 300);
    editor.setWordWrap(true);
    editor.show();
    editor.setPlainText("    first line\nsecond");
    QTest::qWait(20);
    editor.moveCursor(QTextCursor::End);
    QTest::keyClicks(&editor, " edit");
    QTest::qWait(20);
    const QString edited = editor.toPlainText();

    editor.undoText();
    QTest::qWait(20);
    QVERIFY(editor.document()->isRedoAvailable());

    QFont bigger = editor.font();
    bigger.setPointSize(bigger.pointSize() + 4);
    editor.setEditorFont(bigger);
    QTest::qWait(20);
    QVERIFY(editor.document()->isRedoAvailable());

    editor.redoText();
    QCOMPARE(editor.toPlainText(), edited);
}

void Tests::closingBracketSkipWhenBalanced()
{
    Editor editor;
    editor.setPlainText("\\frac{a{b}");
    auto cursor = editor.textCursor();
    cursor.setPosition(9); // before the single '}'
    editor.setTextCursor(cursor);
    QTest::keyClicks(&editor, "}");
    QCOMPARE(editor.toPlainText(), QString("\\frac{a{b}}"));

    editor.setPlainText("\\frac{a}");
    cursor = editor.textCursor();
    cursor.setPosition(7); // before balanced '}'
    editor.setTextCursor(cursor);
    QTest::keyClicks(&editor, "}");
    QCOMPARE(editor.toPlainText(), QString("\\frac{a}"));
    QCOMPARE(editor.textCursor().position(), 8);
}

void Tests::insertTemplateLiteralBulletAndMultiline()
{
    Editor editor;
    editor.setPlainText("    item • one\n    item • two");
    editor.selectAll();
    editor.insertTemplate("\\textbf{•}");
    QCOMPARE(editor.toPlainText(), QString("\\textbf{    item • one\n    item • two}"));

    // Multi-line selection on an indented line must not be double-indented by template newlines.
    editor.setPlainText("    first\n    second");
    auto cursor = editor.textCursor();
    cursor.setPosition(4);
    cursor.movePosition(QTextCursor::End, QTextCursor::KeepAnchor);
    editor.setTextCursor(cursor);
    editor.insertTemplate("\\begin{quote}\n    •\n\\end{quote}");
    QCOMPARE(editor.toPlainText(), QString("    \\begin{quote}\n        first\n    second\n    \\end{quote}"));
}

void Tests::beamerEnvironmentCompletion()
{
    Editor editor;
    editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor));
    auto *completer = editor.findChild<QCompleter *>();
    QVERIFY(completer);
    editor.setPlainText("\\documentclass{beamer}\n\\begin{itemi");
    editor.moveCursor(QTextCursor::End);
    QTest::keyClick(&editor, Qt::Key_Space, Qt::ControlModifier);
    QVERIFY(completer->popup()->isVisible());
    emit completer->activated(QString("itemize<%1>").arg(QChar(0x2022)));
    QCOMPARE(editor.toPlainText(), QString("\\documentclass{beamer}\n\\begin{itemize}<>\n    \\item \n\\end{itemize}"));
}

void Tests::enterAutoIndentCapAndFoldedHeader()
{
    Editor editor;
    editor.setPlainText("    hello");
    auto cursor = editor.textCursor();
    cursor.setPosition(2); // middle of 4 leading spaces
    editor.setTextCursor(cursor);
    QTest::keyClick(&editor, Qt::Key_Return);
    QCOMPARE(editor.toPlainText(), QString("  \n    hello"));

    // Pressing Enter at the end of a folded header unfolds its body instead of orphaning it.
    editor.setPlainText("\\section{A}\nbody\n\\section{B}\n");
    editor.toggleFold(0);
    QVERIFY(!editor.document()->findBlockByNumber(1).isVisible());
    cursor = editor.textCursor();
    cursor.setPosition(QString("\\section{A}").size());
    editor.setTextCursor(cursor);
    QTest::keyClick(&editor, Qt::Key_Return);
    QVERIFY(editor.document()->findBlockByNumber(1).isVisible());
}

QTEST_MAIN(Tests)
#include "tests.moc"

void Tests::markdownReading()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("notes.md");
    const QByteArray source = "---\ntitle: secret\n---\n# First *one*\n\nPrices are $5 and $10.\n\n"
        "<p align=\"center\"><img src=\"http://folitex.invalid/a.png\" alt=\"Logo\"></p>\n<!-- hidden -->\n\nAfter the tags<br>and more.\n\n"
        "```sh\n# not a heading, $x$\n```\n\n> [!TIP]\n> Advice\n\n- [x] done\n- open\n\n| a | b |\n|---|---|\n| cell | `code` |\n\n"
        + QByteArray("Filler paragraph.\n\n").repeated(80) + "## Last one\n\n[up](#first-one) ![](//folitex.invalid/share/b.png)\n";
    write(path, source);
    write(dir.filePath("other.txt"), "other\n");
    QSettings().remove("markdownView");
    Window window;
    window.resize(1200, 800);
    window.show();
    QVERIFY(window.openSource(path));
    auto *editor = window.currentEditor();
    QVERIFY(editor->markdown() && editor->reading());
    auto *view = editor->findChild<MarkdownView *>();
    const QString text = view->toPlainText();
    for (const char *shown : {"First one", "$5 and $10", "Logo", "After the tags", "and more.", "# not a heading, $x$", "Tip", "Advice", "cell", "code", "Last one"})
        QVERIFY2(text.contains(shown), shown);
    for (const char *hidden : {"secret", "hidden", "<", "[!TIP]", "**"}) QVERIFY2(!text.contains(hidden), hidden);
    QCOMPARE(view->headings().size(), 2);
    QVERIFY(view->m_pictures.isEmpty()); // neither image is on this computer
    QVERIFY(view->localPath("//folitex.invalid/share/b.png").isEmpty());
    QVERIFY(view->localPath("file://folitex.invalid/share/b.png").isEmpty());
    QCOMPARE(view->localPath("a%20b.png?raw=true"), QDir(dir.path()).filePath("a b.png"));
    QVERIFY(!editor->document()->isModified());

    // Neither keys nor commands change the text while its page is shown.
    QTest::keyClicks(view, "xyz");
    QTest::keyClick(view, Qt::Key_Backspace);
    QCOMPARE(editor->toPlainText().toUtf8(), source);
    window.activateWindow();
    editor->setFocus();
    QTRY_VERIFY(view->hasFocus());
    for (auto *action : window.actions())
        if (QStringList{"Bold", "Duplicate", "Undo", "Paste as LaTeX"}.contains(action->text())) action->trigger();
    QCOMPARE(editor->toPlainText().toUtf8(), source);

    // A heading is found on the page, any other line in the source; links stay inside the page.
    const auto outline = Editor::outline(editor->toPlainText(), false, true);
    QCOMPARE(outline.size(), 2);
    QCOMPARE(outline[0].title, QString("First one"));
    editor->goToLine(outline[1].line);
    QVERIFY(editor->reading());
    QTRY_VERIFY(view->verticalScrollBar()->value() > 400);
    view->follow(QUrl("#first-one"));
    QVERIFY(view->verticalScrollBar()->value() < 100);
    QSignalSpy opened(editor, &Editor::openRequested), noticed(editor, &Editor::notice);
    view->follow(QUrl("missing.sh"));
    view->follow(QUrl("javascript:alert(1)"));
    QCOMPARE(noticed.count(), 2);
    QCOMPARE(opened.count(), 0);

    // Ctrl+E goes to the source at the same place and back; the choice holds for the next file.
    editor->goToLine(outline[1].line);
    view->setFocus();
    QTest::keyClick(window.windowHandle(), Qt::Key_E, Qt::ControlModifier);
    QVERIFY(!editor->reading() && editor->hasFocus());
    QVERIFY(editor->lineNumber() > outline[1].line - 80 && editor->lineNumber() <= outline[1].line); // the end of the page is on the screen
    QCOMPARE(QSettings().value("markdownView").toString(), QString("edit"));
    QTest::keyClick(window.windowHandle(), Qt::Key_E, Qt::ControlModifier);
    QVERIFY(editor->reading());
    QCOMPARE(editor->toPlainText().toUtf8(), source);

    // Another program writes the file.
    write(path, "# Rewritten\n");
    QTRY_VERIFY_WITH_TIMEOUT(view->toPlainText().contains("Rewritten"), 5000);
    editor->goToLine(2);
    QVERIFY(!editor->reading());
    QVERIFY(window.openSource(dir.filePath("other.txt")));
    QVERIFY(!window.currentEditor()->markdown());
    QSettings().remove("markdownView");
}

void Tests::markdownSource()
{
    Editor editor;
    editor.setMarkdown(true);
    editor.show();
    auto type = [&](const QString &text, std::initializer_list<int> keys)
    {
        editor.setPlainText(text);
        editor.moveCursor(QTextCursor::End);
        for (int key : keys) QTest::keyClick(&editor, Qt::Key(key));
        return editor.toPlainText();
    };
    QCOMPARE(type("- [x] done", {Qt::Key_Return}), QString("- [x] done\n- [ ] "));
    QCOMPARE(type("2) two", {Qt::Key_Return}), QString("2) two\n3) "));
    QCOMPARE(type("> * quoted", {Qt::Key_Return}), QString("> * quoted\n> * "));
    QCOMPARE(type("- one\n- ", {Qt::Key_Return}), QString("- one\n"));
    QCOMPARE(type("```\n- raw", {Qt::Key_Return}), QString("```\n- raw\n"));
    QCOMPARE(type("- one", {Qt::Key_Tab}), QString("- one")); // nothing above to go under
    QCOMPARE(type("costs ", {Qt::Key_Dollar}), QString("costs $"));
    editor.setPlainText("word");
    editor.selectAll();
    editor.insertTemplate("\\textbf{\u2022}");
    QCOMPARE(editor.toPlainText(), QString("**word**"));
    editor.setPlainText({});
    editor.insertTemplate("\\textsc{\u2022}");
    QCOMPARE(editor.toPlainText(), QString());
    editor.insertTable(2, 2, true);
    QCOMPARE(editor.toPlainText(), QString("|   |     |\n| --- | --- |\n|     |     |"));

    // Fences, their lengths and underlined headings.
    const auto outline = Editor::outline("Title\n===\n\n````\n```\n# no\n````\n### Yes `x` ###\n- item\n---\n", false, true);
    QCOMPARE(outline.size(), 2);
    QCOMPARE(outline[0].title, QString("Title"));
    QCOMPARE(outline[1].title, QString("Yes x"));
    QCOMPARE(outline[1].line, 8);
}

void Tests::markdownFormulas()
{
    if (QStandardPaths::findExecutable("pdflatex").isEmpty() || QStandardPaths::findExecutable("pdftocairo").isEmpty()) QSKIP("pdfLaTeX or pdftocairo not installed");
    Editor editor;
    editor.resize(900, 700);
    editor.setMarkdown(true);
    editor.setPlainText("Inline $x_1$ and \\(y\\), broken $\\nosuchmacro$, unsafe $\\input{/etc/passwd}$, open $\\frac{1$.\n\n$$\n\\begin{align}\na &= b \\\\\nc &= d\n\\end{align}\n$$\n");
    editor.show();
    editor.setReading(true);
    auto *view = editor.findChild<MarkdownView *>();
    QCOMPARE(view->m_formulas.size(), 6);
    QTRY_COMPARE_WITH_TIMEOUT(view->toPlainText().count(QChar::ObjectReplacementCharacter), 3, 30000);
    for (const char *source : {"$\\nosuchmacro$", "$\\input{/etc/passwd}$", "$\\frac{1$"}) QVERIFY2(view->toPlainText().contains(source), source);
    QVERIFY(view->m_pictures.value(view->key(view->m_formulas.last())).pixmap.deviceIndependentSize().height() > 30);
    // A long formula goes on in the next line and stays in its cell, as any picture does.
    QImage wide(3000, 20, QImage::Format_RGB32);
    wide.fill(Qt::red);
    QTemporaryDir dir;
    QVERIFY(wide.save(dir.filePath("wide.png")));
    editor.setProperty("path", dir.filePath("a.md"));
    const QString row = "|$\\mathrm{SSE}=5784.7926, s=0,5, f(a, b)=\\left(1, 2\\right), R^2_{a=1}=0.6564$|![w](" + dir.filePath("wide.png") + ")|$\\sqrt{12345678901234567890123456789}$|x|y|z|\n";
    editor.setPlainText("|a|b|c|d|e|f|\n|-|-|-|-|-|-|\n" + row);
    view->refresh();
    QStringList sources;
    for (const auto &formula : std::as_const(view->m_formulas)) sources << formula.source;
    QCOMPARE(sources.mid(0, sources.size() - 1), QStringList({"$\\mathrm{SSE}=", "5784.7926,", " s=", "0,5,", " f(a, b)=", "\\left(1, 2\\right),", " R^2_{a=1}=", "0.6564$"}));
    QTRY_VERIFY_WITH_TIMEOUT(!view->toPlainText().contains('$'), 30000);
    int pictures = 0;
    for (auto block = view->document()->begin(); block.isValid(); block = block.next())
        for (auto it = block.begin(); !it.atEnd(); ++it)
            if (const auto format = it.fragment().charFormat(); format.isImageFormat())
            {
                ++pictures;
                view->document()->documentLayout()->blockBoundingRect(block);
                QVERIFY(format.toImageFormat().width() <= block.layout()->lineAt(0).width() + 1);
            }
    QCOMPARE(pictures, 10);
}

void Tests::terminalPanel()
{
    QTemporaryDir project;
    QVERIFY(project.isValid());
#ifdef FOLITEX_WINDOWS_TERMINAL
    // Stand in for PowerShell so the test never loads the user's profile.
    QTemporaryDir bin;
    QVERIFY(bin.isValid());
    QVERIFY(QFile::copy(qEnvironmentVariable("ComSpec"), bin.filePath("pwsh.exe")));
    const auto path = qgetenv("PATH");
    const auto restore = qScopeGuard([&] { qputenv("PATH", path); });
    qputenv("PATH", QDir::toNativeSeparators(bin.path()).toLocal8Bit() + ";" + path);
#else
    const auto shell = qgetenv("SHELL");
    const auto env = qgetenv("ENV");
    const auto history = qgetenv("HISTFILE");
    const auto restore = qScopeGuard([&]
    {
        if (shell.isNull()) qunsetenv("SHELL"); else qputenv("SHELL", shell);
        if (env.isNull()) qunsetenv("ENV"); else qputenv("ENV", env);
        if (history.isNull()) qunsetenv("HISTFILE"); else qputenv("HISTFILE", history);
    });
    qputenv("SHELL", "/bin/sh");
    qunsetenv("ENV");
    qputenv("HISTFILE", "/dev/null");
#endif

    Window window;
    window.openWorkspace(project.path());
    window.show();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto *panel = window.m_panel;
    auto *tab = window.m_shell;
    QStringList names;
    for (int i = 0; i < panel->count(); ++i) names << panel->tabText(i);
    QCOMPARE(names, QStringList({"Problems", "Output", "Agent", "Terminal", "Search", "Git"}));
    QVERIFY(!tab->running());
    auto *editor = window.currentEditor();
    QVERIFY(editor);
    editor->setFocus();
    auto toggle = [&] { QTest::keyClick(window.windowHandle(), Qt::Key_QuoteLeft, Qt::ControlModifier); };
    toggle();
    QVERIFY(panel->isVisible());
    QCOMPARE(panel->currentWidget(), tab);
    if (!tab->embedded())
    {
        QVERIFY(!tab->running() && tab->m_start->isHidden() && tab->m_external->isVisible());
        QSKIP("No embedded terminal");
    }
    QTRY_VERIFY(window.isInTerminal(QApplication::focusWidget()));
    const QPointer<QWidget> terminal = tab->terminalWidget();
    QVERIFY(terminal);
    QTest::keyClicks(QApplication::focusWidget(), "echo ready > shell.txt");
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo(project.filePath("shell.txt")).size() > 0, 15000);
    panel->setCurrentWidget(window.m_agent);
    QVERIFY(tab->running());
#ifdef FOLITEX_TERMINAL
    QTermWidget agent(0, window.m_agent);
#elif defined(FOLITEX_WINDOWS_TERMINAL)
    WindowsTerminal agent(window.m_agent);
#endif
#if defined(FOLITEX_TERMINAL) || defined(FOLITEX_WINDOWS_TERMINAL)
    agent.show();
    agent.setFocus();
    QTRY_VERIFY(window.isInTerminal(QApplication::focusWidget()));
#endif
    toggle();
    QCOMPARE(panel->currentWidget(), tab);
    QCOMPARE(tab->terminalWidget(), terminal.data());
    QTRY_VERIFY(window.isInTerminal(QApplication::focusWidget()));
    toggle();
    QVERIFY(!panel->isVisible());
    QTRY_VERIFY(editor->hasFocus());
    toggle();
    QTRY_VERIFY(window.isInTerminal(QApplication::focusWidget()));
    QCOMPARE(tab->terminalWidget(), terminal.data());
    QTest::keyClick(window.windowHandle(), Qt::Key_J, Qt::ControlModifier); // a new line in the prompt of an agent
    QVERIFY(panel->isVisible());
#ifdef FOLITEX_TERMINAL
    auto *term = qobject_cast<QTermWidget *>(terminal.data());
    QVERIFY(term);
    const int group = term->getForegroundProcessId();
    term->sendText("sleep 30\r");
    QTRY_VERIFY(term->getForegroundProcessId() != group);
    QTest::keyClick(window.windowHandle(), Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(term->getForegroundProcessId(), group);
    term->sendText("fg\r");
    QTRY_VERIFY(term->getForegroundProcessId() != group);
    QTest::keyClick(window.windowHandle(), Qt::Key_C, Qt::ControlModifier);
    QTRY_COMPARE(term->getForegroundProcessId(), group);
#endif
    QTest::keyClicks(QApplication::focusWidget(), "exit 7");
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Return);
    QTRY_VERIFY(!tab->running());
    QVERIFY2(tab->m_hint->text().startsWith("The shell exited"), qPrintable(tab->m_hint->text()));
    QCOMPARE(tab->m_start->text(), QString("Start"));
}

void Tests::markdownTyping()
{
    Editor editor;
    editor.resize(700, 400);
    editor.setMarkdown(true);
    editor.show();
    // "|" is the cursor, "[[…]]" would be a selection; both before and after.
    const auto set = [&](QString text)
    {
        const int at = int(text.indexOf(QChar(0x2038)));
        editor.setPlainText(text.remove(QChar(0x2038)));
        auto cursor = editor.textCursor();
        cursor.setPosition(at);
        editor.setTextCursor(cursor);
    };
    const auto now = [&] { return editor.toPlainText().insert(editor.textCursor().position(), QChar(0x2038)); };
    const auto press = [&](const QString &text, std::initializer_list<int> keys)
    {
        set(text);
        for (int key : keys) key == Qt::Key_Backtab ? QTest::keyClick(&editor, Qt::Key_Tab, Qt::ShiftModifier) : QTest::keyClick(&editor, Qt::Key(key));
        return now();
    };
    // Lists: the step is that of the item above, children go along, numbers follow.
    QCOMPARE(press("- a\n- b‸\n  - c", {Qt::Key_Tab}), QString("- a\n  - b‸\n    - c"));
    QCOMPARE(press("1. a\n2. b‸\n3. c", {Qt::Key_Tab}), QString("1. a\n   1. b‸\n2. c"));
    QCOMPARE(press("1. a\n   1. b‸\n2. c", {Qt::Key_Backtab}), QString("1. a\n2. b‸\n3. c"));
    QCOMPARE(press("- a\n    - x\n- b‸", {Qt::Key_Tab}), QString("- a\n    - x\n    - b‸"));
    QCOMPARE(press("> - a\n> - b‸", {Qt::Key_Tab}), QString("> - a\n>   - b‸"));
    QCOMPARE(press("1. a‸\n2. b\n   text\n\n3. c", {Qt::Key_Return}), QString("1. a\n2. ‸\n3. b\n   text\n\n4. c"));
    QCOMPARE(press("1. a‸\n1. b\n1. c", {Qt::Key_Return}), QString("1. a\n1. ‸\n1. b\n1. c"));
    QCOMPARE(press("1. a\n   - ‸", {Qt::Key_Return}), QString("1. a\n2. ‸"));
    QCOMPARE(press("- a\n- [ ] ‸", {Qt::Key_Backspace}), QString("- a\n‸"));
    QCOMPARE(press("1. a\n2. b‸\n3. c", {Qt::Key_Tab}), QString("1. a\n   1. b‸\n2. c"));
    editor.undoText();
    QCOMPARE(editor.toPlainText(), QString("1. a\n2. b\n3. c"));
    // A tab is an indent of four; code at the margin ends a list, code behind a mark belongs to it; 1. and 1) are two lists.
    QCOMPARE(press("1. a‸\n\t7. b", {Qt::Key_Return}), QString("1. a\n2. ‸\n\t7. b"));
    QCOMPARE(press("- a\n  - b‸\n  \t- c", {Qt::Key_Backtab}), QString("- a\n- b‸\n  - c"));
    QCOMPARE(press("1. a‸\n\n  ~~~\n  x\n  ~~~\n\n9. b", {Qt::Key_Return}), QString("1. a\n2. ‸\n\n  ~~~\n  x\n  ~~~\n\n9. b"));
    QCOMPARE(press("1. a‸\n2. ```\n   x\n   ```\n3. b", {Qt::Key_Return}), QString("1. a\n2. ‸\n3. ```\n   x\n   ```\n4. b"));
    QCOMPARE(press("- ~~~py\n  - a‸\n  ~~~", {Qt::Key_Return}).count('-'), 2);
    QCOMPARE(press("1. a‸\n\n1. b", {Qt::Key_Return}), QString("1. a\n1. ‸\n\n1. b"));
    QCOMPARE(press("1. a‸\n1) b", {Qt::Key_Return}), QString("1. a\n2. ‸\n1) b"));
    QCOMPARE(press("~~~\n$‸$\n~~~", {Qt::Key_Backspace}), QString("~~~\n‸$\n~~~"));
    // Code is left alone.
    QCOMPARE(press("```\n- a\n- b‸\n```", {Qt::Key_Return}), QString("```\n- a\n- b\n‸\n```"));
    // Fences and quotations.
    QCOMPARE(press("```py‸", {Qt::Key_Return}), QString("```py\n‸\n```"));
    QCOMPARE(press("```‸", {Qt::Key_Return}), QString("```\n‸\n```"));
    QCOMPARE(press("```py‸\nx\n```", {Qt::Key_Return}), QString("```py\n‸\nx\n```"));
    QCOMPARE(press("> a‸", {Qt::Key_Return}), QString("> a\n> ‸"));
    QCOMPARE(press("> a\n> ‸", {Qt::Key_Return}), QString("> a\n‸"));
    // Tables: cells, new rows, out of the last empty one; a \| is no border.
    const QString table = "| a\\|b | long |\n| --- | :-: |\n| x‸ | y |";
    QCOMPARE(press(table, {Qt::Key_Tab}).remove(QChar(0x2038)), QString("| a\\|b | long |\n| ---- | :--: |\n| x    |  y   |"));
    QCOMPARE(editor.textCursor().selectedText(), QString("y"));
    QTest::keyClick(&editor, Qt::Key_Tab);
    QCOMPARE(now(), QString("| a\\|b | long |\n| ---- | :--: |\n| x    |  y   |\n| ‸     |      |"));
    QTest::keyClick(&editor, Qt::Key_Return);
    QCOMPARE(now(), QString("| a\\|b | long |\n| ---- | :--: |\n| x    |  y   |\n\n‸"));
    QCOMPARE(press("a‸ | b\n--- | ---", {Qt::Key_Backtab}).remove(QChar(0x2038)), QString("| a   | b   |\n| --- | --- |"));
    QCOMPARE(press("not ‸| a table", {Qt::Key_Return}), QString("not \n‸| a table"));
    QCOMPARE(press("| a‸ |\n|---|\n> | b |", {Qt::Key_Tab}), QString("| a   |\n| --- |\n| ‸    |\n> | b |"));
    press("| a‸ |\n|---|\n" + QString("|x|\n").repeated(3000) + QString(3001, '|'), {Qt::Key_Tab}); // as a table: nine million cells
    QVERIFY(editor.toPlainText().size() < 20000);
    set("<!--‸ -->\nNext");
    editor.commentMarkdown();
    QCOMPARE(editor.toPlainText(), QString("\nNext"));
    QCOMPARE(press("> | a |\n> |---|\n> | x‸ | extra |", {Qt::Key_Tab}).remove(QChar(0x2038)), QString("> | a   |       |\n> | --- | ----- |\n> | x   | extra |"));
    set("| a | b‸ |\n|---|---|\n| 1 | 2 |");
    QVERIFY(editor.editTable(Editor::TableStep::AddColumn));
    QCOMPARE(editor.toPlainText(), QString("| a   | b   |     |\n| --- | --- | --- |\n| 1   | 2   |     |"));
    QVERIFY(editor.editTable(Editor::TableStep::Right));
    QVERIFY(editor.toPlainText().contains("| --- | --- | --: |"));
    QVERIFY(editor.editTable(Editor::TableStep::DeleteColumn) && editor.editTable(Editor::TableStep::DeleteRow));
    QCOMPARE(editor.toPlainText(), QString("| a   | b   |\n| --- | --- |\n| 1   | 2   |"));
    // Marks around and before words, links from the clipboard, comments.
    const auto choose = [&](const QString &text) { editor.setPlainText(text); editor.selectAll(); };
    choose("word");
    QTest::keyClicks(&editor, "**");
    QCOMPARE(editor.toPlainText(), QString("**word**"));
    QMimeData data;
    data.setText(" https://example.org/a_(b) ");
    choose("word");
    editor.insertFromMimeData(&data);
    QCOMPARE(editor.toPlainText(), QString("[word](<https://example.org/a_(b)>)"));
    for (const auto &[mark, result] : {std::pair{"#", "# a\n# b"}, {"#", "## a\n## b"}, {"-", "- ## a\n- ## b"}})
    {
        if (QString(result) == "# a\n# b") editor.setPlainText("a\nb");
        editor.selectAll();
        editor.markLines(mark);
        QCOMPARE(editor.toPlainText(), QString(result));
    }
    choose("- a\n- b");
    editor.markLines("- [ ]");
    QCOMPARE(editor.toPlainText(), QString("- [ ] a\n- [ ] b"));
    editor.markLines("- [ ]");
    editor.markLines(">");
    QCOMPARE(editor.toPlainText(), QString("> a\n> b"));
    editor.markLines(">");
    editor.toggleComment();
    QCOMPARE(editor.toPlainText(), QString("<!-- a\nb -->"));
    editor.toggleComment();
    QCOMPARE(editor.toPlainText(), QString("a\nb"));
    // Suggestions.
    auto *popup = editor.findChild<QCompleter *>()->popup();
    const auto type = [&](const QString &text, const QString &keys) { set(text); QTest::keyClicks(&editor, keys); };
    type("‸", "/quo");
    QVERIFY(popup->isVisible());
    QTest::keyClick(popup, Qt::Key_Return);
    QCOMPARE(now(), QString("> ‸"));
    type("‸", "/Quote"); // typed to its end
    QTest::keyClick(popup, Qt::Key_Return);
    QCOMPARE(now(), QString("> ‸"));
    type("> [!‸]", "NOTE");
    QTest::keyClick(popup, Qt::Key_Return);
    QCOMPARE(now(), QString("> [!NOTE]\n> ‸"));
    QTemporaryDir dir;
    write(dir.filePath("\U0001F600.png"), "");
    write(dir.filePath("a.md"), "");
    editor.setProperty("path", dir.filePath("a.md"));
    set("[x](\U0001F600‸)");
    editor.updateCompletion(true);
    QVERIFY(popup->isVisible());
    QTest::keyClick(popup, Qt::Key_Return);
    QCOMPARE(now(), QString("[x](\U0001F600.png‸)"));
    editor.setProperty("path", QVariant());
    type("‸", "/tab");
    QTest::keyClick(popup, Qt::Key_Return);
    QVERIFY(editor.toPlainText().startsWith("|   |"));
    type("and‸", "/or");
    QVERIFY(!popup->isVisible());
    type("‸", "```pyt");
    QVERIFY(popup->isVisible());
    QTest::keyClick(popup, Qt::Key_Return);
    QTest::keyClick(&editor, Qt::Key_Return);
    QCOMPARE(now(), QString("```python\n‸\n```"));
    type("‸", "```");
    QVERIFY(popup->isVisible());
    QTest::keyClick(popup, Qt::Key_Return);
    QCOMPARE(now(), QString("```\n‸\n```"));
    type("> ‸", "[!wa");
    QTest::keyClick(popup, Qt::Key_Return);
    QCOMPARE(now(), QString("> [!WARNING]\n> ‸"));
    // Colours: the patterns are valid and find their parts.
    editor.setPlainText("**bold** and *italic* `code`\n- [x] done");
    const auto formats = editor.document()->firstBlock().layout()->formats();
    QVERIFY(std::any_of(formats.begin(), formats.end(), [](const auto &range) { return range.format.fontWeight() == QFont::Bold; }));
    QVERIFY(std::any_of(formats.begin(), formats.end(), [](const auto &range) { return range.format.fontItalic(); }));
    const auto done = editor.document()->lastBlock().layout()->formats();
    QVERIFY(std::any_of(done.begin(), done.end(), [](const auto &range) { return range.format.fontStrikeOut() && range.start == 6; }));
    // None of it reaches LaTeX.
    editor.setMarkdown(false);
    QCOMPARE(press("- a\n- b‸", {Qt::Key_Return}), QString("- a\n- b\n‸"));
}

void Tests::severalCursors()
{
    Editor editor;
    editor.resize(600, 400);
    editor.show();
    const auto key = [&](Qt::Key key, Qt::KeyboardModifiers modifiers = Qt::NoModifier) { QTest::keyClick(&editor, key, modifiers); };
    const auto at = [&](int from, int to) { auto cursor = editor.textCursor(); cursor.setPosition(from); cursor.setPosition(to, QTextCursor::KeepAnchor); editor.setTextCursor(cursor); };
    // The same word in three places, typed over; the next time round there is no other.
    editor.setPlainText("one two one\nthree one");
    at(1, 1);
    for (int i = 0; i < 4; ++i) editor.addNextOccurrence();
    QCOMPARE(editor.m_cursors.size(), 2);
    QTest::keyClicks(&editor, "ab");
    QCOMPARE(editor.toPlainText(), QString("ab two ab\nthree ab"));
    key(Qt::Key_Backspace);
    QCOMPARE(editor.toPlainText(), QString("a two a\nthree a"));
    key(Qt::Key_Home);
    QCOMPARE(editor.m_cursors.size(), 1); // two met at the start of the line
    QTest::keyClicks(&editor, "- ");
    QCOMPARE(editor.toPlainText(), QString("- a two a\n- three a"));
    key(Qt::Key_Escape);
    QVERIFY(editor.m_cursors.isEmpty());
    // Selections that touch keep their order, and one undo takes a letter back everywhere.
    editor.setPlainText("aaaa");
    at(0, 2);
    editor.addNextOccurrence();
    QTest::keyClicks(&editor, "x");
    QCOMPARE(editor.toPlainText(), QString("xx"));
    editor.undoText();
    QCOMPARE(editor.toPlainText(), QString("aaaa"));
    QVERIFY(editor.m_cursors.isEmpty());
    // Lines: one below the other, copied and pasted line by line, with an input method, around words.
    editor.setPlainText("ab\ncd\nef");
    at(0, 0);
    editor.addCursor(1);
    editor.addCursor(1);
    key(Qt::Key_Right, Qt::ShiftModifier);
    key(Qt::Key_X, Qt::ControlModifier);
    QCOMPARE(editor.toPlainText(), QString("b\nd\nf"));
    QCOMPARE(QApplication::clipboard()->text(), QString("a\nc\ne"));
    key(Qt::Key_End);
    key(Qt::Key_V, Qt::ControlModifier);
    QCOMPARE(editor.toPlainText(), QString("ba\ndc\nfe"));
    QInputMethodEvent composing("o", {}), done;
    QApplication::sendEvent(&editor, &composing);
    QCOMPARE(editor.m_cursors.size(), 2);
    done.setCommitString("\u00f4");
    QApplication::sendEvent(&editor, &done);
    QCOMPARE(editor.toPlainText(), QString("ba\u00f4\ndc\u00f4\nfe\u00f4"));
    key(Qt::Key_Left, Qt::ShiftModifier);
    QTest::keyClicks(&editor, "(");
    QCOMPARE(editor.toPlainText(), QString("ba(\u00f4)\ndc(\u00f4)\nfe(\u00f4)"));
    key(Qt::Key_Right);
    key(Qt::Key_Return);
    QCOMPARE(editor.toPlainText().count('\n'), 5);
    // Changes that touch: words to delete that are one, selections made backwards.
    editor.setPlainText("keep abcdef");
    at(8, 8);
    auto second = editor.textCursor();
    second.setPosition(11);
    editor.useCursor(second);
    key(Qt::Key_Backspace, Qt::ControlModifier);
    QCOMPARE(editor.toPlainText(), QString("keep "));
    editor.setPlainText("aaaa");
    at(2, 0);
    editor.addNextOccurrence();
    QTest::keyClicks(&editor, "x");
    QCOMPARE(editor.toPlainText(), QString("xx"));
    // Lines that are selected come back whole.
    editor.setPlainText("a\nb--a\nb");
    at(0, 3);
    editor.addNextOccurrence();
    key(Qt::Key_X, Qt::ControlModifier);
    QCOMPARE(editor.toPlainText(), QString("--"));
    key(Qt::Key_V, Qt::ControlModifier);
    QCOMPARE(editor.toPlainText(), QString("a\nb--a\nb"));
    // An input method rewrites a letter only where it stands, and one undo brings selected words back.
    const auto compose = [&](const QString &preedit, const QString &commit, int from = 0, int length = 0)
    {
        QInputMethodEvent event(preedit, {});
        event.setCommitString(commit, from, length);
        QApplication::sendEvent(&editor, &event);
    };
    editor.setPlainText("o\n\U0001F389\no");
    at(4, 4);
    for (int place : {1, 6}) { auto cursor = editor.textCursor(); cursor.setPosition(place); editor.useCursor(cursor); }
    compose({}, "\u00f4", -1, 1);
    QCOMPARE(editor.toPlainText(), QString("\u00f4\n\U0001F389\n\u00f4"));
    compose({}, {}, -1, 1);
    QCOMPARE(editor.toPlainText(), QString("\n\U0001F389\n"));
    editor.setPlainText("one one");
    at(0, 3);
    editor.addNextOccurrence();
    compose("o", {});
    compose({}, "\u00f4");
    QCOMPARE(editor.toPlainText(), QString("\u00f4 \u00f4"));
    editor.undoText();
    QCOMPARE(editor.toPlainText(), QString("one one"));
    editor.setPlainText("aaaa");
    at(0, 2);
    editor.addNextOccurrence();
    compose("o", {});
    compose({}, "\u00f4");
    QCOMPARE(editor.toPlainText(), QString("\u00f4\u00f4"));
    editor.undoText();
    QCOMPARE(editor.toPlainText(), QString("aaaa"));
    editor.setPlainText("ab\nab"); // only the last has two letters before it, then a letter behind both
    at(1, 1);
    auto after = editor.textCursor();
    after.setPosition(2);
    editor.useCursor(after);
    compose({}, "X", -2, 2);
    QCOMPARE(editor.toPlainText(), QString("X\nab"));
    editor.setPlainText("ab\nab");
    at(1, 1);
    after.setPosition(4);
    editor.useCursor(after);
    compose({}, "X", 0, 1);
    QCOMPARE(editor.toPlainText(), QString("aX\naX"));
    // A cursor in lines that are folded away is gone.
    editor.setPlainText("\\section{A}\nsecret\n\\section{B}\nb");
    at(12, 12);
    editor.addCursor(1);
    editor.addCursor(1);
    QVERIFY(editor.toggleFold(0));
    QTest::keyClicks(&editor, "X");
    QVERIFY(editor.toPlainText().contains("\nsecret\n"));
    // Far apart.
    editor.setPlainText(QString("some words on a line\n").repeated(2000));
    at(0, 0);
    auto end = editor.textCursor();
    end.movePosition(QTextCursor::End);
    editor.useCursor(end);
    QTest::keyClicks(&editor, "abcdefghij");
    QVERIFY(editor.toPlainText().startsWith("abcdefghij") && editor.toPlainText().endsWith("abcdefghij"));
    // Alt+click adds and takes away; a plain click leaves one; any other command works at one cursor.
    editor.setPlainText("first\nsecond\nthird");
    at(0, 0);
    const auto place = [&](int line) { return editor.cursorRect(QTextCursor(editor.document()->findBlockByNumber(line))).center(); };
    QTest::mouseClick(editor.viewport(), Qt::LeftButton, Qt::AltModifier, place(2));
    QCOMPARE(editor.m_cursors.size(), 1);
    QCOMPARE(editor.textCursor().blockNumber(), 2);
    QTest::mouseClick(editor.viewport(), Qt::LeftButton, Qt::AltModifier, place(0));
    QVERIFY(editor.m_cursors.isEmpty());
    editor.addCursor(-1);
    QTest::mouseClick(editor.viewport(), Qt::LeftButton, {}, place(1));
    QVERIFY(editor.m_cursors.isEmpty());
    editor.addCursor(1);
    editor.duplicateLines();
    QVERIFY(editor.m_cursors.isEmpty());
}

// One file that needs no other: a PDF with the text in it, and HTML without anything a document could run.
void Tests::markdownExport()
{
    QTemporaryDir dir;
    QImage red(40, 20, QImage::Format_RGB32);
    red.fill(Qt::red);
    QVERIFY(red.save(dir.filePath("red.png")));
    write(dir.filePath("secret.txt"), "TOPSECRET");
    {
        QPdfWriter page(dir.filePath("page.png")); // a PDF is no picture, whatever it is called
        QPainter(&page).drawText(100, 100, "TOPSECRET");
    }
    QVERIFY(red.scaled(100, 4000).save(dir.filePath("tall.png")));
    Editor editor;
    editor.setMarkdown(true);
    editor.setProperty("path", dir.filePath("note.md"));
    QString text = "---\nx: 1\n---\n# Ghi ch\u00fa & k\u1ebft qu\u1ea3\n\nSome **bold** <b>html</b> [site](https://example.com/?a=1&b=2), [bad](javascript:alert(1)) and `a<b`.\n\n![red](red.png) ![no](secret.txt)\n\n![tall](tall.png)\n\n"
        "> [!WARNING]\n> Careful.\n\n- one\n  1. inner\n- [x] done\n\n| a | b |\n|---|--:|\n| 1 | 2 |\n\n```python\nif x < 1:\n\n    pass\n```\n\n```sh\nls\n```\n\n<script>alert(2)</script>\n\n"
        "[sly](< javascript:void(0)>) [x](<vbscript:x>) [up](../b%20c.md#d) ![page](page.png)\n\n1. first\n   > quoted\n2. second\n\n>     inside\n\n    outside\n\n# A\n\n# A-1\n\n# A\n\n";
    for (int i = 0; i < 60; ++i)
    {
        text += QString("## Part %1\n\n").arg(i) + QString("word ").repeated(40 + i * 7) + QString("end%1.\n\n").arg(i);
        if (i % 3 == 0) text += "| head | b |\n|---|---|\n" + QString("| cell | 2 |\n").repeated(i == 30 ? 90 : 5) + '\n';
    }
    editor.setPlainText(text);
    QSignalSpy notice(&editor, &Editor::notice);
    setLightTheme(false);
    for (const QString name : {"out.html", "out.pdf"}) editor.exportMarkdown(dir.filePath(name));
    QTRY_COMPARE(notice.size(), 2);
    QCOMPARE(notice[0][0].toString(), "Exported out.html");
    QCOMPARE(notice[1][0].toString(), "Exported out.pdf");
    QVERIFY(!lightTheme());
    QFile file(dir.filePath("out.html"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QString html = QString::fromUtf8(file.readAll());
    for (const QString &part : {"<title>Ghi ch\u00fa &amp; k\u1ebft qu\u1ea3</title>", "<h1 id=\"ghi-ch\u00fa--k\u1ebft-qu\u1ea3\">", "<strong>bold</strong>", "<a href=\"https://example.com/?a=1&amp;b=2\">site</a>", "<code>a&lt;b</code>",
             "src=\"data:image/png;base64,", "class=\"callout\"", "<ul>\n<li>one\n<ol>\n<li>inner</li></ol>\n</li>\n<li class=\"task\"><input type=\"checkbox\" disabled checked> done</li></ul>",
             "<th style=\"text-align:right\">b</th>", "x &lt; ", "</code></pre>\n<pre><code>ls</code></pre>", ">sly x <a href=\"../b%20c.md#d\">up</a> page<", "inside</code></pre>\n</blockquote>\n<pre><code>outside", "id=\"a\"", "id=\"a-1\"", "id=\"a-2\"", "background:#FFFFFF"})
        QVERIFY2(html.contains(part), qPrintable(part + "\n" + html.section("<body>", 1).left(3000)));
    if (QLibraryInfo::version() >= QVersionNumber(6, 12)) // older ones make the quotation an item of its own
        QVERIFY(html.contains("<li>first<blockquote>\n<p>quoted</p>\n</blockquote>\n</li>\n<li>second</li>"));
    else QVERIFY(html.contains("quoted"));
    for (const QString &part : {"javascript:", "vbscript:", "<script", "TOPSECRET", "VE9QU0VDUkVU", "x: 1"}) QVERIFY2(!html.contains(part), qPrintable(part));
    const auto pdf = Poppler::Document::load(dir.filePath("out.pdf"));
    QVERIFY(pdf && pdf->numPages() > 3);
    QCOMPARE(pdf->info("Title"), "Ghi ch\u00fa & k\u1ebft qu\u1ea3");
    QString all;
    for (int i = 0; i < pdf->numPages(); ++i)
    {
        // A heading never ends a page: behind it comes at least its text, and then the number of the page.
        const std::unique_ptr<Poppler::Page> page(pdf->page(i));
        const QStringList lines = page->text({}).trimmed().split('\n');
        QCOMPARE(lines.last().trimmed(), QString::number(i + 1));
        QVERIFY2(!lines.value(lines.size() - 2).startsWith("Part "), qPrintable(lines.join('\n')));
        QVERIFY2(!lines.value(0).startsWith("cell"), qPrintable(lines.join('\n'))); // a table goes on under its head
        all += page->text({}) + '\n';
    }
    for (int i = 0; i < 60; ++i) QVERIFY2(all.contains(QString("end%1.").arg(i)), qPrintable(QString("lost: %1").arg(i)));
    QCOMPARE(all.count("cell"), 19 * 5 + 90);
    QVERIFY(all.contains("Careful."));
    editor.exportMarkdown(dir.filePath("nowhere/out.pdf"));
    QTRY_COMPARE(notice.size(), 3);
    QVERIFY(notice[2][0].toString().startsWith("Could not write out.pdf"));
    QVERIFY(QTest::qWaitFor([&] { return !editor.findChild<QWidget *>("markdownExport"); }));
    // By the menu: beside the source, and never over a document that is open.
    write(dir.filePath("menu.md"), "# Menu\n");
    Window window;
    window.show();
    QVERIFY(!window.m_exportMenu->actions().first()->isEnabled());
    QVERIFY(window.openSource(dir.filePath("menu.md")));
    const auto choose = [&](const QString &name)
    {
        QTimer::singleShot(0, &window, [&window, name]
        {
            auto *dialog = window.findChild<QFileDialog *>();
            if (!name.isEmpty()) dialog->selectFile(name);
            static_cast<QDialog *>(dialog)->accept();
        });
        window.m_exportMenu->actions().last()->trigger();
    };
    const bool native = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    choose({});
    QTRY_VERIFY(QFileInfo::exists(dir.filePath("menu.html")));
    QTRY_COMPARE(window.m_status->text(), "Exported menu.html");
    QVERIFY(window.openSource(dir.filePath("menu.html")));
    QVERIFY(window.openSource(dir.filePath("menu.md")));
    QTimer::singleShot(200, &window, [] { if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) box->button(QMessageBox::Yes)->click(); });
    choose({});
    QVERIFY(window.m_status->text().startsWith("menu.html is open here"));
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, native);
}

void Tests::markdownExtras()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("a.md");
    write(path, "Good :tada: at 10:30:15, :no_such: and `:tada:`\n\n```python\na = 1\n  b\n```\n\n```mermaid\nflowchart LR\n  A --> B\n```\n\nEnd\n");
    QDir(dir.path()).mkdir("notes");
    write(dir.filePath("notes/My plan.md"), "Before\n\n# The *big* plan\n");
    QSettings().setValue("markdownView", "read");
#ifndef Q_OS_WIN
    // Stands in for mmdr.
    QTemporaryDir bin;
    QImage drawing(40, 20, QImage::Format_ARGB32);
    drawing.fill(Qt::red);
    QVERIFY(drawing.save(bin.filePath("red.png")));
    write(bin.filePath("mmdr"), QString("#!/bin/sh\nread -r first\n[ \"$first $1 $2 $3 $4\" = 'flowchart LR -i - -o out.png' ] && grep -q background config.json && grep -q 'sans-serif' config.json && [ \"$9 ${10}\" = '-t dark' ] && cp '%1' \"$4\"\n").arg(bin.filePath("red.png")).toUtf8());
    QVERIFY(QFile::setPermissions(bin.filePath("mmdr"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    const QByteArray oldPath = qgetenv("PATH");
    qputenv("PATH", bin.path().toUtf8() + ':' + oldPath);
    const auto restore = qScopeGuard([&] { qputenv("PATH", oldPath); });
#endif
    Window window;
    window.resize(1000, 700);
    window.show();
    QVERIFY(window.openSource(path));
    auto *editor = window.currentEditor();
    auto *view = editor->findChild<MarkdownView *>();
    QCOMPARE(view->m_code.size(), 2); // one behind the other, yet two boxes
    QVERIFY(view->codeBox(view->m_code[0]).bottom() + 4 < view->codeBox(view->m_code[1]).top());
    QVERIFY(view->toPlainText().startsWith("Good \U0001F389 at 10:30:15, :no_such: and :tada:"));
#ifndef Q_OS_WIN
    QTRY_VERIFY(!view->toPlainText().contains("flowchart"));
    QCOMPARE(view->m_code.size(), 1);
#endif
    // The button over the code under the pointer.
    auto *copy = view->findChild<QToolButton *>("copyCode");
    QVERIFY(!copy->isVisible());
    const auto point = [&]
    {
        const QPointF at = view->codeBox(view->m_code.first()).center();
        QMouseEvent move(QEvent::MouseMove, at, view->viewport()->mapToGlobal(at), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(view->viewport(), &move);
        return copy->isVisible();
    };
    QTRY_VERIFY(point());
    QTest::mouseClick(copy, Qt::LeftButton);
    QCOMPARE(QApplication::clipboard()->text(), QString("a = 1\n  b"));
#ifndef Q_OS_WIN
    for (auto block = view->document()->begin(); block.isValid(); block = block.next())
        if (!MarkdownView::diagramIn(block).isEmpty()) view->showCopy(view->cursorRect(QTextCursor(block)).center());
    QVERIFY(copy->isVisible());
    QTest::mouseClick(copy, Qt::LeftButton);
    QCOMPARE(QApplication::clipboard()->text(), QString("flowchart LR\n  A --> B"));
#endif
    // Fences shown as code keep their words; a view that is closed while a diagram is drawn does not hear of it.
    editor->setPlainText("Text\n\n    ~~~python\n    x\n    ~~~\n");
    view->refresh();
    QVERIFY(view->toPlainText().contains("~~~python\nx"));
    // :emoji and [[note while writing.
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    editor->setReading(false);
    editor->setFocus();
    QTRY_COMPARE(QApplication::focusWidget(), editor);
    editor->setPlainText("a b a");
    QTest::keyClick(editor, Qt::Key_J, Qt::AltModifier);
    QTest::keyClick(editor, Qt::Key_J, Qt::AltModifier);
    QCOMPARE(editor->m_cursors.size(), 1);
    auto *popup = editor->findChild<QCompleter *>()->popup();
    editor->setPlainText("");
    QTest::keyClicks(editor, ":tad");
    QVERIFY(popup->isVisible());
    QTest::keyClick(popup, Qt::Key_Return);
    QCOMPARE(editor->toPlainText(), QString("\U0001F389"));
    editor->setPlainText("");
    QTest::keyClicks(editor, "| :--");
    QVERIFY(!popup->isVisible());
    editor->setPlainText("");
    QTest::keyClicks(editor, "[[plan");
    QVERIFY(popup->isVisible());
    QTest::keyClick(popup, Qt::Key_Return);
    QCOMPARE(editor->toPlainText(), QString("[The big plan](notes/My%20plan.md)"));
#ifndef Q_OS_WIN
    write(bin.filePath("mmdr"), "#!/bin/sh\nexec sleep 5\n");
    {
        Editor closing;
        closing.setMarkdown(true);
        closing.setPlainText("```mermaid\npie\n```\n");
        closing.show();
        closing.setReading(true);
        QTest::qWait(100);
    }
#endif
    editor->document()->setModified(false);
    QSettings().remove("markdownView");
}

void Tests::markdownBeside()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("a.md"), tex = dir.filePath("a.tex");
    write(path, "# One\n\n![](<a b.svg>) [x](<c d.md>)\n\n    $not$ math\n\n" + QByteArray("text\n\n").repeated(200) + "# Two\n");
    write(tex, "\\documentclass{article}\n");
    write(dir.filePath("a b.svg"), "<svg xmlns='http://www.w3.org/2000/svg' width='20' height='10'><rect width='20' height='10'/></svg>");
    QSettings().setValue("markdownView", "split");
    Window window;
    window.resize(1200, 700);
    window.show();
    QVERIFY(window.openSource(tex));
    QVERIFY(window.m_pdfPane->isVisible());
    QVERIFY(window.openSource(path));
    auto *editor = window.currentEditor();
    QVERIFY(editor->beside() && !editor->reading() && editor->wordWrap());
    QVERIFY(!window.m_pdfPane->isVisible()); // it would be empty
    auto *view = editor->findChild<MarkdownView *>();
    QVERIFY(view->isVisible());
    QVERIFY(editor->viewport()->geometry().right() <= view->geometry().left());
    QCOMPARE(view->geometry().right(), editor->width() - 1);
    QVERIFY(view->m_formulas.isEmpty() && view->toPlainText().contains("$not$ math"));
    QCOMPARE(view->m_pictures.size(), 1);
    // The page follows the text and its scrolling.
    editor->setFocus();
    QTest::keyClicks(editor, "x");
    QTRY_VERIFY(view->toPlainText().startsWith("x# One") || view->toPlainText().startsWith("xOne"));
    editor->verticalScrollBar()->setValue(editor->verticalScrollBar()->maximum());
    QTRY_VERIFY(view->verticalScrollBar()->value() > 1000);
    view->setFocus();
    const QString before = editor->toPlainText();
    QTest::keyClicks(view, "y");
    QCOMPARE(editor->toPlainText(), before);
    window.resize(900, 600);
    QTRY_COMPARE(view->geometry().right(), editor->width() - 1);
    // Ctrl+E reads and comes back here; the other tab has its pane again.
    window.m_readAction->trigger();
    QVERIFY(editor->reading() && view->width() == editor->width());
    window.m_readAction->trigger();
    QVERIFY(editor->beside());
    window.m_tabs->setCurrentIndex(0);
    QVERIFY(window.currentEditor()->latex() && window.m_pdfPane->isVisible() && !window.currentEditor()->wordWrap());
    // Focus over a change of tabs, and a PDF from a build, leave the page its room.
    window.toggleZen();
    window.m_tabs->setCurrentIndex(1);
    window.toggleZen();
    QVERIFY(!window.m_pdfPane->isVisible());
    window.openPdf(dir.filePath("none.pdf"), false);
    QVERIFY(!window.m_pdfPane->isVisible());
    window.m_tabs->setCurrentIndex(0);
    QVERIFY(window.m_pdfPane->isVisible());
    window.m_tabs->setCurrentIndex(1);
    QVERIFY(!window.m_pdfPane->isVisible());
    // A drawing that names another file is not opened.
    write(dir.filePath("a b.svg"), "<svg xmlns='http://www.w3.org/2000/svg' xmlns:xlink='http://www.w3.org/1999/xlink' width='20' height='10'><image xlink:href='//folitex.invalid/a.png' width='9' height='9'/></svg>");
    QVERIFY(view->load(dir.filePath("a b.svg"), 100).isNull());
    QVERIFY(view->load(dir.path(), 100).isNull());
    editor->document()->setModified(false);
    QSettings().remove("markdownView");
}

void Tests::agentPanel()
{
#ifdef Q_OS_WIN
    const QString executableSuffix = ".cmd";
#else
    const QString executableSuffix;
#endif
    QTemporaryDir bin;
    QFile fake(bin.filePath("codex" + executableSuffix));
    QVERIFY(fake.open(QIODevice::WriteOnly));
    fake.write("#!/bin/sh\n");
    fake.close();
    fake.setPermissions(fake.permissions() | QFileDevice::ExeOwner);
    const QByteArray path = qgetenv("PATH");
    qputenv("PATH", bin.path().toUtf8());
    const auto agents = AgentPanel::installedAgents();
    qputenv("PATH", path);
    bool found = false;
    for (const auto &agent : agents) found |= agent.name == "Codex" && agent.program == fake.fileName();
    QVERIFY(found);

    Window window;
    QTemporaryDir project;
    window.openWorkspace(project.path());
    QCOMPARE(window.m_panel->tabText(2), QString("Agent"));
    window.m_panel->setCurrentIndex(2); // refreshes; the hint names the folder the agent runs in
    QVERIFY(!window.m_agent->running());
    QCOMPARE(window.m_agent->directory(), project.path());

    // A first prompt goes where each CLI takes it.
    QFile gemini(bin.filePath("gemini" + executableSuffix));
    QVERIFY(gemini.open(QIODevice::WriteOnly));
    gemini.close();
    gemini.setPermissions(gemini.permissions() | QFileDevice::ExeOwner);
    qputenv("PATH", bin.path().toUtf8());
    window.m_agent->refresh();
    qputenv("PATH", path);
    auto *combo = window.m_agent->m_agents;
    combo->setCurrentIndex(combo->findText("Gemini CLI"));
    QCOMPARE(window.m_agent->command("fix it"), QStringList({"-i", "fix it"}));
    combo->setCurrentIndex(combo->findText("Codex"));
    QCOMPARE(window.m_agent->command("fix it"), QStringList({"fix it"}));
    QVERIFY(window.m_agent->command({}).isEmpty());

    // Text an agent changes on disk is tinted until the next key press.
    const QString source = project.filePath("main.tex");
    write(source, "a\nb\nc\n");
    QVERIFY(window.openSource(source));
    auto *editor = window.currentEditor();
    auto tinted = [editor]
    {
        for (const auto &selection : editor->extraSelections())
            if (selection.cursor.selectedText().contains("agent")) return true;
        return false;
    };
    write(source, "a\nb by agent\nc\n");
    QTRY_VERIFY_WITH_TIMEOUT(editor->toPlainText().contains("by agent"), 3000);
    QVERIFY(tinted());
    QTest::keyClick(editor, Qt::Key_Right);
    QVERIFY(!tinted());
}

void Tests::windowsPortableUpdate()
{
#ifndef Q_OS_WIN
    QSKIP("Windows portable updater only");
#else
    const QByteArray json = R"({"tag_name":"v0.10.2","draft":false,"prerelease":false,"assets":[{
      "name":"FoliTeX-0.10.2-windows-x64.zip",
      "size":1024,
      "browser_download_url":"https://github.com/aquistusfami/FoliTeX/releases/download/v0.10.2/FoliTeX-0.10.2-windows-x64.zip",
      "digest":"sha256:2d711642b726b04401627ca9fbac32f5c8530fb1903cc4db02258717921a4881"},{
      "name":"FoliTeX-0.10.2-windows-x64.zip.sig",
      "browser_download_url":"https://github.com/aquistusfami/FoliTeX/releases/download/v0.10.2/FoliTeX-0.10.2-windows-x64.zip.sig"}]})";
    using namespace WindowsUpdate;
    QCOMPARE(parseRelease(json, "0.10.1").size, qint64(1024));
    QCOMPARE(parseRelease(json, "0.10.2").size, qint64(0));
    QCOMPARE(parseRelease(json, "0.11.0").size, qint64(0));
    auto changed = json;
    QCOMPARE(parseRelease(changed.replace("https://github.com/", "https://example.invalid/"), "0.10.1").size, qint64(0));
    changed = json;
    QCOMPARE(parseRelease(changed.replace("sha256:", "sha1:"), "0.10.1").size, qint64(0));
    changed = json;
    QCOMPARE(parseRelease(changed.replace("\"prerelease\":false", "\"prerelease\":true"), "0.10.1").size, qint64(0));
    changed = json;
    QCOMPARE(parseRelease(changed.replace("x64.zip.sig\",\n", "x64.zip.txt\",\n"), "0.10.1").size, qint64(0)); // no signature

    // Made by packaging/windows/sign-update.sh with a throwaway key.
    const QByteArray key = "f3ebaaeaaa6f70b2d3668edc1d74563bbd68516675093a1fca2a495841fab43587c4527882121a840bd7cc28db0d6601bcfca637b1d62a4f866964e28d5aef01";
    const QByteArray signature = "fd2a425b54fe992d11148dc22bee71f6ca934f022b79910e52a91c0be7f9fec90a0b5a0eeecc1c6232b845fad274fb9b407885205fdb60be0b421925ea411c97";
    auto release = parseRelease(json, "0.10.1");
    QVERIFY(signatureValid(release, signature, key));
    QVERIFY(!signatureValid(release, signature, {}));
    QVERIFY(!signatureValid(release, {}, key));
    auto wrong = signature;
    wrong[5] = wrong[5] == '0' ? '1' : '0';
    QVERIFY(!signatureValid(release, wrong, key));
    release.version = "0.10.3"; // an old package offered as a newer version
    QVERIFY(!signatureValid(release, signature, key));
    release = parseRelease(json, "0.10.1");
    release.sha256[0] = release.sha256[0] == '0' ? '1' : '0';
    QVERIFY(!signatureValid(release, signature, key));
    QVERIFY(downloadLocationAllowed(QUrl("https://release-assets.githubusercontent.com/file?test=1")));
    QVERIFY(!downloadLocationAllowed(QUrl("http://release-assets.githubusercontent.com/file")));
    QVERIFY(!downloadLocationAllowed(QUrl("https://release-assets.githubusercontent.com.example.invalid/file")));
    QVERIFY(!downloadLocationAllowed(QUrl("https://user@release-assets.githubusercontent.com/file")));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QString stagingPath;
    QCOMPARE(testSecureStaging(dir.path(), stagingPath), QString());
    QVERIFY(!stagingPath.isEmpty());
    QVERIFY(!QFileInfo::exists(stagingPath));
    QVERIFY(!testSecureStaging(dir.filePath("nonexistent"), stagingPath).isEmpty());
    const auto zip = dir.filePath("update.zip");
    auto writeZip = [&](const QString &extra)
    {
        auto *archive = archive_write_new();
        QCOMPARE(archive_write_set_format_zip(archive), ARCHIVE_OK);
        QCOMPARE(archive_write_open_filename_w(archive, zip.toStdWString().c_str()), ARCHIVE_OK);
        QList<QPair<QString, QByteArray>> files{
            {"FoliTeX/folitex.exe", "fixture"},
            {"FoliTeX/folitex-updater.exe", "fixture"},
            {"FoliTeX/folitex-portable-files.txt", "FoliTeX Windows portable 1\nfolitex.exe\nfolitex-updater.exe\n"}
        };
        if (!extra.isEmpty()) files.append({extra, "unexpected"});
        for (const auto &[path, contents] : files)
        {
            auto *entry = archive_entry_new();
            archive_entry_set_pathname(entry, path.toUtf8());
            archive_entry_set_filetype(entry, AE_IFREG);
            archive_entry_set_perm(entry, 0644);
            archive_entry_set_size(entry, contents.size());
            QCOMPARE(archive_write_header(archive, entry), ARCHIVE_OK);
            QCOMPARE(archive_write_data(archive, contents.constData(), contents.size()), contents.size());
            archive_entry_free(entry);
        }
        QCOMPARE(archive_write_free(archive), ARCHIVE_OK);
    };
    writeZip({});
    QCOMPARE(stagePackage(zip, dir.filePath("good")), QString());
    const QStringList bad = {"FoliTeX/../escaped", "FoliTeX/FOlITEX.exe", "FoliTeX/NUL.txt", "FoliTeX/doc.tex"};
    for (qsizetype i = 0; i < bad.size(); ++i)
    {
        writeZip(bad[i]);
        QVERIFY(!stagePackage(zip, dir.filePath("bad-" + QString::number(i))).isEmpty());
    }
    QVERIFY(!QFileInfo::exists(dir.filePath("escaped")));

    // Clean up after earlier updates, but only folders that are ours, unused and hold nothing else.
    const auto staging = [&](const QString &digit) { return dir.filePath(".folitex-update-" + QString(8, digit[0]) + "-1111-1111-1111-111111111111"); };
    writeZip({});
    for (const QString digit : {"a", "b", "c"})
    {
        QCOMPARE(stagePackage(zip, staging(digit)), QString());
        QVERIFY(QDir().rename(staging(digit) + "/FoliTeX", staging(digit) + "/previous"));
        write(staging(digit) + "/folitex-updater.exe", "fixture");
    }
    write(staging("b") + "/previous/my-thesis.tex", "keep");
    QVERIFY(QDir().mkpath(dir.filePath(".folitex-update-notes")));
    HANDLE inUse = CreateFileW(QDir::toNativeSeparators(staging("c")).toStdWString().c_str(), FILE_LIST_DIRECTORY,
        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    QVERIFY(inUse != INVALID_HANDLE_VALUE);
    removeOldUpdates(dir.path());
    QVERIFY(!QFileInfo::exists(staging("a")));
    QVERIFY(QFileInfo::exists(staging("b") + "/previous/my-thesis.tex"));
    QVERIFY(QFileInfo::exists(staging("c") + "/previous/folitex.exe"));
    QVERIFY(QFileInfo::exists(dir.filePath(".folitex-update-notes")));
    CloseHandle(inUse);
    removeOldUpdates(dir.path());
    QVERIFY(!QFileInfo::exists(staging("c")));
#endif
}
void Tests::windowsAgentTerminal()
{
#ifndef FOLITEX_WINDOWS_TERMINAL
    QSKIP("Windows embedded terminal is unavailable");
#else
    QTemporaryDir bin, project;
    QVERIFY(bin.isValid());
    QVERIFY(project.isValid());
    write(bin.filePath("claude.cmd"), "@echo off\r\necho Terminal fixture ready\r\nset /p LINE=\r\n"
        "if \"%LINE%\"==\"fixture input\" echo ok>terminal-result.txt\r\n");
    const auto path = qgetenv("PATH");
    const auto restore = qScopeGuard([&] { qputenv("PATH", path); });
    qputenv("PATH", bin.path().toUtf8() + ';' + path);
    AgentPanel panel([&] { return project.path(); });
    panel.resize(800, 300);
    panel.show();
    const int index = panel.m_agents->findText("Claude Code");
    QVERIFY(index >= 0);
    panel.m_agents->setCurrentIndex(index);
    panel.start();
    QVERIFY(panel.running());
    QPointer<WindowsTerminal> terminal = qobject_cast<WindowsTerminal *>(panel.terminalWidget());
    QVERIFY(terminal);
    QTRY_VERIFY_WITH_TIMEOUT(terminal && terminal->screenText().contains("Terminal fixture ready"), 30000 /* a busy CI runner starts cmd.exe slowly */);
    panel.send("fixture input");
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(project.filePath("terminal-result.txt")), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(!panel.running(), 5000);
    panel.start();
    terminal = qobject_cast<WindowsTerminal *>(panel.terminalWidget());
    QTRY_VERIFY_WITH_TIMEOUT(terminal && terminal->screenText().contains("Terminal fixture ready"), 30000);
    // Pasted line breaks reach the program as Enter once confirmed, and do nothing when declined.
    auto pasteLines = [&](QMessageBox::StandardButton answer)
    {
        bool asked = false;
        QTimer::singleShot(200, this, [&]
        {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            asked = box;
            if (box) box->button(answer)->click();
        });
        terminal->paste("first\r\nsecond part\n", true);
        return asked;
    };
    QFile::remove(project.filePath("terminal-result.txt"));
    write(bin.filePath("claude.cmd"), "@echo off\r\nfor /l %%i in (1,1,300) do echo row-%%i.\r\necho Rows done\r\n"
        "set /p A=\r\nset /p B=\r\n>terminal-result.txt echo %A%/%B%\r\nset /p C=\r\n");
    panel.start();
    terminal = qobject_cast<WindowsTerminal *>(panel.terminalWidget());
    QTRY_VERIFY_WITH_TIMEOUT(terminal && terminal->screenText().contains("Rows done"), 10000);
    QVERIFY(!terminal->screenText().contains("row-100."));
    // Scroll back to lines that have left the screen, select one and copy it.
    auto wheel = [&](int steps)
    {
        const QPointF at(20, 20);
        QWheelEvent event(at, terminal->mapToGlobal(at), {}, {0, 120 * steps}, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(terminal, &event);
    };
    for (int i = 0; i < 100 && !terminal->screenText().contains("row-100."); ++i) wheel(1);
    const auto lines = terminal->screenText().split('\n');
    const auto line = lines.indexOf("row-100.");
    QVERIFY(line >= 0);
    QCOMPARE(lines.value(line + 1), QString("row-101."));
    const QFontMetrics metrics(terminal->font());
    const int y = int(line) * metrics.height() + metrics.height() / 2;
    QTest::mousePress(terminal, Qt::LeftButton, {}, {0, y});
    QMouseEvent drag(QEvent::MouseMove, QPointF(terminal->width() - 1, y), terminal->mapToGlobal(QPointF(terminal->width() - 1, y)),
                     Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(terminal, &drag);
    QCOMPARE(terminal->selectedText(), QString("row-100."));
    QTest::keyClick(terminal, Qt::Key_C, Qt::ControlModifier);
    QCOMPARE(QGuiApplication::clipboard()->text(), QString("row-100."));
    QVERIFY(terminal->selectedText().isEmpty());
    QVERIFY(panel.running()); // Ctrl+C copied and did not interrupt
    QVERIFY(pasteLines(QMessageBox::Cancel));
    QTest::qWait(300);
    QVERIFY(!QFileInfo::exists(project.filePath("terminal-result.txt")));
    QVERIFY(pasteLines(QMessageBox::Yes));
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo(project.filePath("terminal-result.txt")).size() > 0, 5000);
    QFile result(project.filePath("terminal-result.txt"));
    QVERIFY(result.open(QIODevice::ReadOnly));
    QCOMPARE(result.readAll().trimmed(), QByteArray("first/second part"));
    QVERIFY(terminal->screenText().contains("Rows done")); // pasting returned to the live screen
    const QSignalSpy stopped(terminal, &WindowsTerminal::finished);
    terminal->stop();
    QTRY_COMPARE_WITH_TIMEOUT(stopped.size(), 1, 5000);
    QVERIFY(!panel.running());
#endif
}

void Tests::agentTerminal()
{
#ifndef FOLITEX_TERMINAL
    QSKIP("built without qtermwidget; Start would open an external terminal");
#else
    // A stand-in agent: records its arguments, folder and every submitted line; "quit" exits.
    QTemporaryDir bin, project;
    const QString log = bin.filePath("log");
    QFile fake(bin.filePath("claude"));
    QVERIFY(fake.open(QIODevice::WriteOnly));
    fake.write("#!/bin/sh\n"
               "printf '%s\\n' \"$@\" > \"$FOLITEX_FAKE_LOG.args\"\n"
               "pwd > \"$FOLITEX_FAKE_LOG.cwd\"\n"
               "echo \"$TERM\" > \"$FOLITEX_FAKE_LOG.term\"\n"
               "echo $$ > \"$FOLITEX_FAKE_LOG.pid\"\n"
               "while IFS= read -r line; do\n"
               "  [ \"$line\" = quit ] && exit 130\n"
               "  printf '%s\\n' \"$line\" >> \"$FOLITEX_FAKE_LOG.input\"\n"
               "done\n");
    fake.close();
    fake.setPermissions(fake.permissions() | QFileDevice::ExeOwner);
    qputenv("FOLITEX_FAKE_LOG", log.toUtf8());
    auto read = [](const QString &path) { QFile file(path); return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString(); };

    Window window;
    window.resize(1000, 700);
    window.show();
    window.openWorkspace(project.path());
    const QByteArray path = qgetenv("PATH");
    // Kept for the whole test: showing the Agent tab re-scans PATH, and must find the stand-in again.
    qputenv("PATH", bin.path().toUtf8() + ":" + path);
    window.m_agent->refresh();
    auto *combo = window.m_agent->m_agents;
    combo->setCurrentIndex(combo->findText("Claude Code"));
    QCOMPARE(window.m_agent->program(), fake.fileName());

    // Fix with agent: unsaved edits are saved first, then the agent starts with the prompt.
    const QString source = project.filePath("main.tex");
    write(source, "\\documentclass{article}\n\\begin{document}\n\\foo\n\\end{document}\n");
    QVERIFY(window.openSource(source));
    auto *editor = window.currentEditor();
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText("% unsaved\n");
    window.m_problems = {Problem{source, 3, true, "Undefined control sequence.\n\\foo"}};
    window.fixWithAgent(0);
    QVERIFY(!editor->document()->isModified());
    QVERIFY(read(source).contains("% unsaved"));
    // The panel grows so the agent's TUI gets usable room, and the terminal follows its size.
    QVERIFY(window.m_vertical->sizes().value(1) * 100 >= (window.m_vertical->sizes().value(0) + window.m_vertical->sizes().value(1)) * 44);
    auto *terminal = qobject_cast<QTermWidget *>(window.m_agent->terminalWidget());
    QVERIFY(terminal);
    QTRY_VERIFY_WITH_TIMEOUT(terminal->screenLinesCount() >= 12, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(!read(log + ".args").isEmpty(), 5000);
    QVERIFY(window.m_agent->running());
    QCOMPARE(window.m_panel->currentWidget(), window.m_agent);
    const QString args = read(log + ".args");
    QCOMPARE(args.count('\n'), 1); // one argument, on one line
    QVERIFY(args.contains("error at main.tex:3: 'Undefined control sequence. \\foo'"));
    QVERIFY(args.contains("latexmk -cd -pdf -synctex=1 -interaction=nonstopmode -outdir=.folitex-build main.tex"));
    QCOMPARE(read(log + ".cwd").trimmed(), QFileInfo(project.path()).canonicalFilePath());
    QCOMPARE(read(log + ".term").trimmed(), QString("xterm-256color"));

    // Later prompts are typed into the running agent and submitted, on one line.
    window.askAgent("first part\n  second part");
    QTRY_COMPARE_WITH_TIMEOUT(read(log + ".input"), QString("first part second part\n"), 5000);
    window.askAgent("next question");
    QTRY_COMPARE_WITH_TIMEOUT(read(log + ".input"), QString("first part second part\nnext question\n"), 5000);

    // When the agent exits, even with an error, the panel shows Start again and no dialog; a new start replaces the old args.
    bool asked = false;
    QTimer watch;
    connect(&watch, &QTimer::timeout, &watch, [&] { if (auto *dialog = QApplication::activeModalWidget()) { asked = true; dialog->close(); } });
    watch.start(50);
    window.m_agent->send("quit");
    QTRY_VERIFY_WITH_TIMEOUT(!window.m_agent->running(), 5000);
    QVERIFY(!asked);
    const QString ended = read(log + ".pid");
    QCOMPARE(window.m_agent->m_start->text(), QString("Start"));
    window.m_agent->start();
    QTRY_VERIFY_WITH_TIMEOUT(read(log + ".args").isEmpty() || read(log + ".args") == "\n", 5000); // no prompt this time
    QVERIFY(window.m_agent->running());
    QTRY_VERIFY_WITH_TIMEOUT(read(log + ".pid") != ended && read(log + ".pid").endsWith('\n'), 5000);
    // In a container nothing may collect an ended orphan, so a zombie counts as ended.
    auto alive = [&, stat = "/proc/" + read(log + ".pid").trimmed() + "/stat"] { const QString line = read(stat); return !line.isEmpty() && !line.contains(") Z "); };
    QVERIFY(alive());
    window.m_agent->stop();
    QVERIFY(!window.m_agent->running());
    QTRY_VERIFY_WITH_TIMEOUT(!alive(), 5000); // the agent itself, not only its shell
    qputenv("PATH", path);
    qunsetenv("FOLITEX_FAKE_LOG");
#endif
}

// --- Task A: editor jumps, selection bar labels, Go to definition ---

void Tests::problemJumpFollowsEdits()
{
    QTemporaryDir dir;
    const QString source = dir.filePath("doc.tex");
    write(source, "line 1\nline 2\nline 3\nline 4\nline 5\nline 6\nline 7\n");

    Window window;
    QVERIFY(window.openSource(source));
    auto *editor = window.currentEditor();
    window.setProblems({Problem{source, 5, true, "Undefined control sequence."}}, dir.path(), false);
    QCOMPARE(editor->markLine(5), 5);
    QCOMPARE(editor->markLine(99), -1);

    // Insert two lines above line 5; both markLine() and F8 / goToProblem follow the shift.
    QTextCursor top(editor->document());
    top.setPosition(0);
    top.insertText("added 1\nadded 2\n");
    QCOMPARE(editor->markLine(5), 7);
    window.goToProblem(0);
    QCOMPARE(editor->lineNumber(), 7);

    // Without a mark (e.g. file changed on disk since the build), goToProblem falls back to build line.
    editor->setProblems({});
    QCOMPARE(editor->markLine(5), -1);
    window.goToProblem(0);
    QCOMPARE(editor->lineNumber(), 5);
}

void Tests::goToLineCentresOffscreen()
{
    Editor editor;
    editor.resize(600, 300);
    editor.setPlainText(QString("line\n").repeated(300));
    editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor));
    QTest::qWait(20);

    editor.goToLine(200);
    QCOMPARE(editor.lineNumber(), 200);
    const int height = editor.viewport()->height();
    const int centreDown = editor.cursorRect().center().y();
    QVERIFY2(centreDown >= height / 3 && centreDown <= 2 * height / 3,
        qPrintable(QString("expected centre in [%1, %2], got %3").arg(height / 3).arg(2 * height / 3).arg(centreDown)));

    // Jumping to a line already inside the viewport leaves the scrollbar untouched.
    const int scrollBefore = editor.verticalScrollBar()->value();
    editor.goToLine(201);
    QCOMPARE(editor.lineNumber(), 201);
    QCOMPARE(editor.verticalScrollBar()->value(), scrollBefore);

    // Jumping upward to an off-screen line also centres it.
    editor.goToLine(50);
    QCOMPARE(editor.lineNumber(), 50);
    const int centreUp = editor.cursorRect().center().y();
    QVERIFY2(centreUp >= height / 3 && centreUp <= 2 * height / 3,
        qPrintable(QString("expected centre in [%1, %2], got %3").arg(height / 3).arg(2 * height / 3).arg(centreUp)));
}

void Tests::selectionBarLabels()
{
    Editor editor;
    auto *bar = editor.findChild<QFrame *>("selectionBar");
    QVERIFY(bar);
    QToolButton *emphasis = nullptr;
    QToolButton *typewriter = nullptr;
    for (auto *button : bar->findChildren<QToolButton *>())
    {
        QVERIFY(button->text() != "E" && button->text() != "tt");
        if (button->accessibleName() == "Emphasis · Ctrl+Shift+E") emphasis = button;
        if (button->accessibleName() == "Typewriter · Ctrl+Shift+T") typewriter = button;
    }
    QVERIFY(emphasis && typewriter);
    QCOMPARE(emphasis->text(), QString("e"));
    QCOMPARE(emphasis->toolTip(), QString("Emphasis · Ctrl+Shift+E"));
    QVERIFY(emphasis->font().italic());
    QCOMPARE(typewriter->text(), QString("T"));
    QCOMPARE(typewriter->toolTip(), QString("Typewriter · Ctrl+Shift+T"));
    QVERIFY(typewriter->font().styleHint() == QFont::Monospace && typewriter->font().fixedPitch());

    editor.setPlainText("hello world");
    auto cursor = editor.textCursor();
    cursor.setPosition(0);
    cursor.setPosition(5, QTextCursor::KeepAnchor);
    editor.setTextCursor(cursor);
    emphasis->click();
    QCOMPARE(editor.toPlainText(), QString("\\emph{hello} world"));

    editor.setPlainText("hello world");
    cursor = editor.textCursor();
    cursor.setPosition(6);
    cursor.setPosition(11, QTextCursor::KeepAnchor);
    editor.setTextCursor(cursor);
    typewriter->click();
    QCOMPARE(editor.toPlainText(), QString("hello \\texttt{world}"));
}

void Tests::goToDefinition()
{
    QTemporaryDir dir;
    const QString rootPath = QDir::cleanPath(dir.filePath("root.tex"));
    const QString secPath = QDir::cleanPath(dir.filePath("sec.tex"));
    const QString bibPath = QDir::cleanPath(dir.filePath("refs.bib"));
    write(rootPath,
        "\\documentclass{article}\n"
        "\\bibliography{refs}\n"
        "\\begin{document}\n"
        "\\input{sec}\n"
        "See \\ref{eq:a}, \\eqref{eq:a}, \\autoref{eq:a}, \\cref{eq:a}, \\pageref{eq:a}.\n"
        "Cite \\cite{x,knuth84}, \\citep[see][p. 2]{knuth84}, \\textcite{knuth84}.\n"
        "Missing \\ref{no:such} and \\cite{no:bib}.\n"
        "\\end{document}\n");
    write(secPath,
        "\\section{Intro}\n"
        "\\begin{equation}\n"
        "  x = 1 \\label{eq:a}\n"
        "\\end{equation}\n");
    write(bibPath,
        "% bibliography\n"
        "@book{other,\n"
        "  title={Other}\n"
        "}\n"
        "@article{knuth84,\n"
        "  title={Literate programming}\n"
        "}\n");

    Window window;
    QVERIFY(window.openSource(rootPath));
    auto *rootEditor = window.currentEditor();
    auto placeOn = [](Editor *ed, const QString &needle, int offset = 0)
    {
        const int pos = ed->toPlainText().indexOf(needle);
        QVERIFY2(pos >= 0, qPrintable("missing needle: " + needle));
        QTextCursor c(ed->document());
        c.setPosition(pos + offset);
        ed->setTextCursor(c);
    };
    QAction *goDef = nullptr;
    for (QAction *action : window.actions())
        if (action->text() == "Go to definition") goDef = action;
    QVERIFY(goDef);
    QCOMPARE(goDef->shortcut(), QKeySequence("F12"));

    // \ref and variants resolve to sec.tex line 3.
    QString path;
    int line = 0;
    for (const QString &needle : {"\\ref{eq:a}", "\\eqref{eq:a}", "\\autoref{eq:a}", "\\cref{eq:a}", "\\pageref{eq:a}"})
    {
        placeOn(rootEditor, needle, needle.indexOf("eq:a") + 2);
        QVERIFY(rootEditor->definitionAt(path, line));
        QCOMPARE(path, secPath);
        QCOMPARE(line, 3);
    }

    // Multi-key \cite{x,knuth84}: caret in knuth84 resolves to refs.bib line 5; caret in x fails.
    placeOn(rootEditor, "\\cite{x,knuth84}", 10); // inside knuth84
    QVERIFY(rootEditor->definitionAt(path, line));
    QCOMPARE(path, bibPath);
    QCOMPARE(line, 5);
    placeOn(rootEditor, "\\cite{x,knuth84}", 6); // on x
    QVERIFY(!rootEditor->definitionAt(path, line));

    // Optional-arg and biblatex cite variants.
    placeOn(rootEditor, "\\citep[see][p. 2]{knuth84}", 20);
    QVERIFY(rootEditor->definitionAt(path, line));
    QCOMPARE(path, bibPath);
    QCOMPARE(line, 5);
    placeOn(rootEditor, "\\textcite{knuth84}", 12);
    QVERIFY(rootEditor->definitionAt(path, line));
    QCOMPARE(path, bibPath);
    QCOMPARE(line, 5);

    // Unknown keys return false and F12 reports "No definition found".
    placeOn(rootEditor, "\\ref{no:such}", 7);
    QVERIFY(!rootEditor->definitionAt(path, line));
    goDef->trigger();
    QCOMPARE(window.currentEditor(), rootEditor);
    QCOMPARE(window.m_status->text(), QString("No definition found"));

    // F12 opens sec.tex at line 3 and follows unsaved edits in open tabs.
    placeOn(rootEditor, "\\ref{eq:a}", 7);
    goDef->trigger();
    auto *secEditor = window.currentEditor();
    QCOMPARE(QDir::cleanPath(secEditor->property("path").toString()), secPath);
    QCOMPARE(secEditor->lineNumber(), 3);

    QTextCursor top(secEditor->document());
    top.setPosition(0);
    top.insertText("% extra 1\n% extra 2\n"); // moves \label{eq:a} to line 5 (unsaved)
    QVERIFY(window.openSource(rootPath));
    placeOn(rootEditor, "\\ref{eq:a}", 7);
    goDef->trigger();
    QCOMPARE(window.currentEditor(), secEditor);
    QCOMPARE(secEditor->lineNumber(), 5);

    // F12 on \cite{x,knuth84} opens refs.bib at line 5.
    QVERIFY(window.openSource(rootPath));
    placeOn(rootEditor, "\\cite{x,knuth84}", 10);
    goDef->trigger();
    QCOMPARE(QDir::cleanPath(window.currentEditor()->property("path").toString()), bibPath);
    QCOMPARE(window.currentEditor()->lineNumber(), 5);
}

// --- Task B: forward-SyncTeX landing ---
void Tests::forwardSyncLandingAndHighlight()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("sync.pdf");
    {
        QPdfWriter writer(path);
        writer.setPageSize(QPageSize(QPageSize::A4));
        QPainter painter(&writer);
        writer.newPage();
        writer.newPage();
    }
    PdfView viewer;
    viewer.resize(500, 400);
    QSignalSpy loaded(&viewer, &PdfView::documentReady);
    QSignalSpy scales(&viewer, &PdfView::scaleChanged);
    viewer.show();
    QVERIFY(QTest::qWaitForWindowExposed(&viewer));
    viewer.open(path);
    QTRY_COMPARE_WITH_TIMEOUT(loaded.size(), 1, 5000);
    QVERIFY(!scales.isEmpty());
    const double scale = scales.last().first().toDouble();
    const QSizeF a4 = QPageSize(QPageSize::A4).sizePoints();
    const double dpr = viewer.devicePixelRatioF();

    viewer.syncTo(2, 240.0);
    QCOMPARE(viewer.currentPage(), 2);
    const double pageHeight = qRound(a4.height() * scale * dpr) / dpr;
    const double page2Top = qRound((qRound(24.0 * dpr) / dpr + pageHeight + 16.0) * dpr) / dpr;
    const double targetY = page2Top + 240.0 * scale - viewer.verticalScrollBar()->value();
    QVERIFY2(targetY >= 0 && targetY <= viewer.viewport()->height() / 2.0,
        qPrintable(QString("targetY=%1 viewportH=%2").arg(targetY).arg(viewer.viewport()->height())));
    QVERIFY(viewer.syncMarkVisible());
    viewer.viewport()->repaint();
    QTRY_VERIFY_WITH_TIMEOUT(!viewer.syncMarkVisible(), 1600);

    // Zoomed wider than the viewport: x >= 0 scrolls horizontally so x is visible; default x < 0 does not.
    viewer.setZoom(2.5);
    QVERIFY(viewer.horizontalScrollBar()->maximum() > 0);
    viewer.horizontalScrollBar()->setValue(0);
    viewer.syncTo(2, 240.0);
    QCOMPARE(viewer.horizontalScrollBar()->value(), 0);
    const double zoomedScale = scales.last().first().toDouble();
    viewer.syncTo(2, 240.0, 480.0);
    QVERIFY(viewer.horizontalScrollBar()->value() > 0);
    const double docWidth = std::max(double(viewer.viewport()->width()), a4.width() * zoomedScale + 48.0);
    const double pageWidth = qRound(a4.width() * zoomedScale * dpr) / dpr;
    const double pageLeft = qRound((docWidth - pageWidth) / 2.0 * dpr) / dpr;
    const double targetX = pageLeft + 480.0 * zoomedScale - viewer.horizontalScrollBar()->value();
    QVERIFY2(targetX >= 0 && targetX <= viewer.viewport()->width(),
        qPrintable(QString("targetX=%1 viewportW=%2").arg(targetX).arg(viewer.viewport()->width())));
    QVERIFY(viewer.syncMarkVisible());
    {
        auto restoreTheme = qScopeGuard([] { setLightTheme(false); });
        setLightTheme(true);
        viewer.viewport()->repaint();
    }

    // Presentation mode keeps its current behaviour without showing a sync band.
    viewer.setPresentation(true);
    viewer.syncTo(3, 240.0, 100.0);
    QCOMPARE(viewer.currentPage(), 3);
    QVERIFY(!viewer.syncMarkVisible());
}

void Tests::forwardSyncPendingAndCancelled()
{
    QTemporaryDir dir;
    auto makePdf = [](const QString &path, int pages)
    {
        QPdfWriter writer(path);
        writer.setPageSize(QPageSize(QPageSize::A4));
        QPainter painter(&writer);
        for (int i = 1; i < pages; ++i) writer.newPage();
    };
    const QString a = dir.filePath("a.pdf");
    const QString b = dir.filePath("b.pdf");
    makePdf(a, 3);
    makePdf(b, 3);

    PdfView viewer;
    viewer.resize(500, 400);
    QSignalSpy loaded(&viewer, &PdfView::documentReady);
    QSignalSpy scales(&viewer, &PdfView::scaleChanged);
    viewer.show();
    QVERIFY(QTest::qWaitForWindowExposed(&viewer));

    // A syncTo issued before load completion is applied once the document finishes loading.
    viewer.open(a);
    viewer.syncTo(2, 260.0);
    QTRY_COMPARE_WITH_TIMEOUT(loaded.size(), 1, 5000);
    QCOMPARE(viewer.currentPage(), 2);
    QVERIFY(viewer.syncMarkVisible());
    const double scale = scales.last().first().toDouble();
    const double dpr = viewer.devicePixelRatioF();
    const double pageHeight = qRound(QPageSize(QPageSize::A4).sizePoints().height() * scale * dpr) / dpr;
    const double page2Top = qRound((qRound(24.0 * dpr) / dpr + pageHeight + 16.0) * dpr) / dpr;
    const double targetY = page2Top + 260.0 * scale - viewer.verticalScrollBar()->value();
    QVERIFY(targetY >= 0 && targetY <= viewer.viewport()->height() / 2.0);

    // A pending request is dropped when a newer open() starts.
    viewer.open(a);
    viewer.syncTo(3, 260.0);
    viewer.open(b);
    QTRY_COMPARE_WITH_TIMEOUT(loaded.size(), 2, 5000);
    QCOMPARE(viewer.currentPage(), 1);
    QCOMPARE(viewer.verticalScrollBar()->value(), 0);
    QVERIFY(!viewer.syncMarkVisible());

#ifndef Q_OS_WIN
    // Window::forwardSync parses x: and passes it along with page and y:.
    QTemporaryDir bin;
    const QString tex = dir.filePath("doc.tex");
    write(tex, "\\documentclass{article}\n\\begin{document}\nhello\n\\end{document}\n");
    QFile fake(bin.filePath("synctex"));
    QVERIFY(fake.open(QIODevice::WriteOnly));
    fake.write("#!/bin/sh\nprintf 'Output:a.pdf\\nSyncTeX result begin\\nPage:2\\nx:480\\ny:260\\nSyncTeX result end\\n'\n");
    fake.close();
    fake.setPermissions(fake.permissions() | QFileDevice::ExeOwner);

    const QByteArray oldPath = qgetenv("PATH");
    auto restore = qScopeGuard([&] { qputenv("PATH", oldPath); });
    qputenv("PATH", bin.path().toUtf8() + ":" + oldPath);

    Window window;
    window.resize(900, 600);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.openSource(tex));
    QSignalSpy winLoaded(window.pdfView(), &PdfView::documentReady);
    // forwardSync only syncs against the document's own build output.
    const QString built = BuildRunner::pdfPath(tex);
    QVERIFY(QDir().mkpath(QFileInfo(built).absolutePath()));
    QVERIFY(QFile::copy(a, built));
    window.openPdf(built);
    QTRY_COMPARE_WITH_TIMEOUT(winLoaded.size(), 1, 5000);
    window.pdfView()->setZoom(2.5);
    QVERIFY(window.pdfView()->horizontalScrollBar()->maximum() > 0);
    window.pdfView()->horizontalScrollBar()->setValue(0);
    window.forwardSync();
    QTRY_VERIFY_WITH_TIMEOUT(window.pdfView()->currentPage() == 2 && window.pdfView()->syncMarkVisible(), 3000);
    QVERIFY(window.pdfView()->horizontalScrollBar()->value() > 0);
#endif
}

void Tests::goToPageKeepsTopPlacementWithoutMark()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("pages.pdf");
    {
        QPdfWriter writer(path);
        writer.setPageSize(QPageSize(QPageSize::A4));
        QPainter painter(&writer);
        writer.newPage();
        writer.newPage();
    }
    PdfView viewer;
    viewer.resize(500, 400);
    QSignalSpy loaded(&viewer, &PdfView::documentReady);
    QSignalSpy scales(&viewer, &PdfView::scaleChanged);
    viewer.show();
    QVERIFY(QTest::qWaitForWindowExposed(&viewer));
    viewer.open(path);
    QTRY_COMPARE_WITH_TIMEOUT(loaded.size(), 1, 5000);
    QVERIFY(!scales.isEmpty());
    const double scale = scales.last().first().toDouble();
    const double dpr = viewer.devicePixelRatioF();
    const double pageHeight = qRound(QPageSize(QPageSize::A4).sizePoints().height() * scale * dpr) / dpr;
    double y = qRound(24.0 * dpr) / dpr;
    y = qRound((y + pageHeight + 16.0) * dpr) / dpr;
    const double page3Top = qRound((y + pageHeight + 16.0) * dpr) / dpr;

    viewer.goToPage(3);
    QCOMPARE(viewer.currentPage(), 3);
    const double viewportTop = page3Top - viewer.verticalScrollBar()->value();
    QVERIFY2(viewportTop >= 0 && viewportTop <= 40.0,
        qPrintable(QString("page3 viewportTop=%1").arg(viewportTop)));
    QVERIFY(!viewer.syncMarkVisible());

    // Shift+F7 inverse-syncs from the viewport centre: page 3, a point inside it.
    int page = 0;
    QPointF centre;
    QVERIFY(viewer.viewCentre(page, centre));
    QCOMPARE(page, 3);
    const QSizeF a4 = QPageSize(QPageSize::A4).sizePoints();
    QVERIFY(centre.x() > 0 && centre.x() < a4.width());
    QVERIFY(centre.y() > 0 && centre.y() < a4.height());
}

// --- Task C ---

void Tests::pdfFollowsTabDocument()
{
    auto makePdf = [](const QString &path, const QString &label)
    {
        QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
        QPdfWriter writer(path);
        QPainter painter(&writer);
        painter.drawText(100, 100, label);
    };
    QTemporaryDir dirA, dirB, dirC;
    const QString mainA = dirA.filePath("main.tex");
    const QString chapterA = dirA.filePath("chapter.tex");
    const QString mainB = dirB.filePath("main.tex");
    const QString mainC = dirC.filePath("main.tex");
    write(mainA, "\\documentclass{article}\n\\begin{document}\nA\n\\end{document}\n");
    write(chapterA, "% !TeX root = main.tex\nChapter A\n");
    write(mainB, "\\documentclass{article}\n\\begin{document}\nB\n\\end{document}\n");
    write(mainC, "\\documentclass{article}\n\\begin{document}\nC\n\\end{document}\n");
    const QString pdfA = BuildRunner::pdfPath(mainA);
    const QString pdfB = BuildRunner::pdfPath(mainB);
    makePdf(pdfA, "Doc A");
    makePdf(pdfB, "Doc B");

    Window window;
    QSignalSpy loads(window.pdfView(), &PdfView::loadRequested);
    QVERIFY(window.openSource(mainA));
    QCOMPARE(QFileInfo(window.pdfView()->path()), QFileInfo(pdfA));
    QCOMPARE(loads.size(), 1);

    // Same-root tab does not reopen the PDF.
    QVERIFY(window.openSource(chapterA));
    QCOMPARE(QFileInfo(window.pdfView()->path()), QFileInfo(pdfA));
    QCOMPARE(loads.size(), 1);

    // Switching between same-root tabs does not reopen.
    window.m_tabs->setCurrentIndex(0);
    QCOMPARE(loads.size(), 1);
    window.m_tabs->setCurrentIndex(1);
    QCOMPARE(loads.size(), 1);

    // Opening a tab from another project switches the PDF.
    QVERIFY(window.openSource(mainB));
    QCOMPARE(QFileInfo(window.pdfView()->path()), QFileInfo(pdfB));
    QCOMPARE(loads.size(), 2);

    // Switching back to project A switches the PDF back.
    window.m_tabs->setCurrentIndex(0);
    QCOMPARE(QFileInfo(window.pdfView()->path()), QFileInfo(pdfA));
    QCOMPARE(loads.size(), 3);

    // A document of another project with no PDF yet does not stand beside project A's.
    window.setProblems({{mainA, 1, false, "odd"}}, dirA.path(), true);
    QVERIFY(window.openSource(mainC));
    QVERIFY(window.pdfView()->path().isEmpty());
    QCOMPARE(window.m_pageCount->text(), QString("No PDF"));
    QVERIFY(window.m_problems.isEmpty());
    // One the user opens stays, and forwardSync refuses to sync against it.
    window.openPdf(pdfA);
    QCOMPARE(QFileInfo(window.pdfView()->path()), QFileInfo(pdfA));
    window.forwardSync();
    QCOMPARE(window.m_status->text(), QString("Build this document first: the PDF shown belongs to another document."));
}

void Tests::syncProcessReplacesOlderRun()
{
#ifdef Q_OS_WIN
    QSKIP("shell script stand-in for synctex");
#else
    QTemporaryDir bin;
    QFile fake(bin.filePath("synctex"));
    QVERIFY(fake.open(QIODevice::WriteOnly));
    fake.write("#!/bin/sh\n"
               "if [ \"$1\" = slow ]; then sleep 0.4; printf 'FIRST'; else printf 'SECOND'; fi\n");
    fake.close();
    fake.setPermissions(fake.permissions() | QFileDevice::ExeOwner);

    const QByteArray oldPath = qgetenv("PATH");
    auto restore = qScopeGuard([&] { qputenv("PATH", oldPath); });
    qputenv("PATH", bin.path().toUtf8() + ":" + oldPath);

    Window window;
    QStringList results;
    window.syncProcess({"slow"}, [&](const QString &out) { results << "first:" + out; });
    window.syncProcess({"fast"}, [&](const QString &out) { results << "second:" + out; });
    QTRY_COMPARE_WITH_TIMEOUT(results.size(), 1, 3000);
    QCOMPARE(results, QStringList({"second:SECOND"}));
    QTest::qWait(500);
    QCOMPARE(results, QStringList({"second:SECOND"}));
#endif
}

void Tests::outputLogPreservesScroll()
{
    Window window;
    window.resize(900, 600);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.showPanel();
    window.m_panel->setCurrentWidget(window.m_log);
    QCoreApplication::processEvents();

    QString bulk;
    for (int i = 0; i < 200; ++i) bulk += QString("line %1\n").arg(i);
    emit window.m_runner.output(bulk);
    QCoreApplication::processEvents();

    auto *bar = window.m_log->verticalScrollBar();
    QVERIFY(bar->maximum() > 0);
    QCOMPARE(bar->value(), bar->maximum());

    // Scrolled to top: new output must not yank the scroll bar.
    bar->setValue(0);
    QCOMPARE(bar->value(), 0);
    emit window.m_runner.output("extra 1\nextra 2\nextra 3\n");
    QCoreApplication::processEvents();
    QCOMPARE(bar->value(), 0);

    // At bottom: new output follows to the new maximum.
    bar->setValue(bar->maximum());
    const int beforeMax = bar->maximum();
    emit window.m_runner.output("tail 1\ntail 2\ntail 3\ntail 4\n");
    QCoreApplication::processEvents();
    QVERIFY(bar->maximum() > beforeMax);
    QCOMPARE(bar->value(), bar->maximum());
}

void Tests::panelKeyboardNavigation()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("main.tex");
    write(path, "line 1\nline 2\nline 3\nline 4\nline 5\n");

    Window window;
    window.resize(1000, 700);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.openSource(path));
    auto *editor = window.currentEditor();
    QVERIFY(editor);

    window.setProblems({Problem{path, 4, true, "Undefined control sequence"}}, dir.path(), false);
    window.showPanel();
    window.m_panel->setCurrentWidget(window.m_problemsView);
    QCOMPARE(window.m_problemsView->topLevelItemCount(), 1);
    auto *group = window.m_problemsView->topLevelItem(0);
    QCOMPARE(group->childCount(), 1);
    auto *row = group->child(0);

    // Enter on a problem row jumps to that line and focuses the editor.
    window.m_problemsView->setFocus();
    window.m_problemsView->setCurrentItem(row);
    QTest::keyClick(window.m_problemsView, Qt::Key_Return);
    QTRY_VERIFY(editor->hasFocus());
    QCOMPARE(editor->lineNumber(), 4);

    // Escape in Problems returns focus to the editor.
    window.m_problemsView->setFocus();
    QTRY_VERIFY(window.m_problemsView->hasFocus());
    QTest::keyClick(window.m_problemsView, Qt::Key_Escape);
    QTRY_VERIFY(editor->hasFocus());

    // Escape in Output returns focus to the editor.
    window.m_panel->setCurrentWidget(window.m_log);
    window.m_log->setFocus();
    QTRY_VERIFY(window.m_log->hasFocus());
    QTest::keyClick(window.m_log, Qt::Key_Escape);
    QTRY_VERIFY(editor->hasFocus());

    // Escape in PDF view returns focus to the editor.
    window.m_pdf->setFocus();
    QTRY_VERIFY(window.m_pdf->hasFocus());
    QTest::keyClick(window.m_pdf, Qt::Key_Escape);
    QTRY_VERIFY(editor->hasFocus());

#ifdef FOLITEX_TERMINAL
    // Escape inside the Agent terminal widget is not intercepted.
    auto *term = new QTermWidget(0, window.m_agent);
    QVERIFY(window.isInTerminal(term));
    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QVERIFY(!window.eventFilter(term, &esc));
    delete term;
#endif
}

void Tests::buildStatusElapsedAndStalePdf()
{
#ifdef Q_OS_WIN
    QSKIP("shell script stand-in for latexmk");
#else
    QTemporaryDir bin, project;
    const QString main = project.filePath("main.tex");
    write(main, "\\documentclass{article}\n\\begin{document}\nHello\n\\end{document}\n");
    const QString pdf = BuildRunner::pdfPath(main);
    QVERIFY(QDir().mkpath(QFileInfo(pdf).absolutePath()));
    {
        QPdfWriter writer(pdf);
        QPainter painter(&writer);
        painter.drawText(100, 100, "Good build");
    }

    QFile fake(bin.filePath("latexmk"));
    QVERIFY(fake.open(QIODevice::WriteOnly));
    fake.write("#!/bin/sh\n"
               "if [ \"$FOLITEX_FAKE_BUILD\" = fail ]; then sleep 2; exit 1; fi\n"
               "exit 0\n");
    fake.close();
    fake.setPermissions(fake.permissions() | QFileDevice::ExeOwner);

    const QByteArray oldPath = qgetenv("PATH");
    auto restore = qScopeGuard([&]
    {
        qputenv("PATH", oldPath);
        qunsetenv("FOLITEX_FAKE_BUILD");
    });
    qputenv("PATH", bin.path().toUtf8() + ":" + oldPath);

    Window window;
    QSignalSpy ready(window.pdfView(), &PdfView::documentReady);
    QVERIFY(window.openSource(main));
    QTRY_COMPARE_WITH_TIMEOUT(ready.size(), 1, 3000);
    QVERIFY(!window.m_pageCount->text().contains("last good build"));

    // Failing build that sleeps 2 s and leaves the older PDF untouched.
    qputenv("FOLITEX_FAKE_BUILD", "fail");
    QSignalSpy done(&window, &Window::buildFinished);
    window.build();
    const QRegularExpression elapsed(R"(^Building… \d+ s$)");
    QTRY_VERIFY_WITH_TIMEOUT(elapsed.match(window.m_status->text()).hasMatch(), 3000);
    QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 5000);
    QVERIFY(!done.first().first().toBool());
    QVERIFY(!window.m_buildTimer.isActive());
    QVERIFY(window.m_pageCount->text().contains("last good build"));
    QVERIFY(!window.m_pageCount->toolTip().isEmpty());

    // Subsequent successful build clears the stale-PDF marker.
    qputenv("FOLITEX_FAKE_BUILD", "ok");
    done.clear();
    ready.clear();
    window.build();
    QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 5000);
    QVERIFY(done.first().first().toBool());
    QTRY_COMPARE_WITH_TIMEOUT(ready.size(), 1, 3000);
    QVERIFY(!window.m_pageCount->text().contains("last good build"));
    QVERIFY(window.m_pageCount->toolTip().isEmpty());
#endif
}

void Tests::problemsListColumnsAndColors()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("paper.tex");
    write(path, "\\documentclass{article}\n");

    Window window;
    window.resize(1600, 800); // the filter shows only beside the whole tab row
    window.show();
    window.setProblems({Problem{path, 20, true, "Undefined control sequence"}, Problem{path, 0, false, "Overfull hbox"}}, dir.path(), false);
    QCOMPARE(window.m_problemsView->columnCount(), 2);
    QVERIFY(window.m_problemsView->isHeaderHidden());
    QCOMPARE(window.m_problemsView->topLevelItemCount(), 1);
    auto *group = window.m_problemsView->topLevelItem(0);
    QCOMPARE(group->childCount(), 2);

    auto *errRow = group->child(0);
    QCOMPARE(errRow->text(0), QString("Undefined control sequence"));
    QVERIFY(!errRow->text(0).contains("[Ln"));
    QCOMPARE(errRow->text(1), QString("Ln 20"));
    QCOMPARE(errRow->textAlignment(1), int(Qt::AlignRight | Qt::AlignVCenter));
    QCOMPARE(errRow->foreground(1).color(), themeColor("#BEC9C6"));

    auto *warnRow = group->child(1);
    QCOMPARE(warnRow->text(0), QString("Overfull hbox"));
    QCOMPARE(warnRow->text(1), QString());

    // Filter still matches message text in column 0.
    window.m_problemFilter->setText("Undefined");
    QVERIFY(!errRow->isHidden());
    QVERIFY(warnRow->isHidden());
    window.m_problemFilter->clear();
}

void Tests::problemCountersShowOnlyProblems()
{
    Window window;
    window.resize(1000, 600);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QVERIFY(!window.m_errorCount->isVisible() && !window.m_warningCount->isVisible());
    window.setProblems({{"/fake/dir/a.tex", 1, true, "bad"}, {"/fake/dir/a.tex", 2, false, "odd"}, {"/fake/dir/a.tex", 3, false, "odd"}}, "/fake/dir", false);
    QVERIFY(window.m_errorCount->isVisible() && window.m_warningCount->isVisible());
    QCOMPARE(window.m_errorCount->text(), QString("1"));
    QCOMPARE(window.m_warningCount->text(), QString("2"));
    window.m_warningCount->click(); // opens the list
    QVERIFY(window.m_problemsView->isVisible());
    window.setProblems({}, "/fake/dir", true); // a clean build clears both and puts the list away
    QVERIFY(!window.m_errorCount->isVisible() && !window.m_warningCount->isVisible());
    QVERIFY(!window.m_panel->isVisible());
    // The Agent terminal stays open through a clean build.
    window.m_panel->setCurrentWidget(window.m_agent);
    window.setProblems({}, "/fake/dir", true);
    QVERIFY(window.m_panel->isVisible());
}

void Tests::narrowWindowHidesProblemFilter()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("main.tex");
    write(path, "\\documentclass{article}\n");

    Window window;
    QVERIFY(window.minimumWidth() >= 640);
    window.resize(700, 500);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.setProblems({Problem{path, 1, true, "Bad command"}}, dir.path(), false);
    window.showPanel();
    QCoreApplication::processEvents();

    auto overlapsTabs = [&]
    {
        if (!window.m_problemFilter->isVisible()) return false;
        const QRect filterRect(window.m_problemFilter->mapTo(window.m_panel, QPoint(0, 0)), window.m_problemFilter->size());
        const QRect tabsRect(window.m_panel->tabBar()->mapTo(window.m_panel, QPoint(0, 0)), window.m_panel->tabBar()->size());
        return filterRect.intersects(tabsRect);
    };
    QVERIFY(!window.m_problemFilter->isVisible() || !overlapsTabs());

    // Widening to 1400 shows the filter box when problems are present.
    window.resize(1400, 700);
    QTRY_VERIFY(window.m_problemFilter->isVisible());
    QVERIFY(!overlapsTabs());
}

void Tests::magicProgramSelectsEngine()
{
    QTemporaryDir dir;
    const QString xe = dir.filePath("xe.tex");
    const QString lua = dir.filePath("lua.tex");
    const QString pdf = dir.filePath("pdf.tex");
    const QString late = dir.filePath("late.tex");
    const QString none = dir.filePath("none.tex");
    write(xe, "% !TeX program = XeLaTeX\n\\documentclass{article}\n");
    write(lua, "% !TS-program = lualatex\n\\documentclass{article}\n");
    write(pdf, "\xef\xbb\xbf% !TeX TS-program = PDFLATEX\n\\documentclass{article}\n");
    write(late, QByteArray(25, '\n') + "% !TeX program = xelatex\n\\documentclass{article}\n");
    write(none, "% !TeX program = unknown\n\\documentclass{article}\n");

    QCOMPARE(BuildRunner::magicProgram(xe), QString("XeLaTeX"));
    QCOMPARE(BuildRunner::magicProgram(lua), QString("LuaLaTeX"));
    QCOMPARE(BuildRunner::magicProgram(pdf), QString("pdfLaTeX"));
    QCOMPARE(BuildRunner::magicProgram(late), QString());
    QCOMPARE(BuildRunner::magicProgram(none), QString());

#ifndef Q_OS_WIN
    QTemporaryDir bin;
    const QString argsFile = bin.filePath("args.txt");
    QFile fake(bin.filePath("latexmk"));
    QVERIFY(fake.open(QIODevice::WriteOnly));
    fake.write("#!/bin/sh\n"
               "printf '%s\\n' \"$@\" > \"$FOLITEX_FAKE_ARGS\"\n"
               "exit 0\n");
    fake.close();
    fake.setPermissions(fake.permissions() | QFileDevice::ExeOwner);

    const QByteArray oldPath = qgetenv("PATH");
    auto restore = qScopeGuard([&]
    {
        qputenv("PATH", oldPath);
        qunsetenv("FOLITEX_FAKE_ARGS");
    });
    qputenv("PATH", bin.path().toUtf8() + ":" + oldPath);
    qputenv("FOLITEX_FAKE_ARGS", argsFile.toUtf8());

    // BuildRunner passes -xelatex even when asked for pdfLaTeX.
    BuildRunner runner;
    QSignalSpy runnerDone(&runner, &BuildRunner::finished);
    QVERIFY(runner.start(xe, "pdfLaTeX"));
    QTRY_COMPARE_WITH_TIMEOUT(runnerDone.size(), 1, 5000);
    QFile recorded(argsFile);
    QVERIFY(recorded.open(QIODevice::ReadOnly));
    const QString args = QString::fromUtf8(recorded.readAll());
    QVERIFY2(args.contains("-xelatex"), qPrintable(args));
    QVERIFY2(!args.contains("-pdf\n"), qPrintable(args));

    // Window status names the magic-comment engine and leaves the combo untouched.
    Window window;
    window.setEngine("pdfLaTeX");
    QVERIFY(window.openSource(xe));
    QSignalSpy built(&window, &Window::buildFinished);
    window.build();
    QCOMPARE(window.m_buildLabel, QString("Building with XeLaTeX (magic comment)…"));
    QCOMPARE(window.engine(), QString("pdfLaTeX"));
    QTRY_COMPARE_WITH_TIMEOUT(built.size(), 1, 5000);
    QCOMPARE(window.engine(), QString("pdfLaTeX"));
#endif
}

void Tests::keyboardPdfSourceNavigation()
{
    QTemporaryDir bin, project;
    const QString main = project.filePath("main.tex");
    write(main, "line 1\nline 2\nline 3\nline 4\n");
    const QString pdf = BuildRunner::pdfPath(main);
    QVERIFY(QDir().mkpath(QFileInfo(pdf).absolutePath()));
    {
        QPdfWriter writer(pdf);
        QPainter painter(&writer);
        painter.drawText(100, 100, "Page one");
    }

    Window window;
    window.resize(1100, 700);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QSignalSpy ready(window.pdfView(), &PdfView::documentReady);
    QVERIFY(window.openSource(main));
    QTRY_COMPARE_WITH_TIMEOUT(ready.size(), 1, 3000);
    auto *editor = window.currentEditor();
    QVERIFY(editor);

    QAction *focusToggle = nullptr, *jumpSource = nullptr;
    for (QAction *action : window.actions())
    {
        if (action->text() == "Switch between text and PDF") focusToggle = action;
        if (action->text() == "Jump to source") jumpSource = action;
    }
    QVERIFY(focusToggle && jumpSource);
    QCOMPARE(focusToggle->shortcut(), QKeySequence("Ctrl+Alt+P"));
    QCOMPARE(jumpSource->shortcut(), QKeySequence("Shift+F7"));

    // Ctrl+Alt+P toggles focus between editor and PDF view.
    editor->setFocus();
    QTRY_VERIFY(editor->hasFocus());
    focusToggle->trigger();
    QTRY_VERIFY(window.m_pdf->hasFocus());
    focusToggle->trigger();
    QTRY_VERIFY(editor->hasFocus());

#ifndef Q_OS_WIN
    const QString argsFile = bin.filePath("synctex-args.txt");
    QFile fake(bin.filePath("synctex"));
    QVERIFY(fake.open(QIODevice::WriteOnly));
    fake.write(QByteArray("#!/bin/sh\n"
               "printf '%s\\n' \"$@\" > \"$FOLITEX_SYNC_ARGS\"\n"
               "printf 'Input:") + main.toUtf8() + QByteArray("\\nLine:3\\n'\n"));
    fake.close();
    fake.setPermissions(fake.permissions() | QFileDevice::ExeOwner);

    const QByteArray oldPath = qgetenv("PATH");
    auto restore = qScopeGuard([&]
    {
        qputenv("PATH", oldPath);
        qunsetenv("FOLITEX_SYNC_ARGS");
    });
    qputenv("PATH", bin.path().toUtf8() + ":" + oldPath);
    qputenv("FOLITEX_SYNC_ARGS", argsFile.toUtf8());

    jumpSource->trigger();
    QTRY_COMPARE_WITH_TIMEOUT(editor->lineNumber(), 3, 3000);
    QFile recorded(argsFile);
    QVERIFY(recorded.open(QIODevice::ReadOnly));
    const QString args = QString::fromUtf8(recorded.readAll());
    QVERIFY2(args.contains("edit\n-o\n1:"), qPrintable(args));
    QVERIFY2(args.contains(pdf), qPrintable(args));
#endif
}

void Tests::syncAfterBuildRunsForwardSync()
{
#ifdef Q_OS_WIN
    QSKIP("shell script stand-ins for latexmk and synctex");
#else
    QTemporaryDir bin, project;
    const QString main = project.filePath("main.tex");
    write(main, "\\documentclass{article}\n\\begin{document}\nHello.\n\\end{document}\n");
    const QString pdf = BuildRunner::pdfPath(main);
    QVERIFY(QDir().mkpath(QFileInfo(pdf).absolutePath()));
    {
        QPdfWriter writer(pdf);
        QPainter painter(&writer);
        painter.drawText(100, 100, "Built");
    }

    QFile fakeLatexmk(bin.filePath("latexmk"));
    QVERIFY(fakeLatexmk.open(QIODevice::WriteOnly));
    fakeLatexmk.write("#!/bin/sh\nexit 0\n");
    fakeLatexmk.close();
    fakeLatexmk.setPermissions(fakeLatexmk.permissions() | QFileDevice::ExeOwner);

    const QString syncLog = bin.filePath("sync-calls.txt");
    QFile fakeSynctex(bin.filePath("synctex"));
    QVERIFY(fakeSynctex.open(QIODevice::WriteOnly));
    fakeSynctex.write("#!/bin/sh\n"
                      "printf '%s\\n' \"$*\" >> \"$FOLITEX_SYNC_LOG\"\n"
                      "printf 'Page:1\\ny:100\\n'\n");
    fakeSynctex.close();
    fakeSynctex.setPermissions(fakeSynctex.permissions() | QFileDevice::ExeOwner);

    const QByteArray oldPath = qgetenv("PATH");
    auto restore = qScopeGuard([&]
    {
        qputenv("PATH", oldPath);
        qunsetenv("FOLITEX_SYNC_LOG");
    });
    qputenv("PATH", bin.path().toUtf8() + ":" + oldPath);
    qputenv("FOLITEX_SYNC_LOG", syncLog.toUtf8());

    auto readLines = [&]
    {
        QFile file(syncLog);
        return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).split('\n', Qt::SkipEmptyParts) : QStringList();
    };

    Window window;
    QVERIFY(!window.syncAfterBuild());
    window.setSyncAfterBuild(true);
    QVERIFY(window.syncAfterBuild());
    QVERIFY(window.openSource(main));
    QSignalSpy built(&window, &Window::buildFinished);
    window.build();
    QTRY_COMPARE_WITH_TIMEOUT(built.size(), 1, 5000);
    QVERIFY(built.first().first().toBool());
    QTRY_COMPARE_WITH_TIMEOUT(readLines().size(), 1, 5000);
    QVERIFY(readLines().first().startsWith("view -i "));
    QVERIFY(readLines().first().contains(pdf));
    QTest::qWait(350);
    QCOMPARE(readLines().size(), 1); // exactly one forward sync per build
#endif
}

void Tests::cleanAuxiliaryFilesKeepsPdf()
{
    if (QStandardPaths::findExecutable("latexmk").isEmpty()) QSKIP("latexmk unavailable");
    QTemporaryDir dir;
    const QString main = dir.filePath("main.tex");
    write(main, "\\documentclass{article}\n\\begin{document}\nHello clean.\n\\end{document}\n");

    Window window;
    QVERIFY(window.openSource(main));
    QSignalSpy built(&window, &Window::buildFinished);
    window.build();
    QTRY_COMPARE_WITH_TIMEOUT(built.size(), 1, 30000);
    QVERIFY(built.first().first().toBool());

    const QString pdf = BuildRunner::pdfPath(main);
    const QString aux = dir.filePath(".folitex-build/main.aux");
    const QString log = dir.filePath(".folitex-build/main.log");
    QVERIFY(QFileInfo::exists(pdf));
    QVERIFY(QFileInfo::exists(aux));
    QVERIFY(QFileInfo::exists(log));

    QAction *clean = nullptr;
    for (QAction *action : window.actions())
        if (action->text() == "Clean auxiliary files") { clean = action; break; }
    QVERIFY(clean);
    clean->trigger();
    QTRY_COMPARE_WITH_TIMEOUT(window.m_status->text(), QString("Cleaned auxiliary files"), 10000);
    QVERIFY(QFileInfo::exists(pdf));
    QVERIFY(!QFileInfo::exists(aux));
    QVERIFY(!QFileInfo::exists(log));
}
