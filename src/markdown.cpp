#include "markdown.h"
#include "editor.h"
#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextList>
#include <QTextTable>
#include <QToolButton>
#include <QWheelEvent>

// What paintBehind draws: rules, callouts (1 and up), marks of items (0 a dot, 1 an open task, 2 a done one) and code inside a line.
constexpr int ruleProperty = QTextFormat::UserProperty + 1, calloutProperty = ruleProperty + 1, itemProperty = ruleProperty + 2, codeProperty = ruleProperty + 3, diagramSource = ruleProperty + 4;

MarkdownView::MarkdownView(Editor *editor) : QTextBrowser(editor), m_editor(editor)
{
    setObjectName("markdownView");
    setAccessibleName("Markdown reading view");
    setFrameShape(QFrame::NoFrame);
    setOpenLinks(false);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setBackgroundRole(QPalette::Base); // also behind the scroll bar, where the source would show through
    setAutoFillBackground(true);
    new SmoothScroll(this);
    viewport()->setMouseTracking(true);
    m_copy = new QToolButton(viewport());
    m_copy->setObjectName("copyCode");
    m_copy->setAccessibleName("Copy code");
    m_copy->setToolTip("Copy code");
    m_copy->setCursor(Qt::ArrowCursor);
    m_copy->setFocusPolicy(Qt::NoFocus);
    m_copy->setFixedSize(28, 28);
    m_copy->hide();
    connect(m_copy, &QToolButton::clicked, this, [this]
    {
        QStringList lines;
        if (const QString source = diagramIn(document()->findBlockByNumber(m_copied.first)); !source.isEmpty()) lines << source;
        else for (int i = m_copied.first; i <= m_copied.second; ++i) lines << document()->findBlockByNumber(i).text();
        QApplication::clipboard()->setText(lines.join('\n'));
        m_copy->setIcon(iconPixmap("checkmark"));
    });
    connect(verticalScrollBar(), &QScrollBar::valueChanged, m_copy, &QWidget::hide);
    m_refresh.setSingleShot(true);
    m_refresh.setInterval(200);
    connect(&m_refresh, &QTimer::timeout, this, &MarkdownView::refresh);
    connect(editor, &QTextEdit::textChanged, this, [this] { if (!isHidden()) m_refresh.start(); }); // an agent or another program wrote the file
    connect(this, &QTextBrowser::anchorClicked, this, &MarkdownView::follow);
    connect(this, &QTextBrowser::highlighted, this, [this](const QUrl &url) { viewport()->setToolTip(url.toDisplayString().toHtmlEscaped()); });
}

// A process that ends with the view must not call back into it.
MarkdownView::~MarkdownView()
{
    for (auto *process : findChildren<QProcess *>()) process->disconnect();
}

// Images come from load() only; nothing named in a document is loaded by Qt itself.
QVariant MarkdownView::loadResource(int, const QUrl &)
{
    static const QPixmap nothing = [] { QPixmap pixmap(1, 1); pixmap.fill(Qt::transparent); return pixmap; }();
    return nothing;
}

int MarkdownView::columnWidth() const
{
    if (!m_export.isEmpty()) return int((QPageSize(paperSize).size(QPageSize::Point).width() - 2 * paperMargin) * paperUnit());
    return std::min(viewport()->width() - 48, QFontInfo(document()->defaultFont()).pixelSize() * 45);
}

// Qt drops the text that follows a tag without an end, as <img> and <!-- are, so the usual tags become Markdown and the others go.
QString MarkdownView::htmlAsMarkdown(const QString &tag, QStringList &links)
{
    static const QRegularExpression name(R"(^<(/?)([A-Za-z][A-Za-z0-9]*))");
    const auto attribute = [&tag](const QString &key)
    {
        const QRegularExpression value("\\s" + key + R"re(\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s>]+)))re", QRegularExpression::CaseInsensitiveOption);
        const auto m = value.match(tag);
        return m.captured(1) + m.captured(2) + m.captured(3);
    };
    const auto m = name.match(tag);
    const QString element = m.captured(2).toLower();
    const bool end = m.capturedLength(1);
    if (element == "img")
    {
        static const QRegularExpression brackets(R"([\[\]\n])");
        m_images << std::pair{attribute("src"), attribute("width").endsWith('%') ? 0 : attribute("width").remove("px").toInt()};
        const QString alt = attribute("alt").remove(brackets);
        return "![" + (alt.trimmed().isEmpty() ? "Image" : alt) + "](" + imageScheme + QString::number(m_images.size() - 1) + ')';
    }
    if (element == "a")
    {
        if (!end) links << attribute("href");
        if (links.isEmpty()) return {};
        if (!end) return links.last().isEmpty() ? "" : "[";
        const QString target = links.takeLast();
        return target.isEmpty() ? QString() : "](<" + target + ">)";
    }
    if (element == "br") return QString(QChar::LineSeparator);
    if (element == "b" || element == "strong" || element == "summary") return "**";
    if (element == "i" || element == "em") return "*";
    if (element == "code" || element == "kbd") return "`";
    if (element == "hr") return "\n\n---\n\n";
    if (element.size() == 2 && element[0] == 'h' && element[1].isDigit()) return end ? QString("\n\n") : "\n\n" + QString(std::clamp(element[1].digitValue(), 1, 6), '#') + ' ';
    static const QStringList blocks{"p", "div", "table", "tr", "ul", "ol", "details", "center", "blockquote", "section"};
    return blocks.contains(element) ? "\n\n" : element == "li" && !end ? "\n- " : element == "td" || element == "th" ? " " : "";
}

// The parts of a long formula in a line of text, which is a picture that could not go on in the next line: TeX
// ends a line behind a relation or an operator outside brackets, and this also behind a comma.
static QStringList lineParts(const QString &tex)
{
    static const QRegularExpression whole(R"(\\(?:over|atop|choose|color|displaystyle|textstyle|scriptstyle|scriptscriptstyle|bf|rm|it|sf|tt|cal|mathversion|boldmath)(?![A-Za-z]))"),
        token(R"(\\(?:[A-Za-z]+|[\s\S])|\s+|[\s\S])"),
        relation(R"(\A(?:[=<>]|\\(?:leq?|geq?|neq?|ll|gg|approx|equiv|sim|simeq|cong|propto|in|subseteq?|to|(?:long)?(?:left)?rightarrow|Rightarrow|Leftrightarrow|iff|implies|mapsto))\z)"),
        operation(R"(\A(?:[-+]|\\(?:pm|mp|times|cdot|div|cup|cap|land|lor|wedge|vee))\z)");
    if (tex.size() <= 20 || whole.match(tex).hasMatch()) return {tex}; // a switch would only hold for its part
    QStringList parts, tokens;
    for (auto it = token.globalMatch(tex); it.hasNext();) tokens << it.next().captured();
    const auto joins = [&](const QString &text) { return relation.match(text).hasMatch() || operation.match(text).hasMatch(); };
    int depth = 0, brackets = 0;
    QString part, before; // the last token that is no space
    for (int i = 0; i < tokens.size(); ++i)
    {
        const QString &now = tokens[i];
        part += now;
        if (now.trimmed().isEmpty()) continue;
        if (now == "{" || now == "\\left" || now == "\\begin") ++depth;
        else if (now == "}" || now == "\\right" || now == "\\end") --depth;
        else if (now == "(" || now == "[") ++brackets;
        else if (now == ")" || now == "]") brackets = std::max(0, brackets - 1);
        int next = i + 1;
        while (next < tokens.size() && tokens[next].trimmed().isEmpty()) ++next;
        const bool operand = !before.isEmpty() && before != "^" && before != "_" && before != "\\not" && !joins(before) && before != ",";
        const bool number = next == i + 1 && next < tokens.size() && tokens[next][0].isDigit() && !before.isEmpty() && before[0].isDigit(); // 0,5
        if (!depth && !brackets && operand && next < tokens.size() && !relation.match(tokens[next]).hasMatch() && (now == "," || now == ";" ? !number : joins(now)))
        {
            parts << part;
            part.clear();
        }
        before = now;
    }
    return parts << part;
}

