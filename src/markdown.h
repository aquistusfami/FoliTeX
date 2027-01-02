#pragma once

#include "editor.h"
#include <QHash>
#include <QPageSize>
#include <QPixmap>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTimer>

class QToolButton;

QColor calloutColor(const QString &name); // NOTE, TIP …; invalid for other words
void colourCode(const QTextBlock &block);

inline const QString mathScheme = "folitex-math:", imageScheme = "folitex-image:", diagramScheme = "folitex-diagram:";
constexpr double paperMargin = 54; // points, 19 mm
constexpr auto paperSize = QPageSize::A4; // shortcut: everywhere; the locale is no guide, as many outside America use en_US
// An exported document is light in the dark theme too.
class PaperColours
{
public:
    explicit PaperColours(bool on) : m_light(lightTheme()) { if (on) setLightTheme(true); }
    ~PaperColours() { setLightTheme(m_light); }
private:
    bool m_light;
};
constexpr char16_t calloutMark = 0xE000; // a private character in front of the title, until style() has seen it
struct Callout { const char *name, *icon, *colour; };
inline constexpr Callout callouts[] = {
    {"Note", "info_circle", "#0A84FF"}, {"Tip", "lightbulb", "#30D158"}, {"Important", "exclamationmark_bubble", "#BF5AF2"},
    {"Warning", "exclamationmark_triangle", "#FF9F0A"}, {"Caution", "exclamationmark_octagon", "#FF453A"}};

// A Markdown document set as pages to read, laid over its editor. It only reads the source.
class MarkdownView : public QTextBrowser
{
    Q_OBJECT
    friend class Tests;
public:
    explicit MarkdownView(Editor *editor);
    ~MarkdownView() override;
    void open(int line); // shows the source from this 1-based line on
    int line() const; // the source line at the top, or 0 while the reader has not moved
    void showLine(int line);
    bool showHeading(int line); // false when the line holds no heading
    void refresh();
    bool exporting(const QString &path) const { return !m_finished && m_export == path; }
    void exportTo(const QString &path); // .pdf or .html; for a view of its own, which ends with it
protected:
    QVariant loadResource(int type, const QUrl &name) override;
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    bool viewportEvent(QEvent *event) override;
private:
    struct Picture { QPixmap pixmap; int font = 0; }; // font: the pixel size whose descent is the depth of a formula
    struct Formula { QString source, tex; bool display; };
    QString prepared(QString text);
    QTextDocument *parsed();
    QTextDocument *build();
    double density() const { return m_export.isEmpty() ? devicePixelRatioF() : 4; }
    double paperUnit() const { return logicalDpiY() / 72.0; } // of the layout, for a point
    void paintBehind(QPainter &painter, const QTextDocument *document, const QRectF &area) const; // the part of the document shown
    void finishExport();
    bool writePdf(QIODevice *file);
    QString html();
    QString htmlText(const QTextBlock &block, bool bold);
    QString htmlPicture(const QTextImageFormat &format);
    static QString anchor(const QString &heading, QHash<QString, int> &seen);
    void style(QTextDocument *document);
    void placePictures(QTextDocument *document);
    void setMargins(QTextDocument *document);
    void fitCells(QTextDocument *document);
    QString localPath(const QString &name) const;
    QPixmap load(const QString &path, int width);
    QString htmlAsMarkdown(const QString &tag, QStringList &links);
    QString key(const Formula &formula) const;
    void renderFormulas();
    QString diagramKey(const QString &source) const;
    void drawDiagrams();
    static QString diagramIn(const QTextBlock &block);
    QRectF codeBox(const std::pair<int, int> &blocks) const; // on the viewport
    QRectF codeBox(const std::pair<int, int> &blocks, const QTextDocument *document, const QRectF &area) const;
    void showCopy(const QPoint &at);
    void follow(const QUrl &url);
    QList<int> headings() const; // their block numbers
    double place() const; // the heading above the top edge, and how far the top is towards the next one
    void setPlace(double place);
    int columnWidth() const;
    Editor *m_editor;
    QList<Formula> m_formulas; // of the text shown
    QHash<QString, Picture> m_pictures; // of the text shown: images by file and width, formulas by key(); null when TeX failed
    QList<std::pair<QString, int>> m_images; // <img> tags: source and width
    QList<std::pair<int, int>> m_code; // first and last block of each code block
    QTemporaryDir m_directory;
    QTimer m_refresh;
    QStringList m_diagrams; // sources of the Mermaid blocks
    QToolButton *m_copy;
    std::pair<int, int> m_copied; // the code block under the button
    bool m_rendering = false, m_drawing = false, m_finished = false;
    int m_shownWidth = 0, m_openedAt = -1;
    QString m_export, m_source; // the file to write, and the text as it was then
};
