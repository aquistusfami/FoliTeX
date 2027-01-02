#pragma once
#include <QMainWindow>
#include <functional>
#include <memory>
#include <QHash>
#include <QPointer>
#include <QSet>
class QLineEdit;
class QCheckBox;
class QTreeWidget;
class QTreeView;
class QFileSystemModel;
class QStackedWidget;
class QToolButton;
class QMenuBar;
class Palette;
class Editor;
#include <QProcess>
#include <QSettings>
#include <QTabWidget>
#include <QPlainTextEdit>
#include <QLabel>
#include <QComboBox>
#include <QPushButton>
#include <QToolButton>
#include <QSplitter>
#include <QSpinBox>
#include <QFileSystemWatcher>
#include <QTimer>
#include <QDateTime>
#include <QElapsedTimer>
#include "editor.h"
#include "pdfview.h"

// One error or warning from a LaTeX log, located in a source file of the project.
struct Problem
{
    QString file; // absolute path
    int line = 0; // 1-based; 0 when the log gives no line
    bool error = true;
    QString message;
};

class BuildRunner : public QObject
{
    Q_OBJECT
public:
    explicit BuildRunner(QObject *parent = nullptr);
    ~BuildRunner() override;
    bool start(const QString &source, const QString &engine);
    bool running() const { return m_process.state() != QProcess::NotRunning; }
    bool cancelled() const { return m_cancelRequested; }
    void stop();
    static QString rootFile(const QString &source);
    static QString magicProgram(const QString &root);
    static QString includingFile(const QString &path);
    static QString pdfPath(const QString &source);
    // Errors (file:line: from -file-line-error), LaTeX/package warnings and over/underfull boxes.
    static QList<Problem> parseLog(const QString &log, const QString &directory);
signals:
    void output(QString text);
    void finished(bool success, QString pdf);
private:
    bool startCompiler(const QString &program, const QStringList &arguments);
    QProcess m_process;
    QString m_pdf;
    bool m_cancelRequested = false;
#ifdef Q_OS_WIN
    struct WindowsBuildJob;
    std::unique_ptr<WindowsBuildJob> m_buildJob;
#else
    QHash<qint64, quint64> m_cancelGroups;
    void finishCancellation(qint64 pid);
#endif
};

