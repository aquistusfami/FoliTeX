#pragma once
#include <QElapsedTimer>
#include <QTextEdit>
#include <functional>
#include <QPropertyAnimation>
#include <QSyntaxHighlighter>
#include <QCompleter>
#include <tuple>
#include <QTimer>
#include <QTextBlock>
#include <QCache>

class QLabel;

// Colours are written for the dark theme; with the light theme they map to light equivalents.
// Chosen once at start-up (switching needs a restart).
void setLightTheme(bool on);
bool lightTheme();
QColor themeColor(const QString &dark);
QPixmap iconPixmap(const QString &name, const QString &color = "#BEC9C6", int size = 18); // of src/icons (window.cpp)
QFont monoFont(double points = 10); // the one fixed-width face of the editor, logs, diffs and terminal
QString themed(QString text); // every mapped #RRGGBB in a style sheet or SVG

// What to pass QProcess for a tool on PATH: Windows would try a bare name in the current folder before PATH.
QString findProgram(const QString &name);
const QHash<QString, QString> &emoji(); // by their GitHub names, without colons (mdtyping.cpp)
// True if a path named by document text leaves for a network server that fromFile is not on.
// Windows opens //server paths over SMB and may send the user's credentials with the request.
bool leavesServer(const QString &path, const QString &fromFile);
extern const QStringList builtinEnvironments; // completion templates
// LaTeX source helpers shared by editor.cpp and typing.cpp.
bool escaped(const QTextDocument *document, int position); // an odd number of backslashes stands before it
QString codeOf(const QString &line); // the line without its comment
QString maskedSource(const QString &text, bool keepComments = false); // comments and verbatim text as spaces
bool rawText(const QTextBlock &block); // the line starts inside a verbatim environment
enum TypstPart { TypstComment = 1, TypstMath = 2, TypstRaw = 4, TypstString = 8 };
int typstLine(const QString &text, int state, const std::function<void(int, int, int)> &part = {}, int *open = nullptr);
int typstAt(const QTextBlock &block, int column); // the parts open there
bool dollarMathOpen(const QTextBlock &block); // the line starts inside $…$

class SmoothScroll : public QObject
{
    Q_OBJECT
public:
    explicit SmoothScroll(QAbstractScrollArea *area, int wheelStep = 72, double touchpadFactor = 1);
    void stop();
protected:
    bool eventFilter(QObject *object, QEvent *event) override;
private:
    QAbstractScrollArea *m_area;
    QPropertyAnimation m_animation;
    int m_wheelStep;
    double m_touchpadFactor;
    QList<QPair<qint64, int>> m_samples; // touchpad (timestamp ms, vertical pixels) of the last 100 ms
    bool m_systemMomentum = false;
};

class LatexHighlighter : public QSyntaxHighlighter
{
public:
    explicit LatexHighlighter(QTextDocument *document);
protected:
    void highlightBlock(const QString &text) override;
private:
    void highlightMarkdown(const QString &text);
};

struct ProjectSource { QString path, text; };
struct LabelHit { QString key; int start; bool definition; };

struct SourceWords { QStringList macros, environments, labels, packages; }; // packages also holds the class

struct OutlineEntry
{
    enum Kind { Section, Label, Include, Todo };
    Kind kind;
    int level; // 0 = \\part … 6 = \\subparagraph; non-sections use 7
    int line;  // 1-based
    QString title;
};

class MarkdownView;

