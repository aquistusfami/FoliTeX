#pragma once

#include <QHash>
#include <QPixmap>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QTimer>

class Editor;

QColor calloutColor(const QString &name); // NOTE, TIP …; invalid for other words

// A Markdown document set as pages to read, laid over its editor. It only reads the source.
class MarkdownView : public QTextBrowser
{
    Q_OBJECT
    friend class Tests;
public:
    explicit MarkdownView(Editor *editor);
    void open(int line); // shows the source from this 1-based line on
    int line() const; // the source line at the top, or 0 while the reader has not moved
    void showLine(int line);
    bool showHeading(int line); // false when the line holds no heading
    void refresh();
protected:
    QVariant loadResource(int type, const QUrl &name) override;
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
private:
    struct Picture { QPixmap pixmap; int font = 0; }; // font: the pixel size whose descent is the depth of a formula
    struct Formula { QString source, tex; bool display; };
    QString prepared(QString text);
    void style(QTextDocument *document);
    void placePictures(QTextDocument *document);
    void setMargins(QTextDocument *document);
    QString localPath(const QString &name) const;
    QPixmap load(const QString &path, int width);
    QString htmlAsMarkdown(const QString &tag, QStringList &links);
    QString key(const Formula &formula) const;
    void renderFormulas();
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
    bool m_rendering = false;
    int m_shownWidth = 0, m_openedAt = -1;
};