// Front matter is left out, formulas become pictures, and GitHub's [!NOTE] the title of a callout.
QString MarkdownView::prepared(QString text)
{
    m_formulas.clear();
    m_images.clear();
    m_diagrams.clear();
    QStringList links;
    static const QRegularExpression front(R"(\A---[ \t]*\n[\s\S]*?\n(?:---|\.\.\.)[ \t]*(?:\n|\z))");
    text.remove(front);
    static const QRegularExpression token(
        R"((?<code>^[ >\t]*(?:(?:[-+*]|\d{1,9}[.)])[ \t]+)?(?<fence>`{3,}|~{3,})[^\n]*\n(?:[\s\S]*?^[ >\t]*\k<fence>[`~]*[ \t]*$|[\s\S]*\z)|(?<!`)(?<ticks>`+)(?!`)(?:[^`]|(?!(?<!`)\k<ticks>(?!`))`)+\k<ticks>(?!`)|\\[\\$`]|\]\(<[^<>\n]*>))"
        R"(|\$\$(?<display>(?:[^$\\]|\\[\s\S])+?)\$\$|\\\[(?<brackets>(?:(?!\n\s*\n|\\\[)[\s\S])+?)\\\])"
        R"(|(?<![\w$])\$(?=[^\s$])(?<inline>(?:[^$\\\n]|\\[^\n]|\n(?!\s*\n))*?(?:[^\s$\\]|\\[^\s]))\$(?![\d$])|\\\((?<round>(?:(?!\n\s*\n|\\\()[\s\S])+?)\\\))"
        R"(|^(?<quote>[ \t]*(?:>[ \t]*)+)\[!(?<alert>NOTE|TIP|IMPORTANT|WARNING|CAUTION)\][ \t]*$|(?<![\w:/]):(?<face>[a-z0-9_+-]+):(?!\w))"
        R"(|(?<empty>!\[\](?=\()(?:\(<[^<>\n]*>)?)|(?<html>(?:(?<=>\n)[ \t]+)?(?:<!--[\s\S]*?-->|</?[A-Za-z][A-Za-z0-9]*(?=[\s/>])(?:[^<>"']|"[^"]*"|'[^']*')*>)))",
        QRegularExpression::MultilineOption | QRegularExpression::CaseInsensitiveOption);
    // Code by its indent: behind a blank line, and not under an item of a list.
    QList<std::pair<qsizetype, qsizetype>> indented;
    bool blank = true, inList = false, inCode = false;
    for (qsizetype from = 0, end; from < text.size(); from = end + 1)
    {
        end = text.indexOf('\n', from);
        if (end < 0) end = text.size();
        static const QRegularExpression item(R"(^ {0,3}(?:>\s*)*(?:[-+*]|\d{1,9}[.)])\s)");
        const QString line = text.mid(from, end - from);
        const bool deep = line.startsWith("    ") || line.startsWith('\t');
        const bool empty = line.trimmed().isEmpty();
        if (!empty) inCode = deep && !inList && (blank || inCode);
        if (!empty && !deep) inList = item.match(line).hasMatch() || (inList && (line[0] == ' ' || !blank));
        if (!empty && inCode) indented << std::pair{from, end};
        blank = empty;
    }
    QString result;
    qsizetype last = 0;
    int blocks = 0;
    for (auto it = token.globalMatch(text); it.hasNext();)
    {
        const auto match = it.next();
        while (!indented.isEmpty() && indented.first().second < match.capturedStart()) indented.removeFirst();
        if (!indented.isEmpty() && indented.first().first <= match.capturedStart()) continue;
        if (match.hasCaptured("code"))
        {
            // A diagram stands in for its source once it is drawn.
            static const QRegularExpression mermaid(R"(\A {0,3}(?:`{3,}|~{3,})[ \t]*mermaid[ \t]*\n([\s\S]*)\n[^\n]*\z)", QRegularExpression::CaseInsensitiveOption);
            const auto diagram = mermaid.match(match.captured());
            if (diagram.hasMatch()) m_diagrams << diagram.captured(1);
            if (!diagram.hasMatch() || m_pictures.value(diagramKey(m_diagrams.last())).pixmap.isNull())
            {
                // A number behind the language tells two blocks in a row apart.
                if (!match.hasCaptured("fence")) continue;
                qsizetype at = match.capturedEnd("fence");
                while (text[at] == ' ' || text[at] == '\t') ++at;
                while (!text[at].isSpace()) ++at;
                result += QStringView(text).mid(last, at - last);
                result += '{' + QString::number(++blocks);
                last = at;
                continue;
            }
            result += QStringView(text).mid(last, match.capturedStart() - last);
            result += "![Diagram](" + diagramScheme + QString::number(m_diagrams.size() - 1) + ")";
            last = match.capturedEnd();
            continue;
        }
        if (match.hasCaptured("face") && !emoji().contains(match.captured("face").toLower())) continue;
        result += QStringView(text).mid(last, match.capturedStart() - last);
        last = match.capturedEnd();
        if (match.hasCaptured("face")) { result += emoji().value(match.captured("face").toLower()); continue; }
        if (match.hasCaptured("empty")) { result += "![Image]" + match.captured("empty").mid(3); continue; } // Qt leaves out a picture without words
        if (match.hasCaptured("html"))
        {
            const QString tag = match.captured("html").trimmed();
            if (!tag.startsWith("<!--")) result += htmlAsMarkdown(tag, links);
            continue;
        }
        if (match.hasCaptured("alert"))
        {
            int kind = 0;
            while (match.captured("alert").compare(QLatin1String(callouts[kind].name), Qt::CaseInsensitive)) ++kind;
            result += match.captured("quote") + QChar(calloutMark + kind) + callouts[kind].name + '\n' + match.captured("quote");
            continue;
        }
        const bool display = match.hasCaptured("display") || match.hasCaptured("brackets");
        QString tex;
        for (const char *name : {"display", "brackets", "inline", "round"}) tex += match.captured(name);
        static const QRegularExpression quoted(R"(\n[ \t]*(?:>[ \t]*)*)"); // the marks of a quotation around it
        tex.replace(quoted, "\n");
        const QString source = match.captured().replace('\n', ' ');
        QStringList parts{tex.trimmed()};
        const qsizetype from = source.indexOf(parts.first());
        if (!display && from > 0) parts = lineParts(parts.first());
        for (int i = 0; i < parts.size(); ++i)
        {
            const bool end = i == parts.size() - 1;
            QString shown = parts.size() == 1 ? source : parts[i];
            if (parts.size() > 1 && !i) shown.prepend(source.left(from));
            if (parts.size() > 1 && end) shown += source.mid(from + tex.trimmed().size());
            result += QString("![%1](%1)").arg(mathScheme + QString::number(m_formulas.size()));
            m_formulas << Formula{shown, parts[i] + (end ? "" : "{}"), display}; // {}: the space behind the sign stays
        }
    }
    return result += QStringView(text).mid(last);
}