class Editor : public QTextEdit
{
    Q_OBJECT
    friend class Tests;
public:
    explicit Editor(QWidget *parent = nullptr);
    bool typst() const { return document()->property("typst").toBool(); }
    void setTypst(bool on);
    bool markdown() const { return document()->property("markdown").toBool(); }
    void setMarkdown(bool on);
    bool latex() const { return !typst() && !markdown(); }
    // Markdown only: the document set for reading, over the source. goToLine() and editing go back to the source.
    bool reading() const;
    void setReading(bool on);
    void exportMarkdown(const QString &path); // .pdf or .html; notice() tells how it went
    bool beside() const { return m_beside; } // the page is shown on the right of the source
    void setBeside(bool on);
    QRect pageRect() const;
    enum class TableStep { NextCell, PreviousCell, Down, AddRow, AddColumn, DeleteRow, DeleteColumn, Left, Centre, Right, Format };
    bool editTable(TableStep step); // of a Markdown table
    void markLines(const QString &mark); // "#", "-", "- [ ]" or ">" before the selected lines
    void goToLine(int line, int column = 0);
    // Inverse search: SyncTeX puts everything in a beamer frame on \end{frame}, so find the clicked
    // PDF word (scored by its neighbours) inside the frame around the line; falls back to the line.
    void goToWord(int line, const QStringList &words, int clicked);
    // Target file and 1-based line for the \ref/\cite key under the caret, or false if none.
    QList<ProjectSource> projectSources(bool *complete = nullptr) const;
    static QList<LabelHit> labelHits(const QString &text);
    QString labelAtCursor() const;
    QStringList bibliographies() const;
    static QString spellingText(const QString &text, bool typst = false);
    bool definitionAt(QString &path, int &line) const;
    bool macroAt(QString &path, int &line) const; // likewise for a command, an environment or an \\input under the caret
    int lineNumber() const;
    void toggleComment();
    // Undo/redo one text change; the wrap-indent format steps around it go along (see applyWrapIndent).
    void undoText();
    void redoText();
    // Indents (or outdents) every line touched by the selection by one level.
    void shiftLines(bool outdent);
    // flags: QTextDocument::FindBackward, FindCaseSensitively, FindWholeWords.
    bool findText(const QString &text, QTextDocument::FindFlags flags = {});
    bool replaceNext(const QString &text, const QString &with, QTextDocument::FindFlags flags = {});
    int replaceAll(const QString &text, const QString &with, QTextDocument::FindFlags flags = {});
    int countMatches(const QString &text, QTextDocument::FindFlags flags, int *current = nullptr) const;
    // Inserts text whose U+2022 marks are placeholders; a selection fills the first one.
    void insertTemplate(QString text);
    void insertEnvironment();
    // Typing aids (typing.cpp).
    void insertTable(int rows, int columns, bool caption);
    static QList<QStringList> cellsOf(const QString &text); // of copied spreadsheet or CSV text; empty unless it has columns
    bool insertCells(const QList<QStringList> &rows);
    bool pasteAsLatex(const QString &text);
    void insertFiles(const QStringList &paths); // pictures as figures, other files in tabs // cells as a table, other text with its special characters escaped
    bool alignColumns(); // pads the cells of the table around the cursor
    static QStringList environmentNames(); // the usual ones, to choose from
    QString environmentName() const; // the one around the cursor, or empty
    bool renameEnvironment(const QString &name);
    void wrapInEnvironment(const QString &name);
    void moveLines(int step);
    void duplicateLines();
    void deleteLines();
    // Several cursors (cursors.cpp).
    void addCursor(int step); // a line above (-1) or below
    void addNextOccurrence();
    void closeEnvironment();
    static QString closingFor(const QString &textBefore);
    static QList<OutlineEntry> outline(const QString &text, bool typst = false, bool markdown = false);
    void setWordWrap(bool on);
    static inline bool selectionBarEnabled = true; // View > Selection toolbar, shared by all editors
    // Build problems shown as squiggles with a tooltip: (1-based line, is error, message).
    void setProblems(const QList<std::tuple<int, bool, QString>> &problems);
    void markMatches(const QString &text, QTextDocument::FindFlags flags);
    // Runs a change of the layout or of text elsewhere; the line with the cursor stays where it is on the screen.
    void keepPlace(const std::function<void()> &change);
    int markLine(int buildLine) const; // current 1-based line of a mark recorded at buildLine, or -1
    void markChanged(int from, int to); // tints text changed on disk until the next key press
    bool wordWrap() const { return lineWrapMode() != QTextEdit::NoWrap; }
    // The formula around position ($…$, \(…\), \[…\], equation-like environments), or empty.
    QString mathAt(int position) const;
    // The \includegraphics file under position, resolved like the build would, or empty.
    QString imageAt(int position) const;
    // Hover preview of the formula or image at position, at the screen's pixel density; null while it
    // renders in the background (previewReady follows), when it failed, or when there is nothing to show.
    QPixmap preview(int position);
    // Font, tab width, gutter and wrap indents together.
    void setEditorFont(const QFont &font);
    // Folding: \begin…\end environments and sectioning commands. Hidden lines stay in the text;
    // the cursor entering one unfolds it.
    int foldEnd(const QTextBlock &start) const; // last line a fold at start would hide, -1 if none
    bool isFolded(int blockNumber) const;
    bool toggleFold(int blockNumber);
    void foldAtCursor();
    void unfoldAll();
signals:
    void agentRequested(); // the selection bar's Ask agent button
    void wordWrapToggled(bool on);
    void previewReady();
    void readingChanged();
    void notice(const QString &text); // for the status bar
    void openRequested(const QString &path); // a file dropped on the text
    void fontZoomRequested(int steps); // Ctrl+wheel; the window resizes every editor
protected:
    void contextMenuEvent(QContextMenuEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void inputMethodEvent(QInputMethodEvent *event) override;
    bool viewportEvent(QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *object, QEvent *event) override;
    bool canInsertFromMimeData(const QMimeData *source) const override;
    void insertFromMimeData(const QMimeData *source) override;
    QMimeData *createMimeDataFromSelection() const override;
private:
    QList<QTextCursor> m_cursors; // beside textCursor()
    bool m_atAll = false; // they change together, so a move of the cursor does not drop the others
    void useCursor(const QTextCursor &cursor);
    void dropCursors();
    void joinCursors();
    struct Change { int from, to; QString text; int anchor = -1, position = -1; }; // the cursor afterwards, within the text or at its end
    void changeAll(const std::function<Change(const QTextCursor &, int)> &make, bool join = false);
    void moveAll(const std::function<void(QTextCursor &)> &move);
    void showAll();
    bool keyAtAll(QKeyEvent *event);
    void pasteAll(const QMimeData *source);
    void composeAll(QInputMethodEvent *event);
    bool m_composedAll = false; // an input method has taken the selected words away
    enum class Context { Command, Environment, Reference, Citation, Name, Slash, Language, Alert, Emoji, Note };
    QCompleter *m_completion;
    Context m_context = Context::Command;
    QList<QTextCursor> m_placeholders;
    int m_placeholder = -1;
    int m_scanRevision = -1;
    SourceWords m_words;
    static SourceWords wordsOf(QString text);
    QTimer m_scanTimer;
    void complete(const QString &text);
    void updateCompletion(bool request);
    bool jumpPlaceholder(int step, bool inside = false);
    bool typeDollar();
    bool typeDelimiter(QChar typed);
    bool mathAtCursor() const;
    bool enterBlock();
    void keepView(int top);
    void asOneEdit(const std::function<void(QTextCursor &)> &edit);
    bool nextRow();
    bool jumpCell(int step);
    struct Item;
    bool itemAt(int position, Item &item) const;
    bool selectedItems(Item &item) const;
    void rewriteItem(const Item &item, const QTextBlock &from, const QTextBlock &to, const QStringList &head, const QString &indent, const QStringList &tail, const QString &list);
    QString indentUnit(const QTextBlock &from) const;
    void clearPlaceholders();
    void endSnippetInside();
    bool breakAfterRow();
    bool nextItem();
    bool dropEmptyItem();
    bool dropEmptyPair();
    bool inItem() const;
    bool nestItem();
    bool unnestItem();
    bool leaveList(const Item &item);
    bool projectLoads(const QString &package) const;
    static QString environmentBody(const QString &name);
    static QString environmentSkeleton(const QString &name);
    static QString figure(const QString &path);
    void insertFigures(const QStringList &paths);
    static QTextCursor indented(const QTextBlock &line, const QString &indent);
    void dropSecondEnd();
    void dropSecondCloser();
    bool mixedInterval(QChar typed, QChar next) const;
    QStringList projectFiles(const QString &command) const;
    std::pair<QTextBlock, QTextBlock> selectedLines() const;
    void scan();
    SmoothScroll *m_smooth;
    MarkdownView *m_reader = nullptr;
    QWidget *m_gutter;
    int gutterWidth() const;
    void updateGutterGeometry();
    void paintGutter();
    void updateHighlights();
    struct Mark
    {
        int buildLine; // 1-based line when setProblems() recorded the mark
        QTextCursor cursor; // at the start of the line, so it moves with edits above it
        bool error;
        QString message;
    };
    QList<Mark> m_marks;
    QTextCursor m_changed;
    QCache<QString, QPixmap> m_previews{16 * 1024}; // key -> image (cost in KiB), null when rendering failed
    QPixmap remember(const QString &key, const QPixmap &pixmap);
    QSet<QString> m_rendering;
    QList<QPair<QRectF, int>> m_badges; // of the folded lines on the screen, with their block numbers
    QElapsedTimer m_barUsed;
    QFrame *m_selectionBar; // formatting buttons above a mouse selection
    void showSelectionBar();
    QLabel *m_previewPopup; // a tooltip-like window that shows the pixmap 1:1, unlike QToolTip's scaled <img>
    QPoint m_previewPoint; // global position the popup was shown for
    QPoint m_hoverPoint; // global pointer position while it rests over the text, null otherwise
    void showPreview(const QPixmap &pixmap, const QPoint &global);
    void refreshFold(const QTextBlock &from, const QTextBlock &to);
    void renderPreview(const QString &key, const QString &formula, const QString &image);
    void applyWrapIndent();
    int m_indentFrom = -1; // block range whose wrap indent is pending, -1 when none
    int m_indentTo = -1;
    QSet<int> m_formatUndoSteps;
    int m_undoSteps = 0;
    bool m_inUndoRedo = false;
    struct Places { std::pair<int, int> before, after; }; // anchor and position
    QMap<int, Places> m_places; // by the number of undo steps after the edit
    std::pair<int, int> m_settledAt{0, 0};
    int m_settledSteps = 0;
    bool m_edited = false;
    size_t m_savedText = 0;
    void markSaved();
    int m_shownHeight = 0;
    struct View { QTextCursor mark; int y = 0; bool seen = false; };
    View view(int height = -1) const;
    void putView(const View &view);
    void showCursor();
    bool moveAtEdges(QKeyEvent *event);
    bool nextTypstItem();
    // Markdown (mdtyping.cpp).
    bool enterMarkdown();
    bool shiftItems(bool out);
    void renumberLists(const QTextBlock &around);
    bool sameNumbers(const QTextBlock &item) const;
    bool dropEmptyMark();
    bool surround(QChar mark);
    bool pasteLink(const QString &pasted);
    void commentMarkdown();
    void addTableMenu(QMenu *menu);
    QStringList markdownWords(const QString &before, QString &prefix);
    void completeMarkdown(QTextCursor cursor, const QString &text);
    bool fenceOpen(const QTextBlock &block) const; // a code fence goes on behind this line
    bool m_beside = false;
    bool rawAt(int position) const;
    bool m_composing = false; // an input method has unfinished text
    QList<QTextCursor> m_innerFolds; // folded lines inside a fold
    QList<QTextCursor> m_matches; // of the open search
    QTimer m_settle;
    void settle();
    void placeCursor(std::pair<int, int> place);
    bool m_inApplyWrapIndent = false;
    bool m_wrapIndentStale = false;
};