class Window : public QMainWindow
{
    Q_OBJECT
    friend class Tests;
public:
    explicit Window();
    QMenu &helpMenu() const { return *m_helpMenu; }
    void notify(const QString &text) { keepStatus(text); }
    ~Window() override;
    bool openSource(const QString &path);
    void openPdf(const QString &path, bool asked = true); // not asked for: a Markdown page beside its source keeps its room
    Editor *currentEditor() const;
    bool onlyReading();
    void updateMarkdownSwitch();
    PdfView *pdfView() const { return m_pdf; }
    QTreeWidget *outlineView() const { return m_outline; }
    QTreeView *filesView() const { return m_files; }
    void openWorkspace(const QString &directory);
    void setWordWrap(bool on);
    bool wordWrap() const { return m_wordWrap; }
    bool darkPdf() const { return m_pdf->darkPages(); }
    void setDarkPdf(bool on) { m_darkButton->setChecked(on); }
    void setMenuBarShown(bool on);
    bool menuBarShown() const { return m_menuBarShown; }
    QString workspace() const { return m_workspace; }
    // Open files, cursors and the PDF; main.cpp persists them so tests never touch the user's settings.
    QVariantMap session() const;
    void restoreSession(const QVariantMap &session);
    QStringList recentFiles() const { return m_recent; }
    void setRecentFiles(const QStringList &files) { m_recent = files; delete m_welcome; updateWelcome(); } // the start actions list them
    bool buildOnSave() const { return m_buildOnSaveAction->isChecked(); }
    void setBuildOnSave(bool on) { m_buildOnSaveAction->setChecked(on); }
    bool syncAfterBuild() const { return m_syncAfterBuildAction->isChecked(); }
    void setSyncAfterBuild(bool on) { m_syncAfterBuildAction->setChecked(on); }
    bool selectionBar() const { return m_selectionBarAction->isChecked(); }
    void setSelectionBar(bool on);
    void addRecent(const QString &path);
    QFont editorFont() const { return m_editorFont; }
    void setEditorFont(const QFont &font);
    QString engine() const { return m_engine->currentText(); }
    void setEngine(const QString &name) { if (m_engine->findText(name) >= 0) m_engine->setCurrentText(name); }
    void showSettings();
    void insertTable();
    // Built-in document templates, then the user's *.tex in templatesFolder(); text uses U+2022 placeholders.
    static QList<QPair<QString, QString>> builtinTemplates();
    static QString templatesFolder();
    Editor *newFromTemplate(const QString &text);
    // Explorer: a new file or folder with a free default name, renamed inline; returns its path.
    QString newEntry(const QString &directory, bool folder);
    // Moves a file or folder to the trash (after asking) and closes its unmodified tabs.
    bool deleteEntry(const QString &path, bool ask = true);
    // Full-screen slide show of the PDF from the page in view.
    PdfView *present();
    void build();
signals:
    void buildFinished(bool success);
protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *object, QEvent *event) override;
private:
    QTextDocument::FindFlags findFlags() const;
    void findInEditor(bool backwards);
    void findInPdf(bool backwards);
    void updateFindCount();
    void updateTabButtons();
    void updateTabHints();
    void setProblems(const QList<Problem> &problems, const QString &directory, bool success = true);
    void updatePanelActions();
    void savePdf(QString target = {}); // asks for the name when there is none
    void filterProblems();
    bool searchesWorkspace() const;
    QString searchFolder() const;
    void toggleMaximizePanel();
    void applyProblems(Editor *editor);
    void goToProblem(int index);
    void askAgent(const QString &prompt); // saves open files, then hands the prompt to the Agent panel
    void askAboutSelection();
    void fixWithAgent(int index);
    Editor *newDocument(const QString &text = {});
    bool save(Editor *editor, bool saveAs = false);
    bool mayClose(Editor *editor);
    void closeTab(int index);
    void setTabTitle(Editor *editor);
    void keepStatus(const QString &text);
    void syncPdfToTab(Editor *editor);
    void forwardSync();
    void inverseSync(int page, double x, double y, const QStringList &words, int clicked);
    void reloadSource(Editor *editor);
    void watchSource(const QString &path);
    bool isInTerminal(QWidget *widget) const;
    void citeZotero();
    QString insertCitation(const QString &file, const QString &bib);
    void importZip();
    static QString extractZip(const QString &zip, const QString &parent, QString &folder, QString &main);
    void checkSpelling();
    void showHistory(bool agent);
    static QStringList history(const QString &path);
    bool checkpoint(const QString &path, const QString &text, const QString &kind);
    void refreshOutline();
    void searchProject(const QString &query, bool references);
    QString renameLabel(const QString &key, const QString &replacement);
    void showSide(QWidget *page, bool toggle = true);
    void syncOutline();
    void syncProcess(QStringList arguments, std::function<void(QString)> complete);
    void countWords();
    void cleanAuxFiles();
    void entryRenamed(const QString &from, const QString &to);
    void explorerMenu(const QPoint &position);
    QString m_newFile; // created from the explorer, opened once its name is confirmed
    QAction *m_collapseFolders;
    QSet<QString> m_expandedFolders; // Collapse Folders is enabled only while one is open
    QString m_pendingRename; // created on disk, renamed inline once the model lists it
    void startRename(const QString &path);
    QTabWidget *m_tabs;
    QStringList m_recent;
    QFont m_editorFont;
    QString m_statusKeep; // a message that outlives cursor moves: build result, disk conflict
    QString m_lastRoot; // root of the last build; what saving a .bib or .sty rebuilds
    QAction *m_buildOnSaveAction;
    QAction *m_syncAfterBuildAction;
    QAction *m_selectionBarAction;
    bool m_pendingSyncAfterBuild = false;
    PdfView *m_pdf;
    QWidget *m_pdfPane;
    QPlainTextEdit *m_log;
    QTabWidget *m_panel; // Problems, Output, Agent, Terminal, Search and Git under the editor
    class AgentPanel *m_agent;
    class ShellPanel *m_shell;
    class GitPanel *m_git = nullptr;
    QTreeWidget *m_problemsView;
    QToolButton *m_errorCount;
    QToolButton *m_warningCount;
    QList<Problem> m_problems;
    int m_problemIndex = -1;
    QDateTime m_buildStarted;
    QTimer m_buildTimer;
    QElapsedTimer m_buildElapsed;
    QString m_buildLabel;
    bool m_buildPdfExisted = false;
    QDateTime m_buildPdfMtime;
    qint64 m_buildPdfSize = -1;
    QDateTime m_problemsTime; // when m_problems were read
    QComboBox *m_engine;
    QLabel *m_typstLabel;
    QWidget *m_language;
    QWidget *m_markdownSwitch;
    QAction *m_readAction, *m_besideAction;
    QMenu *m_exportMenu;
    QPushButton *m_build;
    QToolButton *m_darkButton;
    QToolButton *m_fitButton;
    QWidget *m_zoomPill;
    QWidget *m_viewPill;
    QLabel *m_pdfName;
    QToolButton *m_tabList;
    QIcon m_runIcon;
    QAction *m_wrapAction;
    bool m_wordWrap = false;
    bool m_proseWrap = QSettings().value("markdownWrap", true).toBool();
    void toggleWordWrap(bool on);
    void setMarkdownView(const QString &view);
    void exportMarkdown(const QString &ending);
    QString m_markdownEdit = QSettings().value("markdownView").toString() == "split" ? "split" : "edit"; // where Ctrl+E goes back to
    void coverPdf();
    bool m_pdfCovered = false, m_pdfReturns = false;
    QWidget *m_topBar; // the optional menu row
    QWidget *m_header; // above the editor: title, engine, Build, menu
    QWidget *m_footer; // below it: build status, problem counts, cursor position
    QLabel *m_title;
    QMenuBar *m_menuBar;
    QAction *m_menuBarAction;