QTextDocument *MarkdownView::parsed()
{
    auto *next = new QTextDocument(this); // without a layout until it is styled
    next->setUndoRedoEnabled(false);
    QFont font = QApplication::font();
    font.setPointSizeF(m_export.isEmpty() ? m_editor->font().pointSizeF() * 1.08 : 11);
    if (!m_export.isEmpty()) font.setHintingPreference(QFont::PreferNoHinting); // letters keep the places they have in the PDF
    next->setDefaultFont(font);
    next->setIndentWidth(QFontInfo(font).pixelSize() * 2);
    next->setMarkdown(prepared(m_export.isEmpty() ? m_editor->toPlainText() : m_source), QTextDocument::MarkdownFeatures(QTextDocument::MarkdownDialectGitHub) | QTextDocument::MarkdownNoHTML);
    // Qt leaves the head of a column to the left, and after a list puts an empty line into the first cell.
    for (auto it = next->rootFrame()->begin(); !it.atEnd(); ++it)
        if (auto *table = qobject_cast<QTextTable *>(it.currentFrame()))
        {
            const auto first = table->cellAt(0, 0);
            if (auto edit = first.firstCursorPosition(); first.lastCursorPosition().block() != edit.block() && edit.block().length() < 2) edit.deleteChar();
            for (int column = 0; table->rows() > 1 && column < table->columns(); ++column)
            {
                QTextBlockFormat side;
                side.setAlignment(table->cellAt(1, column).firstCursorPosition().blockFormat().alignment());
                table->cellAt(0, column).lastCursorPosition().mergeBlockFormat(side);
            }
        }
    document()->setDefaultFont(font); // columnWidth() and key() go by it
    return next;
}

QTextDocument *MarkdownView::build()
{
    const PaperColours light(!m_export.isEmpty());
    auto *next = parsed();
    style(next);
    placePictures(next);
    setMargins(next);
    fitCells(next);
    return next;
}

// Qt lets a picture that is wider than its column go on over the next ones.
void MarkdownView::fitCells(QTextDocument *document)
{
    QList<QTextTable *> tables;
    for (auto it = document->rootFrame()->begin(); !it.atEnd(); ++it)
        if (auto *table = qobject_cast<QTextTable *>(it.currentFrame())) tables << table;
    if (tables.isEmpty()) return;
    document->setTextWidth(m_export.isEmpty() ? viewport()->width() : QPageSize(paperSize).size(QPageSize::Point).width() * paperUnit());
    for (int round = 0; round < 3; ++round) // a smaller picture can make its column narrower
    {
        struct Place { int position; double width; };
        QList<Place> wide;
        for (const auto *table : std::as_const(tables))
            for (auto block = document->findBlock(table->firstPosition()); block.isValid() && block.position() <= table->lastPosition(); block = block.next())
            {
                document->documentLayout()->blockBoundingRect(block); // lays it out
                if (!block.layout()->lineCount()) continue;
                const double width = block.layout()->lineAt(0).width();
                for (auto it = block.begin(); !it.atEnd(); ++it)
                    if (const auto format = it.fragment().charFormat(); format.isImageFormat() && format.toImageFormat().width() > width + 0.5)
                        for (int i = 0; i < it.fragment().length(); ++i) wide << Place{it.fragment().position() + i, width};
            }
        if (wide.isEmpty()) return;
        for (const auto &[position, width] : std::as_const(wide))
        {
            QTextCursor edit(document);
            edit.setPosition(position);
            edit.setPosition(position + 1, QTextCursor::KeepAnchor);
            auto format = edit.charFormat().toImageFormat();
            const double factor = std::max(8.0, width) / format.width();
            format.setWidth(format.width() * factor);
            format.setHeight(format.height() * factor);
            if (const int font = format.intProperty(QTextFormat::FontPixelSize)) format.setProperty(QTextFormat::FontPixelSize, std::max(1, int(font * factor)));
            const QUrl name(format.name());
            if (const auto pixmap = document->resource(QTextDocument::ImageResource, name).value<QPixmap>(); m_export.isEmpty() && !pixmap.isNull())
                document->addResource(QTextDocument::ImageResource, name, pixmap.scaledToWidth(std::max(1, qRound(format.width() * devicePixelRatioF())), Qt::SmoothTransformation));
            edit.setCharFormat(format);
        }
    }
}

void MarkdownView::refresh()
{
    m_refresh.stop();
    const double at = place();
    const QPointer<QTextDocument> old = document(); // Qt deletes the first one itself
    auto *next = build();
    setDocument(next);
    delete old;
    m_shownWidth = columnWidth();
    setPlace(at);
    m_copy->hide();
    renderFormulas();
    drawDiagrams();
}

QColor calloutColor(const QString &name)
{
    for (const auto &kind : callouts)
        if (!name.compare(QLatin1String(kind.name), Qt::CaseInsensitive)) return themeColor(kind.colour);
    return {};
}

static QColor calloutColor(int callout)
{
    const auto &kind = callouts[std::abs(callout) - 1];
    return themeColor(kind.colour);
}

// Comments, strings, numbers and keywords of a line of code, for the languages that share their form.
// shortcut: a comment or string over several lines is coloured on its first only; KSyntaxHighlighting would know each language.
void colourCode(const QTextBlock &block)
{
    static const QHash<QString, QString> comments = []
    {
        QHash<QString, QString> marks;
        for (const auto &[mark, names] : {std::pair{"#", "python py sh bash zsh shell console yaml yml toml ruby rb r julia make makefile cmake perl dockerfile nix"},
            {"//", "c cpp c++ h hpp cs csharp java javascript js jsx typescript ts tsx go rust rs swift kotlin php scala dart json jsonc typst css scss"}, {"--", "sql lua haskell hs"}, {"%", "latex tex matlab bibtex"}})
            for (const QString &name : QString(names).split(' ')) marks.insert(name, mark);
        return marks;
    }();
    const QString comment = comments.value(block.blockFormat().stringProperty(QTextFormat::BlockCodeLanguage).section(QRegularExpression("[\\s{,]"), 0, 0).toLower());
    if (comment.isEmpty()) return;
    static const QRegularExpression token(R"re((?<comment>(?:^|(?<=\s))(?:#|//|--|%).*$|/\*.*?(?:\*/|$))|(?<string>"(?:[^"\\]|\\.)*"|'(?:[^'\\]|\\.)*'|`[^`]*`)|(?<number>\b\d[\w.]*)|(?<word>\\?\b[A-Za-z_]\w*))re");
    static const QSet<QString> keywords = []
    {
        const QStringList words = QString("and as assert async await auto bool break case catch char class const constexpr continue def default del do done double elif else end enum esac except export extends false False fi final finally float "
            "fn for foreach from func function global if impl implements import in include inline int interface is lambda let local long match mod module mut namespace new nil None not null nullptr operator or override package pass private "
            "protected pub public raise ref return self short signed sizeof static str string struct super switch template then this throw throws trait true True try type typedef typename union unsigned use using val var virtual void volatile where while with yield "
            "select SELECT FROM WHERE INSERT INTO UPDATE DELETE CREATE TABLE JOIN ON GROUP BY ORDER VALUES SET AND OR NOT NULL AS LIMIT").split(' ');
        return QSet<QString>(words.begin(), words.end());
    }();
    QTextCursor edit(block);
    const QString text = block.text();
    for (qsizetype from = 0; from < text.size();)
    {
        const auto m = token.match(text, from);
        if (!m.hasMatch()) break;
        from = m.capturedEnd();
        const char *colour = m.hasCaptured("string") ? "#C9A28A" : m.hasCaptured("number") ? "#7DC4B4" : nullptr;
        if (m.hasCaptured("comment"))
        {
            if (!m.captured().startsWith(comment) && !(comment == "//" && m.captured().startsWith("/*"))) { from = m.capturedStart() + 1; continue; }
            colour = "#6F9080";
        }
        else if (m.hasCaptured("word") && (comment == "%" ? m.captured().startsWith('\\') : keywords.contains(m.captured()))) colour = "#B294BB";
        if (!colour) continue;
        QTextCharFormat look;
        look.setForeground(themeColor(colour));
        edit.setPosition(block.position() + int(m.capturedStart()));
        edit.setPosition(block.position() + int(m.capturedEnd()), QTextCursor::KeepAnchor);
        edit.mergeCharFormat(look);
    }
}

// Sizes and spaces are those of Inkdrop's preview (@inkdropapp/css, MIT), which follow GitHub's.
void MarkdownView::style(QTextDocument *document)
{
    const double size = document->defaultFont().pointSizeF(), em = QFontInfo(document->defaultFont()).pixelSize();
    const QStringList mono = monoFont(size).families();
    const QColor text = themeColor("#DDE4E2"), quiet = themeColor("#BEC9C6"), line = themeColor("#3F4947");
    m_code.clear();
    QTextCursor edit(document);
    int callout = 0;
    for (auto block = document->begin(); block.isValid(); block = block.next())
    {
        auto format = block.blockFormat();
        const int level = format.headingLevel(), quote = format.intProperty(QTextFormat::BlockQuoteLevel);
        const bool isCode = format.hasProperty(QTextFormat::BlockCodeLanguage);
        edit.setPosition(block.position());
        if (const int kind = block.length() > 1 ? block.text()[0].unicode() - calloutMark : -1; quote && kind >= 0 && kind < int(std::size(callouts)))
        {
            callout = kind + 1;
            edit.deleteChar();
            format.setProperty(calloutProperty, callout);
        }
        const bool title = format.hasProperty(calloutProperty);
        if (!quote) callout = 0;
        else if (callout) format.setProperty(calloutProperty, -callout * (title ? -1 : 1)); // below zero for the lines under the title
        const bool cell = edit.currentTable();
        const bool rule = format.hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth);
        const auto next = block.next();
        const bool tight = block.textList() && next.isValid() && next.textList();
        format.setTopMargin(level ? (block == document->begin() ? 0 : em * 0.5) : 0);
        format.setBottomMargin(cell ? 0 : level ? (level < 3 ? em * (1 + 0.3 * (level == 1 ? 2 : 1.5)) : em) : tight ? em * 0.25 : em);
        format.setLineHeight(cell || level ? 0 : em * (isCode ? 0.2 : 0.3), QTextBlockFormat::LineDistanceHeight); // not in proportion, which would stretch lines with pictures
        format.setRightMargin(0);
        format.setLeftMargin(quote * em * 1.25 + (title ? em * 1.5 : 0));
        if (callout && title) format.setTopMargin(em * 0.5);
        if (callout && title) format.setBottomMargin(em * 0.5);
        if (callout && (!next.isValid() || !next.blockFormat().hasProperty(QTextFormat::BlockQuoteLevel))) format.setBottomMargin(em * 1.5);
        if (auto *list = block.textList(); list && list->format().style() > QTextListFormat::ListDecimal)
        {
            auto plain = list->format();
            plain.setStyle(QTextListFormat::ListStyleUndefined);
            list->setFormat(plain);
            format.setProperty(itemProperty, int(format.marker())); // NoMarker, Unchecked, Checked
            format.setMarker(QTextBlockFormat::MarkerType::NoMarker);
        }
        if (isCode)
        {
            const auto language = [](const QTextBlock &code) { return std::pair(code.blockFormat().property(QTextFormat::BlockCodeLanguage), code.blockFormat().intProperty(QTextFormat::BlockQuoteLevel)); };
            const bool after = !m_code.isEmpty() && m_code.last().second == block.blockNumber() - 1, first = !after || language(block.previous()) != language(block);
            if (first) m_code.append({block.blockNumber(), block.blockNumber()});
            else m_code.last().second = block.blockNumber();
            const bool end = !next.isValid() || language(next) != language(block);
            format.setTopMargin(!first ? 0 : block == document->begin() ? em : after ? em * 3 : block.previous().blockFormat().hasProperty(calloutProperty) ? em * 2.5 : em * 2); // the box begins 1 em above
            format.setBottomMargin(end ? em * 2 : 0);
            format.setLeftMargin(format.leftMargin() + em);
            format.setRightMargin(em);
            format.setNonBreakableLines(false);
        }
        if (rule)
        {
            format.clearProperty(QTextFormat::BlockTrailingHorizontalRulerWidth); // drawn in paintEvent, in the colour of the theme
            format.setProperty(ruleProperty, true);
        }
        edit.setBlockFormat(format);
        for (auto it = block.begin(); !it.atEnd(); ++it)
        {
            const auto fragment = it.fragment();
            auto look = fragment.charFormat();
            const bool fixed = isCode || look.fontFixedPitch();
            static constexpr double sizes[] = {1, 2, 1.5, 1.25, 1, 0.875, 0.85};
            look.clearProperty(QTextFormat::FontSizeAdjustment);
            look.setFontPointSize(size * sizes[std::clamp(level, 0, 6)] * (fixed ? 0.85 : 1));
            if (level || title || look.fontWeight() > QFont::Medium) look.setFontWeight(QFont::DemiBold);
            look.setForeground(look.isAnchor() ? themeColor("#77C8C0") : title ? calloutColor(callout) : quote && !callout ? quiet : text);
            if (fixed) look.setFontFamilies(mono);
            if (fixed && !isCode) look.setProperty(codeProperty, true);
            if (format.intProperty(itemProperty) == 2)
            {
                look.setFontStrikeOut(true);
                look.setForeground(quiet);
            }
            edit.setPosition(fragment.position());
            edit.setPosition(fragment.position() + fragment.length(), QTextCursor::KeepAnchor);
            edit.setCharFormat(look);
        }
        if (isCode) colourCode(block);
    }
    for (auto *object : document->rootFrame()->findChildren<QTextTable *>() + document->findChildren<QTextTable *>(Qt::FindDirectChildrenOnly))
    {
        auto format = object->format();
        format.setBorder(1);
        format.setBorderCollapse(true);
        format.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
        format.setBorderBrush(line);
        format.setCellPadding(em * 0.45);
        format.setCellSpacing(0);
        const auto above = document->findBlock(object->firstPosition() - 1), below = document->findBlock(object->lastPosition() + 1);
        format.setTopMargin(above.blockFormat().headingLevel() ? above.blockFormat().bottomMargin() : 0); // Qt leaves out the heading's own
        format.setBottomMargin(below.isValid() && below.length() > 1 ? em : 0);
        object->setFormat(format);
        for (int row = 0; row < object->rows(); row += row ? 2 : 1) // the head, then every other line
            for (int column = 0; column < object->columns(); ++column)
            {
                auto cell = object->cellAt(row, column);
                auto look = cell.format();
                look.setBackground(themeColor(row ? "#161D1C" : "#1F2624"));
                cell.setFormat(look);
            }
        for (int column = 0; column < object->columns(); ++column)
        {
            auto cell = object->cellAt(0, column);
            edit.setPosition(cell.firstPosition());
            edit.setPosition(cell.lastPosition(), QTextCursor::KeepAnchor);
            QTextCharFormat head;
            head.setFontWeight(QFont::DemiBold);
            edit.mergeCharFormat(head);
        }
    }
}