#ifndef Q_OS_WIN
    QToolButton *m_menuButton;
#endif
    bool m_menuBarShown = false;
    bool menusTucked() const { return !m_menuBarShown || !m_zenHidden.isEmpty(); } // a lone Alt shows them
    bool m_altAlone = false;
    bool m_viaShortcut = false; // an action is being triggered by its key, not from the menu
    QIcon m_stopIcon;
    QLabel *m_status;
    // Navigation history: a jump of more than 10 lines, or another tab, leaves a place to go back to.
    struct Place { QPointer<Editor> editor; int line = 0; int column = 0; };
    QList<Place> m_back, m_forward;
    Place m_here;
    bool m_navigating = false;
    QToolButton *m_backButton;
    QToolButton *m_forwardButton;
    Palette *m_palette;
    QList<QPointer<QWidget>> m_zenHidden; // what distraction-free mode hid, shown again by the next toggle
    void toggleZen();
    void placeZen();
    bool m_panelMaximized = false;
    QList<int> m_verticalPreMaximizedSizes;
    QToolButton *m_panelMaximize = nullptr;
    QLineEdit *m_problemFilter = nullptr;
    QToolButton *m_collapseProblems = nullptr;
    void showPanel(bool on = true);
    void updateTabList();
    QWidget *m_pdfBar;
    void setPdfLoaded(bool loaded);
    void updatePageCountLabel();
    int m_pdfPages = 0;
    bool m_pdfStale = false;
    class QSpinBox *m_zoomBox;
    double m_pdfScale = 0;
    class LiveSession *m_live;
    QMenu *m_templatesMenu;
    QMenu *m_helpMenu;
    QPointer<QWidget> m_welcome; // start actions over an empty Untitled tab
    void updateWelcome();
    void placeWelcome();
    void openRecent(const QString &path);
    QPushButton *m_zenHint = nullptr;
    class QHBoxLayout *m_row; // holds the splitter; centres it in focus mode
    QWidget *m_problemsEmpty;
    void noteLocation();
    void navigate(bool forward);
    void showPalette(bool files);
    QLabel *m_position; // right of the footer: cursor and line ending of the current tab
    void updatePosition();
    QLabel *m_pageCount;
    QSpinBox *m_page;
    QSplitter *m_horizontal;
    QSplitter *m_vertical = nullptr;
    QWidget *m_findBar;
    QLineEdit *m_find;
    QWidget *m_replaceRow;
    QLineEdit *m_replace;
    QToolButton *m_replaceToggle;
    QToolButton *m_findCase;
    QToolButton *m_findWord;
    QLabel *m_findCount;
    QWidget *m_pdfFindBar;
    QLineEdit *m_pdfFind;
    QLabel *m_pdfMatches;
    QToolButton *m_pdfCase;
    QToolButton *m_pdfWord;
    BuildRunner m_runner;
    QPointer<QProcess> m_syncProcess;
    QFileSystemWatcher m_watcher;
    QTimer m_reload;
    QFileSystemWatcher m_sourceWatcher;
    QTimer m_sourceReload;
    QSet<QString> m_changedSources;
    QList<QAction *> m_editorActions; // their keys work only while the text has the focus
    QTreeWidget *m_results;
    QPointer<Editor> m_searchOrigin;
    QPointer<QTimer> m_searchTimer;
    QTreeWidget *m_outline;
    QTimer m_outlineTimer;
    QWidget *m_side;
    QStackedWidget *m_sideStack;
    QWidget *m_noFolder;
    QToolButton *m_filesButton;
    QToolButton *m_outlineButton;
    QToolButton *m_rootButton;
    QTreeView *m_files;
    QFileSystemModel *m_fileModel;
    QString m_workspace;
    int m_hoverTab = -1;
    int m_tabScroll = 0; // wheel travel not yet turned into a tab step
    int m_pendingPage = 0;
    double m_pendingY = 0;
};