// Images fitted to the column and typeset formulas; the words of an image that is not on this computer,
// and the source of a formula that has no picture (yet).
void MarkdownView::placePictures(QTextDocument *document)
{
    struct Place { int position; QTextImageFormat format; };
    QList<Place> places;
    for (auto block = document->begin(); block.isValid(); block = block.next())
        for (auto it = block.begin(); !it.atEnd(); ++it)
            if (const auto fragment = it.fragment(); fragment.charFormat().isImageFormat())
                for (int i = 0; i < fragment.length(); ++i) places.prepend({fragment.position() + i, fragment.charFormat().toImageFormat()});
    QHash<QString, Picture> used;
    qint64 pixels = 0;
    int count = 0;
    const int room = columnWidth();
    for (auto &[position, format] : places)
    {
        QString name = format.name();
        if (name.startsWith(imageScheme))
        {
            const auto [source, wanted] = m_images.value(name.mid(imageScheme.size()).toInt());
            name = source;
            if (wanted > 0) format.setWidth(wanted);
        }
        Picture picture;
        auto &pixmap = picture.pixmap;
        QString instead = format.stringProperty(QTextFormat::ImageAltText), id;
        const bool math = name.startsWith(mathScheme);
        QTextCursor edit(document);
        edit.setPosition(position);
        edit.setPosition(position + 1, QTextCursor::KeepAnchor);
        if (math)
        {
            const auto formula = m_formulas.value(name.mid(mathScheme.size()).toInt());
            id = key(formula);
            instead = formula.source;
            if (m_pictures.contains(id)) used[id] = picture = m_pictures.value(id);
            if (formula.display && edit.block().length() == 2)
            {
                auto middle = edit.blockFormat();
                middle.setAlignment(Qt::AlignHCenter);
                edit.setBlockFormat(middle);
            }
        }
        else if (name.startsWith(diagramScheme))
        {
            const QString source = m_diagrams.value(name.mid(diagramScheme.size()).toInt());
            picture = m_pictures.value(diagramKey(source));
            format.setProperty(diagramSource, source);
            auto middle = edit.blockFormat();
            middle.setAlignment(Qt::AlignHCenter);
            edit.setBlockFormat(middle);
        }
        else if (const QString path = localPath(name); !path.isEmpty())
        {
            const int width = format.width() > 0 ? std::min(room, int(format.width())) : room;
            id = path + '\n' + QString::number(width) + (format.width() > 0 ? "!" : "") + QFileInfo(path).lastModified().toString(Qt::ISODateWithMs);
            picture = used.contains(id) ? used.value(id) : m_pictures.value(id);
            if (picture.pixmap.isNull() && pixels < (m_export.isEmpty() ? 64'000'000 : 256'000'000)) picture.pixmap = load(path, format.width() > 0 ? -width : width);
            if (!picture.pixmap.isNull() && !used.contains(id))
            {
                used[id] = picture;
                pixels += qint64(picture.pixmap.width()) * picture.pixmap.height(); // together no more than 256 MB, or 1 GB while a PDF is written
            }
        }
        if (pixmap.isNull())
        {
            QTextCharFormat look = format;
            look.setObjectType(QTextFormat::NoObject);
            look.clearProperty(QTextFormat::ImageName);
            look.setForeground(look.isAnchor() ? themeColor("#77C8C0") : themeColor("#899391"));
            if (math) look.setFontFamilies(monoFont(10).families());
            edit.insertText(instead.isEmpty() ? "Image: " + QUrl(name).fileName() : instead, look);
            continue;
        }
        double width = pixmap.deviceIndependentSize().width(), height = pixmap.deviceIndependentSize().height();
        if (width > room)
        {
            height *= room / width;
            width = room;
            if (m_export.isEmpty()) pixmap = pixmap.scaledToWidth(qRound(room * devicePixelRatioF()), Qt::SmoothTransformation); // Qt would leave out thin lines
        }
        // A picture is never divided between pages.
        if (const double tallest = (QPageSize(paperSize).size(QPageSize::Point).height() - 2 * paperMargin - 30) * paperUnit(); !m_export.isEmpty() && height > tallest) { width *= tallest / height; height = tallest; }
        if (math)
        {
            // Qt puts such a picture as deep below the line as its font goes, so the font sets the depth.
            format.setVerticalAlignment(QTextCharFormat::AlignBaseline);
            format.clearProperty(QTextFormat::FontPointSize);
            format.setProperty(QTextFormat::FontPixelSize, picture.font);
        }
        format.setName("picture:" + QString::number(++count));
        format.setWidth(width);
        format.setHeight(height);
        document->addResource(QTextDocument::ImageResource, QUrl(format.name()), pixmap);
        edit.setCharFormat(format);
    }
    for (const auto &formula : std::as_const(m_formulas)) // also those that are not on the page, so that they are not set again and again
        if (const QString id = key(formula); m_pictures.contains(id)) used[id] = m_pictures.value(id);
    for (const QString &source : std::as_const(m_diagrams))
        if (const QString id = diagramKey(source); m_pictures.contains(id)) used[id] = m_pictures.value(id);
    m_pictures = used;
}

// The file an image or a link names, or empty for one on another computer.
QString MarkdownView::localPath(const QString &name) const
{
    const QString document = m_editor->property("path").toString();
    const QUrl url(name);
    if (document.isEmpty() || name.isEmpty() || (url.scheme().size() > 1 && url.scheme() != "file")) return {};
    const QString path = url.scheme() == "file" ? url.toLocalFile() : QUrl::fromPercentEncoding(name.section('#', 0, 0).section('?', 0, 0).toUtf8());
    if (path.isEmpty() || leavesServer(path, document)) return {};
    const QString absolute = QDir::cleanPath(QFileInfo(document).dir().absoluteFilePath(path));
    return leavesServer(absolute, document) ? QString() : absolute;
}

// At most width wide, or exactly as wide for a negative one.
QPixmap MarkdownView::load(const QString &path, int width)
{
    if (!QFileInfo(path).isFile()) return {}; // a pipe would wait for its other end
    QImageReader reader(path);
    reader.setAutoTransform(true);
    reader.setDecideFormatFromContent(true);
    static const QList<QByteArray> pictures{"avif", "bmp", "gif", "heic", "heif", "ico", "jpeg", "jpg", "jxl", "pbm", "pgm", "png", "ppm", "svg", "tif", "tiff", "webp"};
    if (!pictures.contains(reader.format())) return {}; // Qt would also show the first page of a PDF
    if (reader.format().startsWith("svg"))
    {
        // Qt opens the files an SVG names, also on other computers.
        static const QRegularExpression outside(R"re(href\s*=\s*["']\s*(?!#|data:)|<!ENTITY|url\(\s*["']?(?!#))re", QRegularExpression::CaseInsensitiveOption);
        QFile file(path);
        if (reader.format() != "svg" || file.size() > 4'000'000 || !file.open(QIODevice::ReadOnly) || outside.match(QString::fromUtf8(file.readAll())).hasMatch()) return {};
    }
    const double dpr = m_export.isEmpty() ? devicePixelRatioF() : 2.5; // about 240 dots an inch on paper
    const QSize size = reader.size();
    const QSize shown = width < 0 || size.width() > width ? size.scaled(std::abs(width), size.height() * std::abs(width) / std::max(1, size.width()) + 1, Qt::KeepAspectRatio) : size;
    const bool scaled = !size.isEmpty() && (shown.width() * dpr < size.width() || path.endsWith(".svg", Qt::CaseInsensitive));
    if (scaled) reader.setScaledSize(shown * dpr);
    QPixmap pixmap = QPixmap::fromImage(reader.read());
    if (!pixmap.isNull()) pixmap.setDevicePixelRatio(double(pixmap.width()) / std::max(1, size.isEmpty() ? pixmap.width() : shown.width()));
    return pixmap;
}

QString MarkdownView::key(const Formula &formula) const
{
    return QStringList{formula.display ? "D" : "I", QString::number(document()->defaultFont().pointSizeF()), QString::number(density()), formula.tex}.join('\n');
}

// All new formulas in one run of pdfLaTeX, a page each, in the background.
void MarkdownView::renderFormulas()
{
    if (m_rendering || !m_directory.isValid()) return;
    const PaperColours light(!m_export.isEmpty());
    // The document opens by itself, so its formulas may not reach files or define TeX anew.
    static const QRegularExpression unsafe(
        R"(\^\^|\\(?:input|include\w*|openin|openout|read|write|immediate|special|csname|catcode|scantokens|directlua|pdf\w*|usepackage|RequirePackage|documentclass|\w*IfFileExists|verbatiminput|lstinputlisting|import|ExplSyntaxOn|def|gdef|edef|xdef|let|loop|shipout|document|makeatletter|typeout|message|show\w*)(?![A-Za-z])|\{document\})");
    const QFontMetricsF metrics(document()->defaultFont());
    const double perPoint = metrics.ascent() / 8.0; // pixels for a TeX point, so that 10 pt Computer Modern matches the text
    QStringList keys;
    QString body;
    for (const auto &formula : std::as_const(m_formulas))
    {
        const QString id = key(formula);
        if (m_pictures.contains(id) || keys.contains(id)) continue;
        int depth = 0;
        bool balanced = true;
        for (int i = 0; i < formula.tex.size(); ++i)
        {
            if (formula.tex[i] == '\\') ++i;
            else if (formula.tex[i] == '{') ++depth;
            else if (formula.tex[i] == '}') balanced &= --depth >= 0;
        }
        if (!balanced || depth || unsafe.match(formula.tex).hasMatch()) { m_pictures[id] = {}; continue; }
        QString tex = formula.tex;
        static const QRegularExpression blank(R"(\n\s*\n)"), outer(R"(\\(begin|end)\{(align|gather)\*?\})"), equation(R"(\\(?:begin|end)\{equation\*?\})");
        tex.replace(blank, "\n").replace(outer, "\\\\1{\\2ed}").remove(equation);
        body += QString("\\typeout{FOLITEX-START}\\setbox0\\hbox{\\ink\\kern.5pt$%1%2\n$\\kern.5pt}\\page\n").arg(formula.display ? "\\displaystyle " : "", tex);
        keys << id;
    }
    if (keys.isEmpty()) return;
    QString source = "\\documentclass{article}\n";
    if (std::any_of(body.cbegin(), body.cend(), [](QChar c) { return c.unicode() > 127; })) source += "\\usepackage[T5]{fontenc}\n";
    source += "\\usepackage{amsmath,amssymb,xcolor}\n\\begin{document}\n\\def\\ink{\\color[HTML]{" + themeColor("#DDE4E2").name().mid(1).toUpper() + "}}\n"
        "\\pdfhorigin=0pt\\pdfvorigin=0pt\n"
        "\\def\\page{\\dimen0=\\dimexpr\\ht0+.5pt\\relax\\ht0=\\dimen0\\dimen2=\\dimexpr\\dp0+.5pt\\relax\\dp0=\\dimen2"
        "\\pdfpagewidth=\\wd0\\pdfpageheight=\\dimexpr\\ht0+\\dp0\\relax\\shipout\\box0\\typeout{FOLITEX-END \\the\\dimen0}}\n" + body + "\\end{document}\n";
    for (const QString &file : QDir(m_directory.path()).entryList(QDir::Files)) QFile::remove(m_directory.filePath(file));
    QFile tex(m_directory.filePath("math.tex"));
    if (!tex.open(QIODevice::WriteOnly) || tex.write(source.toUtf8()) < 0) return;
    tex.close();
    m_rendering = true;
    const double dpr = density();
    auto finish = [this, keys, dpr, perPoint](const QList<double> &heights) // above the line, in points; below zero for one with an error
    {
        m_rendering = false;
        const QStringList pages = QDir(m_directory.path()).entryList({"page-*.png"}, QDir::Files, QDir::Name);
        for (int i = 0; i < keys.size(); ++i)
        {
            Picture picture;
            QPixmap pixmap;
            if (heights.value(i, -1) >= 0 && pages.size() == heights.size() && pixmap.load(m_directory.filePath(pages[i])))
            {
                QFont font = document()->defaultFont();
                const double whole = pixmap.height() / dpr, height = std::min(heights[i] * perPoint, whole), depth = whole - height; // the log could claim anything
                const bool display = keys[i].startsWith('D');
                picture.font = display ? QFontInfo(font).pixelSize() / 2 : QFontInfo(font).pixelSize() - 1; // in a line no lower than its text
                const int above = display ? 0 : std::max(0, qRound((QFontMetricsF(font).ascent() - height) * dpr));
                do font.setPixelSize(++picture.font); while (QFontMetrics(font).descent() < depth);
                const int below = qRound((QFontMetrics(font).descent() - depth) * dpr);
                picture.pixmap = QPixmap(pixmap.width(), above + pixmap.height() + below);
                picture.pixmap.fill(Qt::transparent);
                QPainter(&picture.pixmap).drawPixmap(0, above, pixmap);
                picture.pixmap.setDevicePixelRatio(dpr);
            }
            m_pictures[keys[i]] = picture;
        }
        if (!m_export.isEmpty()) finishExport();
        else if (!isHidden()) refresh();
    };
    auto run = [this](const QString &program, const QStringList &arguments, std::function<void(const QString &)> done)
    {
        auto *process = new QProcess(this);
        process->setWorkingDirectory(m_directory.path());
        auto environment = QProcessEnvironment::systemEnvironment();
        environment.insert("openin_any", "p"); // TeX Live: no files outside the folder and the TeX trees
        process->setProcessEnvironment(environment);
        connect(process, &QProcess::finished, this, [process, done] { process->deleteLater(); done(QString::fromUtf8(process->readAllStandardOutput())); });
        connect(process, &QProcess::errorOccurred, this, [process, done](QProcess::ProcessError error)
        {
            if (error == QProcess::FailedToStart) { process->deleteLater(); done({}); }
        });
        QTimer::singleShot(30000, process, &QProcess::kill);
        process->start(findProgram(program), arguments);
    };
    run("pdflatex", {"-no-shell-escape", "-interaction=nonstopmode", "math.tex"}, [run, finish, perPoint, dpr](const QString &log)
    {
        QList<double> heights;
        static const QRegularExpression error(R"(^!)", QRegularExpression::MultilineOption);
        const QStringList parts = log.split("FOLITEX-START").mid(1);
        for (const QString &part : parts)
            if (part.contains("FOLITEX-END"))
                heights << (error.match(part.section("FOLITEX-END", 0, 0)).hasMatch() ? -1 : part.section("FOLITEX-END ", 1).section("pt", 0, 0).toDouble());
        if (heights.isEmpty()) { finish({}); return; }
        run("pdftocairo", {"-png", "-transp", "-r", QString::number(72.27 * perPoint * dpr), "math.pdf", "page"}, [finish, heights](const QString &) { finish(heights); });
    });
}

QString MarkdownView::diagramKey(const QString &source) const { return QStringList{"M", lightTheme() || !m_export.isEmpty() ? "light" : "dark", source}.join('\n'); }

// Mermaid blocks, one after the other, by mmdr where it is installed. It needs no browser and asks no other
// computer for pictures, as mermaid-cli would for a document that names some.
// shortcut: it draws at one size, so the picture is a little soft on a dense screen; its SVG needs more than Qt can show.
void MarkdownView::drawDiagrams()
{
    if (m_drawing || !m_directory.isValid()) return;
    const PaperColours light(!m_export.isEmpty());
    QString source;
    for (const QString &diagram : std::as_const(m_diagrams)) if (!m_pictures.contains(diagramKey(diagram))) { source = diagram; break; }
    if (source.isNull()) return;
    const QDir folder(m_directory.path() + "/diagram"); // not among the files of the formulas
    if (!folder.mkpath(".")) return;
    QFile::remove(folder.filePath("out.png"));
    const auto colour = [](const char *name) { return themeColor(name).name(); };
    QFile config(folder.filePath("config.json"));
    if (!config.open(QIODevice::WriteOnly)) return;
    // Named as Qt found it, for mmdr takes odd letters from any font when it does not know the first one.
    const QString family = '"' + QFontInfo(document()->defaultFont()).family() + "\", Arial, Helvetica, \"Noto Sans\", \"DejaVu Sans\", sans-serif";
    QJsonObject look{{"fontFamily", family}, {"fontSize", QFontInfo(document()->defaultFont()).pixelSize()}};
    // Mermaid's own colours, as GitHub shows them, where the theme of mmdr has others.
    for (const auto &[token, names] : {std::pair{"#0E1514", "background"}, {"#ECECFF", "primaryColor actorBkg"}, {"#9370DB", "primaryBorderColor actorBorder actorLine"},
             {"#333333", "lineColor"}, {"#E8E8E8", "edgeLabelBackground"}})
        for (const QString &name : QString(names).split(' ')) look.insert(name, colour(token));
    config.write(QJsonDocument(QJsonObject{{"themeVariables", look}}).toJson());
    config.close();
    m_drawing = true;
    auto *process = new QProcess(this);
    process->setWorkingDirectory(folder.path());
    const auto done = [this, process, folder, id = diagramKey(source)]
    {
        process->deleteLater();
        m_drawing = false;
        m_pictures[id].pixmap = QPixmap(folder.filePath("out.png")); // null for one it cannot draw, whose source stays
        for (const QString &diagram : std::as_const(m_diagrams)) if (!m_pictures.contains(diagramKey(diagram))) { drawDiagrams(); return; }
        if (!m_export.isEmpty()) finishExport();
        else if (!isHidden()) refresh();
    };
    connect(process, &QProcess::finished, this, done);
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error)
    {
        if (error != QProcess::FailedToStart) return;
        process->deleteLater(); // it is not installed: all stay as source
        m_drawing = false;
        for (const QString &diagram : std::as_const(m_diagrams)) m_pictures.insert(diagramKey(diagram), {});
        if (!m_export.isEmpty()) finishExport();
    });
    QTimer::singleShot(10000, process, &QProcess::kill);
    process->start(findProgram("mmdr"), {"-i", "-", "-o", "out.png", "-e", "png", "-c", "config.json", "-t", lightTheme() ? "default" : "dark"});
    process->write(source.toUtf8() + '\n');
    process->closeWriteChannel();
}

QRectF MarkdownView::codeBox(const std::pair<int, int> &blocks) const
{
    return codeBox(blocks, document(), QRectF(0, verticalScrollBar()->value(), viewport()->width(), viewport()->height()));
}

QRectF MarkdownView::codeBox(const std::pair<int, int> &blocks, const QTextDocument *document, const QRectF &area) const
{
    const auto first = document->findBlockByNumber(blocks.first), last = document->findBlockByNumber(blocks.second);
    const auto *layout = document->documentLayout();
    const double em = QFontInfo(document->defaultFont()).pixelSize(), scroll = area.top();
    const QRectF top = layout->blockBoundingRect(first);
    return QRectF(QPointF(top.left() + first.blockFormat().indent() * document->indentWidth() + first.blockFormat().leftMargin() - em, top.top() - em - scroll),
        QPointF(area.width() - document->rootFrame()->frameFormat().rightMargin(), layout->blockBoundingRect(last).bottom() + em - scroll));
}

// The source of the Mermaid diagram this paragraph is, if it is one.
QString MarkdownView::diagramIn(const QTextBlock &block)
{
    return block.begin().atEnd() ? QString() : block.begin().fragment().charFormat().stringProperty(diagramSource);
}

// The button that copies the code or the source of the diagram under the pointer.
void MarkdownView::showCopy(const QPoint &at)
{
    auto blocks = m_code;
    if (const auto block = cursorForPosition(at).block(); !diagramIn(block).isEmpty()) blocks.append({block.blockNumber(), block.blockNumber()});
    for (const auto &code : std::as_const(blocks))
    {
        const QRect box = codeBox(code).toRect();
        if (!box.contains(at)) continue;
        if (m_copy->isVisible() && m_copied == code) return;
        m_copied = code;
        m_copy->setIcon(iconPixmap("doc_on_doc"));
        m_copy->setStyleSheet(themed("QToolButton { background:#252B2A; border:1px solid #3F4947; border-radius:6px; padding:0; } QToolButton:hover { background:#324B48; }"));
        m_copy->move(box.right() - m_copy->width() - 6, std::max(6, box.top() + 6));
        m_copy->show();
        m_copy->raise();
        return;
    }
    m_copy->hide();
}

void MarkdownView::mouseMoveEvent(QMouseEvent *event)
{
    QTextBrowser::mouseMoveEvent(event);
    if (!event->buttons()) showCopy(event->position().toPoint());
}

bool MarkdownView::viewportEvent(QEvent *event)
{
    if (event->type() == QEvent::Leave) m_copy->hide();
    return QTextBrowser::viewportEvent(event);
}

QList<int> MarkdownView::headings() const
{
    QList<int> blocks;
    for (auto block = document()->begin(); block.isValid(); block = block.next())
        if (block.blockFormat().headingLevel()) blocks << block.blockNumber();
    return blocks;
}

double MarkdownView::place() const
{
    QList<double> tops{0};
    for (int block : headings()) tops << document()->documentLayout()->blockBoundingRect(document()->findBlockByNumber(block)).top();
    tops << std::max(tops.last() + 1, document()->documentLayout()->documentSize().height());
    const double top = verticalScrollBar()->value() + 1;
    int i = 0;
    while (i + 2 < tops.size() && tops[i + 1] <= top) ++i;
    return i + std::clamp((top - tops[i]) / std::max(1.0, tops[i + 1] - tops[i]), 0.0, 0.999);
}

void MarkdownView::setPlace(double place)
{
    QList<double> tops{0};
    for (int block : headings()) tops << document()->documentLayout()->blockBoundingRect(document()->findBlockByNumber(block)).top();
    tops << document()->documentLayout()->documentSize().height();
    const int i = std::clamp(int(place), 0, int(tops.size()) - 2);
    verticalScrollBar()->setValue(qRound(tops[i] + (place - i) * (tops[i + 1] - tops[i])));
}

static QList<int> headingLines(const Editor *editor)
{
    QList<int> lines{1};
    for (const auto &entry : Editor::outline(editor->toPlainText(), false, true)) lines << entry.line;
    return lines << editor->document()->blockCount() + 1;
}

void MarkdownView::open(int line)
{
    setGeometry(m_editor->pageRect());
    show();
    raise();
    refresh();
    showLine(line);
    m_openedAt = verticalScrollBar()->value();
}

void MarkdownView::showLine(int line)
{
    const auto lines = headingLines(m_editor);
    int i = 0;
    while (i + 2 < lines.size() && lines[i + 1] <= line) ++i;
    if (line > 1) setPlace(i + double(line - lines[i]) / std::max(1, lines[i + 1] - lines[i]));
    else verticalScrollBar()->setValue(0);
}

int MarkdownView::line() const
{
    if (verticalScrollBar()->value() == m_openedAt) return 0;
    const auto lines = headingLines(m_editor);
    const double at = place();
    const int i = std::clamp(int(at), 0, int(lines.size()) - 2);
    return lines[i] + int((at - i) * (lines[i + 1] - lines[i]));
}

bool MarkdownView::showHeading(int line)
{
    const int i = int(headingLines(m_editor).mid(1).indexOf(line));
    if (i < 0 || i >= headings().size()) return false;
    setPlace(i + 1);
    return true;
}

// GitHub's names: lower case, without punctuation, dashes for spaces, -1 for a second one.
QString MarkdownView::anchor(const QString &heading, QHash<QString, int> &seen)
{
    static const QRegularExpression punctuation(R"([^\p{L}\p{N}\p{M}_ -])");
    QString name = heading.toLower().remove(punctuation).replace(' ', '-');
    const QString first = name;
    while (seen.contains(name)) name = first + '-' + QString::number(++seen[first]);
    seen.insert(name, 0);
    return name;
}

void MarkdownView::follow(const QUrl &url)
{
    if (url.path().isEmpty() && url.scheme().isEmpty() && url.hasFragment())
    {
        const QString wanted = url.fragment(QUrl::FullyDecoded).toLower();
        QHash<QString, int> seen;
        for (int number : headings())
        {
            if (anchor(document()->findBlockByNumber(number).text(), seen) != wanted) continue;
            verticalScrollBar()->setValue(int(document()->documentLayout()->blockBoundingRect(document()->findBlockByNumber(number)).top()));
            return;
        }
        scrollToAnchor(url.fragment());
        return;
    }
    if (QStringList{"http", "https", "mailto"}.contains(url.scheme())) { QDesktopServices::openUrl(url); return; }
    // Files open as text or PDF in this window, never through the system, which would run a program.
    const QString path = localPath(url.toString());
    if (path.isEmpty() || !QFileInfo(path).isFile()) emit m_editor->notice("Cannot open " + url.toDisplayString());
    else emit m_editor->openRequested(path);
}

void MarkdownView::setMargins(QTextDocument *document)
{
    const double side = std::max(24, (viewport()->width() - columnWidth()) / 2);
    auto format = document->rootFrame()->frameFormat();
    format.setLeftMargin(side);
    format.setRightMargin(side);
    format.setTopMargin(22);
    format.setBottomMargin(40);
    if (!m_export.isEmpty()) format.setMargin(paperMargin * paperUnit());
    document->rootFrame()->setFrameFormat(format);
}

void MarkdownView::resizeEvent(QResizeEvent *event)
{
    const double at = place();
    setMargins(document());
    QTextBrowser::resizeEvent(event);
    setPlace(at);
    if (columnWidth() != m_shownWidth) m_refresh.start(); // the pictures fit the column
}

void MarkdownView::wheelEvent(QWheelEvent *event)
{
    if (!event->modifiers().testFlag(Qt::ControlModifier)) { QTextBrowser::wheelEvent(event); return; }
    if (const int steps = event->angleDelta().y()) emit m_editor->fontZoomRequested(steps > 0 ? 1 : -1);
    event->accept();
}

void MarkdownView::paintEvent(QPaintEvent *event)
{
    QPainter painter(viewport());
    if (m_editor->beside()) painter.fillRect(0, 0, 1, viewport()->height(), themeColor("#3F4947"));
    paintBehind(painter, document(), QRectF(0, verticalScrollBar()->value(), viewport()->width(), viewport()->height()));
    painter.end();
    QTextBrowser::paintEvent(event);
}

// The boxes of code and callouts, the bars of quotations, the boxes of tasks.
void MarkdownView::paintBehind(QPainter &painter, const QTextDocument *document, const QRectF &area) const
{
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    painter.setPen(Qt::NoPen);
    auto *layout = document->documentLayout();
    const auto root = document->rootFrame()->frameFormat();
    const double left = root.leftMargin(), right = area.width() - root.rightMargin(), scroll = area.top(),
        em = QFontInfo(document->defaultFont()).pixelSize();
    const auto rectOf = [&](const QTextBlock &block) { return layout->blockBoundingRect(block).translated(0, -scroll); };
    const auto shown = [&](const QRectF &rect) { return rect.bottom() >= 0 && rect.top() <= area.height(); };
    for (auto block = document->begin(); block.isValid(); block = block.next())
    {
        const auto format = block.blockFormat();
        QRectF rect = rectOf(block);
        if (rect.top() > area.height() + em * 2) break;
        const int callout = format.intProperty(calloutProperty), quote = format.intProperty(QTextFormat::BlockQuoteLevel);
        if (callout > 0)
        {
            auto last = block;
            while (last.next().isValid() && last.next().blockFormat().intProperty(calloutProperty) == -callout) last = last.next();
            painter.setBrush(calloutColor(callout));
            painter.drawRect(QRectF(QPointF(left, rect.top() - em * 0.5), QPointF(left + em * 0.25, rectOf(last).bottom() + em * 0.5)));
            const double size = em * 1.15;
            painter.drawPixmap(QRectF(left + em * 1.25, rect.top() + (rect.height() - size) / 2, size, size), iconPixmap(callouts[callout - 1].icon, calloutColor(callout).name(), m_export.isEmpty() ? 24 : 72), {});
        }
        else if (quote && !callout)
        {
            if (const auto next = block.next(); next.isValid() && next.blockFormat().hasProperty(QTextFormat::BlockQuoteLevel)) rect.setBottom(rectOf(next).top());
            painter.setBrush(themeColor("#3F4947"));
            for (int i = 0; i < quote; ++i) painter.drawRect(QRectF(left + i * em * 1.25, rect.top(), em * 0.25, rect.height()));
        }
        if (format.hasProperty(ruleProperty)) painter.fillRect(QRectF(left, rect.center().y(), right - left, 2), themeColor("#3F4947"));
        if (const int level = format.headingLevel(); level == 1 || level == 2)
            painter.fillRect(QRectF(rect.left() + format.leftMargin(), qRound(rect.bottom() + em * 0.3 * (level == 1 ? 2 : 1.5)), right - rect.left() - format.leftMargin(), level == 1 ? 2 : 1), themeColor("#3F4947"));
        if (!shown(rect) || !block.layout()->lineCount()) continue;
        if (const int task = format.intProperty(itemProperty); format.hasProperty(itemProperty))
        {
            const QTextLine line = block.layout()->lineAt(0);
            const QRectF box(rect.left() + line.x() - em * 1.5, rect.top() + line.y() + (line.ascent() + line.descent() - em) / 2, em, em);
            painter.setBrush(task == 2 ? themeColor("#81D5CC") : Qt::transparent);
            if (!task) painter.setBrush(themeColor("#DDE4E2"));
            painter.setPen(QPen(themeColor(task == 2 ? "#81D5CC" : "#899391"), 1.2));
            if (task) painter.drawRoundedRect(box, 3.5, 3.5);
            else
            {
                painter.setPen(Qt::NoPen);
                painter.drawEllipse(box.center() + QPointF(em * 0.1, 0), em * 0.17, em * 0.17);
            }
            if (task == 2)
            {
                painter.setPen(QPen(themeColor("#003733"), 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                painter.drawPolyline(QPolygonF{box.topLeft() + QPointF(em * 0.25, em * 0.53), box.topLeft() + QPointF(em * 0.43, em * 0.71), box.topLeft() + QPointF(em * 0.76, em * 0.31)});
            }
            painter.setPen(Qt::NoPen);
        }
        painter.setBrush(themeColor("#1F2624"));
        for (auto it = block.begin(); !it.atEnd(); ++it)
        {
            const auto fragment = it.fragment();
            if (!fragment.charFormat().hasProperty(codeProperty)) continue;
            const int from = fragment.position() - block.position(), to = from + fragment.length();
            for (int i = 0; i < block.layout()->lineCount(); ++i)
            {
                const QTextLine line = block.layout()->lineAt(i);
                const int a = std::max(from, line.textStart()), b = std::min(to, line.textStart() + line.textLength());
                if (a >= b) continue;
                const double x = line.cursorToX(a), ascent = QFontMetricsF(fragment.charFormat().font()).ascent(), descent = QFontMetricsF(fragment.charFormat().font()).descent();
                painter.drawRoundedRect(QRectF(rect.left() + x - 2, rect.top() + line.y() + line.ascent() - ascent, line.cursorToX(b) - x + 4, ascent + descent), 4, 4);
            }
        }
    }
    painter.setBrush(themeColor("#161D1C"));
    painter.setPen(themeColor("#3F4947"));
    for (const auto &[first, last] : std::as_const(m_code))
    {
        const QRectF box = codeBox({first, last}, document, area);
        if (shown(box)) painter.drawRoundedRect(box.toRect().toRectF().translated(0.5, 0.5), 6, 6);
    }
}
