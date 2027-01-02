// Editor methods that save keystrokes: pairs, tables, environments, whole lines, pictures and file names.
#include "editor.h"
#include "window.h"
#include <QAbstractItemView>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QImage>
#include <QKeyEvent>
#include <QMimeData>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextBoundaryFinder>
#include <QUrl>
#include <algorithm>

namespace
{
// Environments whose rows are cells separated by & and ended by a double backslash.
const QRegularExpression cellEnvironment(
    R"(^(tabular[xy*]?|xltabular|longtable|tabu|tblr|array|align(at|ed|edat)?\*?|flalign\*?|eqnarray\*?|split|[dr]?cases\*?|[pbBvV]?(small)?matrix\*?)$)");
// The same and the ones whose lines end so but have no cells.
const QRegularExpression rowEnvironment(cellEnvironment.pattern().chopped(2) + R"(|gather(ed)?\*?|multline\*?)$)");
const QRegularExpression textTable(R"(^(tabular[xy*]?|xltabular|longtable|tabu|tblr|array)$)");
const QRegularExpression anyList(R"(^((itemize|enumerate|description)\*?|compactitem|compactenum|compactdesc|tasks)$)");
const QRegularExpression itemLine(R"(^\s*\\(item|task)(?![A-Za-z]))");
bool labelled(const QString &list) { return list.startsWith("desc") || list == "compactdesc"; }
QString itemMark(const QString &list) { return list == "tasks" ? "\\task" : "\\item"; }
const QStringList pictures = {"png", "jpg", "jpeg", "pdf", "eps"};

// The innermost environment around a position; offsets are of the names in \begin{…} and \end{…}, -1 when missing.
struct Around
{
    QString name;
    int begin = -1, end = -1;
};

Around environmentAround(const QString &source, int position)
{
    static const QRegularExpression mark(R"(\\(begin|end)\s*\{([^{}\n]+)\})");
    QList<Around> open;
    QStringList inner; // environments opened after the position
    for (auto it = mark.globalMatch(source); it.hasNext();)
    {
        const auto m = it.next();
        const bool begins = m.capturedLength(1) == 5;
        if (begins && m.capturedStart() < position) open << Around{m.captured(2), int(m.capturedStart(2)), -1};
        else if (begins) inner << m.captured(2);
        else if (m.capturedEnd() <= position)
        {
            // What was opened since and never closed ends here too; an \\end without its \\begin ends nothing.
            for (int i = int(open.size()) - 1; i >= 0; --i) if (open[i].name == m.captured(2)) { open.resize(i); break; }
        }
        else if (open.isEmpty()) break;
        else if (const auto i = inner.lastIndexOf(m.captured(2)); i >= 0) inner.resize(i);
        else
        {
            if (m.captured(2) == open.last().name) open.last().end = int(m.capturedStart(2));
            break;
        }
    }
    return open.isEmpty() ? Around{} : open.last();
}

// Where the cells of a row lie, without the spaces around them; end is where the double backslash or comment starts.
struct Row
{
    QList<std::pair<int, int>> cells;
    int end = 0;
    bool ended = false; // has its double backslash
};

Row rowOf(const QString &line)
{
    const QString code = codeOf(line);
    Row row;
    QList<int> cuts{-1};
    int depth = 0;
    row.end = int(code.size());
    for (int i = 0; i < code.size(); ++i)
    {
        if (code[i] == '\\')
        {
            if (depth == 0 && i + 1 < code.size() && code[i + 1] == '\\') { row.end = i; row.ended = true; break; }
            ++i;
        }
        else if (code[i] == '{') ++depth;
        else if (code[i] == '}') --depth;
        else if (code[i] == '&' && depth == 0) cuts << i;
    }
    cuts << row.end;
    for (int i = 0; i + 1 < cuts.size(); ++i)
    {
        int from = cuts[i] + 1, to = cuts[i + 1];
        while (from < to && code[from].isSpace()) ++from;
        while (to > from && code[to - 1].isSpace()) --to;
        // An empty cell of several spaces: write after the first one.
        if (from == to && to - cuts[i] > 2) from = to = cuts[i] + 2;
        row.cells << std::pair{from, to};
    }
    return row;
}

QString indentOf(const QString &line)
{
    int n = 0;
    while (n < line.size() && line[n].isSpace()) ++n;
    return line.left(n);
}

// The cells of the environment around a position, over any number of lines; rules, captions and the like are not in them.
struct Cell
{
    int rawFrom = 0, rawTo = 0; // between the separators
    int from = 0, to = 0;       // without the spaces around
    int row = 0;
};
struct Grid
{
    QList<Cell> cells;
    int rows = 0, columns = 0, bodyFrom = 0, bodyTo = 0;
    bool counted = false; // columns come from the column specification or another row
};

int groupEnd(const QString &s, int at, QChar open, QChar close) // behind the group that starts at `at`
{
    int depth = 0;
    for (int i = at; i < s.size(); ++i)
    {
        if (s[i] == '\\') ++i;
        else if (s[i] == open) ++depth;
        else if (s[i] == close && --depth == 0) return i + 1;
    }
    return int(s.size());
}

// {l S[table-format=2.1] *{3}{c} @{}} has five columns, colspec={lcr} three.
int columnsOf(const QString &spec)
{
    static const QRegularExpression named(R"(colspec\s*=\s*\{)");
    if (const auto m = named.match(spec); m.hasMatch())
    {
        const int from = int(m.capturedEnd()) - 1;
        return columnsOf(spec.mid(from + 1, groupEnd(spec, from, '{', '}') - from - 2));
    }
    if (spec.contains('=') && !spec.contains('[')) return 0;
    int count = 0;
    for (int i = 0; i < spec.size(); ++i)
    {
        const QChar c = spec[i];
        if (c == '*' && i + 1 < spec.size() && spec[i + 1] == '{')
        {
            const int times = groupEnd(spec, i + 1, '{', '}'), body = groupEnd(spec, times, '{', '}');
            count += std::clamp(spec.mid(i + 2, times - i - 3).toInt(), 0, 100) * columnsOf(spec.mid(times + 1, body - times - 2));
            i = body - 1;
        }
        else if (QString("@!><").contains(c) && i + 1 < spec.size() && spec[i + 1] == '{') i = groupEnd(spec, i + 1, '{', '}') - 1;
        else if (c == '[') i = groupEnd(spec, i, '[', ']') - 1;
        else if (c == '{') i = groupEnd(spec, i, '{', '}') - 1;
        else if (c.isLetter()) ++count;
    }
    return count;
}

Grid gridOf(const QString &source, const Around &around)
{
    Grid grid;
    int i = around.begin + int(around.name.size()) + 1;
    const auto blanks = [&] { while (i < source.size() && source[i] == ' ') ++i; };
    static const QRegularExpression wide(R"(^(tabular[xy*]|xltabular)$)"), counted(R"(^(x?alignat\*?|alignedat)$)");
    const bool table = textTable.match(around.name).hasMatch();
    int groups = table ? 1 + wide.match(around.name).hasMatch() : counted.match(around.name).hasMatch();
    QString spec;
    blanks();
    if (around.name == "tabu") while (i < source.size() && source[i] != '{' && source[i] != '\n') ++i;
    while (i < source.size() && ((source[i] == '[' && (table || around.name.endsWith("ed") || around.name.contains("matrix"))) || (source[i] == '{' && groups > 0)))
    {
        const bool brace = source[i] == '{';
        const int end = groupEnd(source, i, source[i], brace ? '}' : ']');
        if (brace) { spec = source.mid(i + 1, end - i - 2); --groups; }
        i = end;
        blanks();
    }
    grid.bodyFrom = i;
    if (around.end >= 0) grid.bodyTo = int(source.lastIndexOf("\\end", around.end));
    else
    {
        // Not finished: to the first empty line or the next environment that ends or starts.
        static const QRegularExpression stop(R"(\n[ \t]*\n|\\(begin|end)\s*\{)");
        const auto m = stop.match(source, i);
        grid.bodyTo = m.hasMatch() ? int(m.capturedStart()) : int(source.size());
    }
    static const QRegularExpression skipped(R"(\G\s*\\(?:hline|cline\s*\{[^{}]*\}|cmidrule(?:\[[^\]]*\]|\([^)]*\))*\s*\{[^{}]*\}|(?:top|mid|bottom)rule(?:\[[^\]]*\])?|addlinespace(?:\[[^\]]*\])?)"
        R"(|specialrule(?:\{[^{}]*\}){3}|morecmidrules|end(?:first|last)?(?:head|foot)|displaybreak(?:\[\d\])?|pagebreak(?:\[\d\])?)"
        R"(|(?:caption\*?(?:\[[^\]]*\])?|label|intertext|shortintertext|noalign)\s*\{(?:[^{}]|\{(?:[^{}]|\{[^{}]*\})*\})*\})(?![A-Za-z]))");
    int start = i, first = 0, braces = 0, inner = 0;
    const auto add = [&](int to)
    {
        Cell cell{start, to, 0, 0, grid.rows};
        if (grid.cells.size() == first)
            for (auto m = skipped.match(source, cell.rawFrom); m.hasMatch() && m.capturedEnd() <= to; m = skipped.match(source, cell.rawFrom)) cell.rawFrom = int(m.capturedEnd());
        cell.from = cell.rawFrom;
        cell.to = to;
        while (cell.from < to && source[cell.from].isSpace()) ++cell.from;
        while (cell.to > cell.from && source[cell.to - 1].isSpace()) --cell.to;
        grid.cells << cell;
    };
    const auto endRow = [&](int to)
    {
        add(to);
        const bool blank = grid.cells.size() == first + 1 && grid.cells.last().from == grid.cells.last().to;
        if (blank && (first > 0 || to < grid.bodyTo)) grid.cells.removeLast(); // only rules, or what follows the last row
        else ++grid.rows;
        first = int(grid.cells.size());
    };
    for (; i < grid.bodyTo; ++i)
    {
        const QChar c = source[i];
        if (c == '\\')
        {
            const auto rest = QStringView(source).mid(i, 6);
            if (rest.startsWith(u"\\begin")) ++inner;
            else if (rest.startsWith(u"\\end{") || rest.startsWith(u"\\end ")) --inner;
            else if (braces == 0 && inner == 0 && i + 1 < grid.bodyTo && source[i + 1] == '\\')
            {
                endRow(i);
                i += 2;
                if (i < grid.bodyTo && source[i] == '*') ++i;
                if (i < grid.bodyTo && source[i] == '[') i = groupEnd(source, i, '[', ']');
                start = i--;
                continue;
            }
            ++i;
        }
        else if (c == '{') ++braces;
        else if (c == '}') --braces;
        else if (c == '&' && braces == 0 && inner == 0) { add(i); start = i + 1; }
    }
    endRow(grid.bodyTo);
    // An empty cell: where text would go, one space from the separator or at the indentation of the rows.
    int indent = -1;
    const auto lineOf = [&source](int at) { return int(source.lastIndexOf('\n', at - 1)) + 1; };
    for (const auto &cell : grid.cells)
        if (cell.from < cell.to && indent < 0 && source.mid(lineOf(cell.from), cell.from - lineOf(cell.from)).trimmed().isEmpty()) indent = cell.from - lineOf(cell.from);
    for (int k = 0; k < grid.cells.size(); ++k)
    {
        Cell &cell = grid.cells[k];
        if (cell.from < cell.to) continue;
        const int line = lineOf(cell.rawTo);
        // Only the first cell of a row can start on a later line; one behind an & stays beside it.
        if (line > cell.rawFrom && (k == 0 || grid.cells[k - 1].row != cell.row)) cell.from = std::min(cell.rawTo, std::max(line + std::max(indent, 0), cell.rawTo - 1));
        else cell.from = std::min(cell.rawFrom + 1, cell.rawTo);
        cell.to = cell.from;
    }
    grid.columns = columnsOf(spec);
    QList<int> sizes(grid.rows, 0);
    for (const auto &cell : grid.cells) ++sizes[cell.row];
    if (!table) grid.columns = 0;
    grid.counted = grid.columns > 0 || grid.rows > 1;
    for (int size : sizes) grid.columns = std::max(grid.columns, size);
    return grid;
}

// Plain words as LaTeX: the characters that mean something else are written so that they print.
QString escapedText(const QString &text)
{
    QString out;
    for (QChar c : text)
    {
        if (QString("&%$#_{}").contains(c)) out += QString('\\') + c;
        else if (c == '\\') out += "\\textbackslash{}";
        else if (c == '~') out += "\\textasciitilde{}";
        else if (c == '^') out += "\\textasciicircum{}";
        else out += c;
    }
    return out;
}

QString escapedCell(const QString &text) { return escapedText(text.simplified()); }

// As many places as the text takes: letters with their accents are one, emoji and Chinese two.
int widthOf(const QString &text)
{
    int width = 0;
    QTextBoundaryFinder letters(QTextBoundaryFinder::Grapheme, text);
    for (qsizetype from = 0, to = letters.toNextBoundary(); to > 0; from = to, to = letters.toNextBoundary())
    {
        const char32_t c = QStringView(text).mid(from, to - from).toUcs4().value(0);
        width += (c >= 0x1100 && c <= 0x115F) || (c >= 0x2E80 && c <= 0xA4CF) || (c >= 0xAC00 && c <= 0xD7A3) || (c >= 0xF900 && c <= 0xFAFF)
            || (c >= 0xFF00 && c <= 0xFF60) || (c >= 0x1F300 && c <= 0x1FAFF) ? 2 : 1;
    }
    return width;
}
}

bool Editor::typeDollar()
{
    auto cursor = textCursor();
    if (cursor.hasSelection())
    {
        insertTemplate("$\u2022$");
        return true;
    }
    if (escaped(document(), cursor.position())) return false;
    const QChar next = document()->characterAt(cursor.position());
    if (mathAtCursor())
    {
        if (next != '$') return false;
        moveCursor(QTextCursor::NextCharacter); // over the closing one
        return true;
    }
    if (next.isLetterOrNumber() || next == '$' || next == '\\') return false;
    cursor.beginEditBlock();
    cursor.insertText("$$");
    cursor.endEditBlock();
    cursor.movePosition(QTextCursor::PreviousCharacter);
    setTextCursor(cursor);
    return true;
}

// Inside $…$, by the state the highlighter left at the line's start and the dollars since.
bool Editor::mathAtCursor() const
{
    const auto cursor = textCursor();
    if (typst()) return typstAt(cursor.block(), cursor.positionInBlock()) & TypstMath;
    const QString before = codeOf(cursor.block().text().left(cursor.positionInBlock()));
    bool math = dollarMathOpen(cursor.block());
    for (int i = 0; i < before.size(); ++i)
        if (before[i] == '\\') ++i;
        else if (before[i] == '$') math = !math;
    return math;
}

// \( \[ \left( \left[ \left\{ get their closing half; Tab moves past it.
bool Editor::typeDelimiter(QChar typed)
{
    auto cursor = textCursor();
    if (cursor.hasSelection() || !latex() || rawText(cursor.block())) return false;
    const QString line = cursor.block().text(), before = line.left(cursor.positionInBlock()), after = line.mid(cursor.positionInBlock());
    if (codeOf(before).size() < before.size()) return false;
    const int open = QString("([{|").indexOf(typed), close = QString(")]}").indexOf(typed);
    const bool slash = escaped(document(), cursor.position());
    if (close >= 0 && slash && close < 2 && after.startsWith(QString('\\') + typed))
    {
        cursor.setPosition(cursor.position() + 2, QTextCursor::KeepAnchor); // the half written ahead
        cursor.insertText(typed);
        return true;
    }
    if (open < 0 || (!after.isEmpty() && after[0].isLetterOrNumber())) return false;
    const QChar closing = QString(")]}|")[open];
    static const QRegularExpression left(R"(\\left\s*$)"), leftSlash(R"(\\left\s*\\$)");
    if (before.contains(slash ? leftSlash : left))
        insertTemplate(typed + QString("\u2022\\right") + (slash ? "\\" : "") + closing);
    else if (slash && open < 2)
        insertTemplate(typed + QString("\u2022\\") + closing);
    else return false;
    m_completion->popup()->hide(); // it was open for \\left
    return true;
}

bool Editor::mixedInterval(QChar typed, QChar next) const
{
    const auto cursor = textCursor();
    if (cursor.hasSelection() || !((typed == ')' && next == ']') || (typed == ']' && next == ')')) || escaped(document(), cursor.position())) return false;
    static const QRegularExpression math(R"(^(equation|align|alignat|aligned|gather|gathered|multline|flalign|eqnarray|displaymath|math|split|array|[dr]?cases|[pbBvV]?(small)?matrix)\*?$)");
    const QString source = maskedSource(toPlainText()).left(cursor.position()), line = cursor.block().text().left(cursor.positionInBlock());
    if (!mathAtCursor() && mathAt(cursor.position()).isEmpty() && line.count("$$") % 2 == 0 && source.lastIndexOf("\\[") <= source.lastIndexOf("\\]")
        && !math.match(environmentAround(source, cursor.position()).name).hasMatch()) return false;
    const QString before = codeOf(cursor.block().text().left(cursor.positionInBlock()));
    QString open;
    for (int i = 0; i < before.size(); ++i)
    {
        if (before[i] == '\\') ++i;
        else if (QString("([{").contains(before[i])) open += before[i];
        else if (QString(")]}").contains(before[i])) open.chop(1);
    }
    return open.endsWith(next == ']' ? '[' : '(');
}

// \\right), \\] or \\) typed by hand although it was written ahead: the one ahead goes.
void Editor::dropSecondCloser()
{
    auto cursor = textCursor();
    if (!latex() || cursor.hasSelection()) return;
    static const QRegularExpression closer(R"((?<!\\)(?:\\\\)*\K(\\right\s*(?:\\[}|]|[)\]|.>/])|\\[\])])$)"),
        ahead(R"(^\s*(\\right\s*(?:\\[}|]|[)\]|.>/])|\\[\])]))");
    const auto typed = closer.match(cursor.block().text().left(cursor.positionInBlock()));
    if (!typed.hasMatch() || rawText(cursor.block())) return;
    const QString source = maskedSource(toPlainText());
    const auto next = ahead.match(source.mid(cursor.position(), 200));
    const QString mark = typed.captured(1);
    const bool right = mark.startsWith("\\right");
    if (!next.hasMatch() || (right ? !next.captured(1).startsWith("\\right") : next.captured(1) != mark)) return;
    static const QRegularExpression lefts(R"(\\left(?![A-Za-z]))"), rights(R"(\\right(?![A-Za-z]))"),
        display(R"((?<!\\)(?:\\\\)*\\\[)"), displayEnd(R"((?<!\\)(?:\\\\)*\\\])"), inlined(R"((?<!\\)(?:\\\\)*\\\()"), inlineEnd(R"((?<!\\)(?:\\\\)*\\\))");
    const auto &open = right ? lefts : mark == "\\]" ? display : inlined, &close = right ? rights : mark == "\\]" ? displayEnd : inlineEnd;
    if (source.count(close) <= source.count(open)) return;
    const auto line = cursor.block(), below = document()->findBlock(cursor.position() + int(next.capturedLength()));
    const bool alone = below != line && line.text().trimmed() == mark;
    const QString indent = indentOf(below.text());
    asOneEdit([&](QTextCursor &edit)
    {
        edit.setPosition(edit.position() + int(next.capturedLength()), QTextCursor::KeepAnchor);
        edit.removeSelectedText();
        if (alone) edit = indented(line, indent);
        setTextCursor(edit);
    });
}

// Gives a line the indentation; the result stands at its end.
QTextCursor Editor::indented(const QTextBlock &line, const QString &indent)
{
    QTextCursor edit(line);
    edit.setPosition(line.position() + int(indentOf(line.text()).size()), QTextCursor::KeepAnchor);
    if (edit.selectedText() != indent) edit.insertText(indent);
    edit.movePosition(QTextCursor::EndOfBlock);
    return edit;
}

// Enter between an opening and its closing half, or after an environment that has no \end yet.
bool Editor::enterBlock()
{
    auto cursor = textCursor();
    if (cursor.hasSelection() || !latex() || rawText(cursor.block())) return false;
    const QString line = cursor.block().text(), before = line.left(cursor.positionInBlock()), after = line.mid(cursor.positionInBlock());
    if (codeOf(before).size() < before.size()) return false;
    if ((before.endsWith('{') && after.startsWith('}') && !escaped(document(), cursor.position() - 1))
        || (before.endsWith("\\[") && !before.endsWith("\\\\[") && after.startsWith("\\]")))
    {
        insertTemplate("\n" + indentUnit(cursor.block()) + "\u2022\n");
        clearPlaceholders();
        return true;
    }
    static const QRegularExpression begin(R"(\\begin\{([^{}]+)\}(?:\s*(?:\[[^\[\]]*\]|\{(?:[^{}]|\{(?:[^{}]|\{[^{}]*\})*\})*\}|<[^<>]*>|\([^()]*\)))*\s*$)");
    const auto match = begin.match(before);
    if (!match.hasMatch() || !codeOf(after).trimmed().isEmpty()) return false;
    const QString name = match.captured(1), source = maskedSource(toPlainText());
    if (source.count("\\begin{" + name + "}") <= source.count("\\end{" + name + "}")) return false;
    cursor.movePosition(QTextCursor::EndOfBlock); // behind a comment
    setTextCursor(cursor);
    insertTemplate("\n" + environmentBody(name).replace("    ", indentUnit(cursor.block())) + "\n\\end{" + name + "}");
    endSnippetInside();
    return true;
}

QString Editor::environmentBody(const QString &name)
{
    if (anyList.match(name).hasMatch()) return "    " + itemMark(name) + (labelled(name) ? "[\u2022] \u2022" : " \u2022");
    if (name == "document") return "\u2022";
    return "    \u2022";
}

// What accepting an environment in the completion list writes between \begin and \end.
QString Editor::environmentSkeleton(const QString &name)
{
    if (name == "figure" || name == "figure*") return figure("\u2022");
    if (name == "table" || name == "table*")
        return "    \\centering\n    \\caption{\u2022}\n    \\label{tab:\u2022}\n    \\begin{tabular}{\u2022}\n        \u2022\n    \\end{tabular}";
    return environmentBody(name);
}

QString Editor::figure(const QString &path)
{
    return "    \\centering\n    \\includegraphics[width=0.8\\linewidth]{" + path + "}\n    \\caption{\u2022}\n    \\label{fig:\u2022}";
}

// Moving the cursor inside an edit block, or by undo, scrolls to the top, because the new lines have no layout yet.
void Editor::keepView(int top)
{
    verticalScrollBar()->setValue(top);
    ensureCursorVisible();
}

void Editor::clearPlaceholders()
{
    m_placeholders.clear();
    m_placeholder = -1;
}

// Tab at the last mark of the snippet just written stays with the text there instead of leaving for the snippet's end.
void Editor::endSnippetInside()
{
    if (!m_placeholders.isEmpty()) m_placeholders.removeLast();
    if (m_placeholder + 1 >= m_placeholders.size()) clearPlaceholders();
}

void Editor::asOneEdit(const std::function<void(QTextCursor &)> &edit)
{
    const int top = verticalScrollBar()->value();
    auto cursor = textCursor();
    cursor.beginEditBlock();
    edit(cursor);
    cursor.endEditBlock();
    keepView(top);
}

// Shift+Enter in a table: ends this row and starts one with as many cells.
bool Editor::nextRow()
{
    auto now = textCursor();
    if (!latex() || rawText(now.block()) || document()->findBlock(now.selectionStart()) != document()->findBlock(now.selectionEnd())) return false;
    const QString source = maskedSource(toPlainText());
    const auto around = environmentAround(source, now.selectionStart());
    if (!rowEnvironment.match(around.name).hasMatch()) return false;
    const bool table = textTable.match(around.name).hasMatch();
    const Grid grid = gridOf(source, around);
    const int at = now.selectionEnd();
    int current = -1;
    for (int i = 0; i < grid.cells.size() && grid.cells[i].rawFrom <= at; ++i) current = i;
    while (current >= 0 && current + 1 < grid.cells.size() && grid.cells[current + 1].row == grid.cells[current].row) ++current;
    const auto begin = document()->findBlock(around.begin);
    const auto cursorBlock = document()->findBlock(at);
    QString indent = indentOf(begin.text()) + indentUnit(begin);
    for (const auto &cell : grid.cells)
        if (const auto line = document()->findBlock(cell.from); cell.from < cell.to && line != begin) { indent = indentOf(line.text()); break; }
    int count = 1;
    if (current >= 0)
        for (const auto &cell : grid.cells) count += cell.row == grid.cells[current].row && cell.rawTo != grid.cells[current].rawTo;
    if (table || count < 2) count = std::max(count, grid.columns);
    if (!cellEnvironment.match(around.name).hasMatch()) count = 1;
    const QString row = QStringList(count, QString()).join(" & ") + (table ? " \\\\" : "");
    asOneEdit([&](QTextCursor &edit)
    {
        QTextCursor line(cursorBlock);
        if (current >= 0)
        {
            const auto &last = grid.cells[current];
            const bool ended = source.mid(last.rawTo, 2) == "\\\\", blank = last.from == last.to && (current == 0 || grid.cells[current - 1].row != last.row);
            if (document()->findBlock(last.rawTo).blockNumber() > line.blockNumber() && ended) line.setPosition(last.rawTo);
            else if (!blank && document()->findBlock(last.to).blockNumber() > line.blockNumber()) line.setPosition(last.to);
            if (!ended && !blank)
            {
                edit.setPosition(last.to);
                edit.insertText(edit.block().text().left(edit.positionInBlock()).endsWith(' ') ? "\\\\" : " \\\\");
            }
        }
        const auto block = line.block();
        if (block != begin && block.text().trimmed().isEmpty())
        {
            edit.setPosition(block.position());
            edit.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            edit.insertText(indent + row);
        }
        else
        {
            edit.setPosition(block.position() + block.length() - 1);
            edit.insertText("\n" + indent + row);
        }
        edit.setPosition(edit.block().position() + int(indent.size()));
        setTextCursor(edit);
    });
    clearPlaceholders();
    m_completion->popup()->hide();
    return true;
}

// Enter before the double backslash of a row goes on below the row; the backslashes are no use on a line of their own.
bool Editor::breakAfterRow()
{
    const auto cursor = textCursor();
    static const QRegularExpression rest(R"(^\s*\\\\\*?(?:\[[^\]]*\])?\s*$)");
    const QString line = cursor.block().text();
    if (cursor.hasSelection() || !latex() || rawText(cursor.block()) || line.left(cursor.positionInBlock()).trimmed().isEmpty()
        || !rest.match(codeOf(line.mid(cursor.positionInBlock()))).hasMatch()
        || !rowEnvironment.match(environmentAround(maskedSource(toPlainText()), cursor.position()).name).hasMatch()) return false;
    asOneEdit([&](QTextCursor &edit)
    {
        edit.movePosition(QTextCursor::EndOfBlock);
        edit.insertText("\n" + indentOf(line));
        setTextCursor(edit);
    });
    clearPlaceholders();
    return true;
}

// The item the cursor is in, with the lines that belong to it and the list around it. With several items selected
// first and last span them all.
struct Editor::Item
{
    QTextBlock begin, first, last, end; // begin and end are the lines of the list itself; end may be missing
    QString list, unit; // its name, and one step of indentation
    bool before = false, after = false; // other items stand there
    bool whole = false; // \begin and \end start their lines and belong together, so the lines can be rewritten
};

// One step of indentation as the lines above have it.
QString Editor::indentUnit(const QTextBlock &from) const
{
    int looked = 0;
    for (auto block = from; block.isValid() && looked < 300; block = block.previous(), ++looked)
    {
        const QString indent = indentOf(block.text()), outer = block.previous().isValid() ? indentOf(block.previous().text()) : QString();
        if (indent.startsWith('\t')) return "\t";
        if (block.previous().text().trimmed().startsWith("\\begin{") && !block.text().trimmed().isEmpty() && indent.size() > outer.size() && indent.startsWith(outer))
            return indent.mid(outer.size());
    }
    return QString(4, ' ');
}

bool Editor::itemAt(int position, Item &item) const
{
    const auto block = document()->findBlock(position);
    if (!latex() || rawText(block)) return false;
    const QString source = maskedSource(toPlainText());
    const auto code = [&source](const QTextBlock &line) { return source.mid(line.position(), line.length() - 1); };
    // The whole line of an \item belongs to it, also what stands before the command.
    if (const auto mark = itemLine.match(code(block)); mark.hasMatch()) position = std::max(position, block.position() + int(mark.capturedEnd()));
    const auto around = environmentAround(source, position);
    if (!anyList.match(around.name).hasMatch()) return false;
    item = Item();
    item.list = around.name;
    item.begin = document()->findBlock(around.begin);
    if (around.end >= 0) item.end = document()->findBlock(around.end);
    static const QRegularExpression begins(R"(\\begin\s*\{)"), ends(R"(\\end\s*\{)"), inlineItem(R"(\\(item|task)(?![A-Za-z]))");
    int depth = 0;
    QTextBlock firstOfList;
    for (auto line = item.begin; line.isValid() && line != item.end; line = line.next())
    {
        QString text = code(line);
        const bool top = line == item.begin;
        if (!top && depth + int(text.count(begins)) < int(text.count(ends))) break; // the end of what is around an unfinished list
        if (top) text = text.mid(around.begin + int(around.name.size()) + 1 - line.position());
        if (depth == 0 && (top ? inlineItem : itemLine).match(text).hasMatch())
        {
            if (!firstOfList.isValid()) firstOfList = line;
            if (line.blockNumber() > block.blockNumber()) { item.after = true; break; }
            item.before = item.first.isValid();
            item.first = item.last = line;
        }
        else if (item.first.isValid() && !line.text().trimmed().isEmpty() && !text.trimmed().isEmpty()) item.last = line;
        depth += int(text.count(begins)) - int(text.count(ends));
    }
    const QString outer = indentOf(item.begin.text()), inner = firstOfList.isValid() && firstOfList != item.begin ? indentOf(firstOfList.text()) : outer;
    item.unit = inner.size() > outer.size() && inner.startsWith(outer) ? inner.mid(outer.size()) : indentUnit(item.begin);
    const QString open = "\\begin{" + item.list + "}", close = "\\end{" + item.list + "}";
    item.whole = item.end.isValid() && code(item.begin).trimmed().startsWith("\\begin") && code(item.end).trimmed().startsWith("\\end")
        && item.first != item.begin && source.count(open) <= source.count(close);
    return item.first.isValid();
}

// The item of the cursor, or all items the selection touches when they stand in one list.
bool Editor::selectedItems(Item &item) const
{
    const auto cursor = textCursor();
    int end = cursor.selectionEnd();
    if (end > cursor.selectionStart() && document()->findBlock(end).position() == end) --end;
    Item last;
    if (!itemAt(cursor.selectionStart(), item) || document()->findBlock(cursor.selectionStart()) == item.end) return false;
    if (!cursor.hasSelection()) return true;
    if (!itemAt(end, last) || last.begin != item.begin || document()->findBlock(end) == item.end) return false;
    item.last = last.last;
    item.after = last.after;
    return true;
}

// Replaces whole lines in one undo step. The item keeps its text and the cursor its place in it; head and tail come around it.
void Editor::rewriteItem(const Item &item, const QTextBlock &from, const QTextBlock &to, const QStringList &head, const QString &indent, const QStringList &tail, const QString &list)
{
    const QString old = indentOf(item.first.text());
    const auto cursor = textCursor();
    const int firstLine = item.first.blockNumber();
    QStringList lines;
    for (auto line = item.first; line.isValid(); line = line.next())
    {
        QString text = line.text();
        text = text.trimmed().isEmpty() ? QString() : indent + (text.startsWith(old) ? text.mid(old.size()) : text.trimmed());
        if (list != item.list && line == item.first)
        {
            // \task becomes \item, and an empty label would hide the bullet of the other list.
            static const QRegularExpression mark(R"(\\(item|task)(?![A-Za-z]))"), noLabel(R"((\\item)\s*\[\s*\]\s*)");
            text.replace(text.indexOf(mark), 5, itemMark(list));
            if (!labelled(list)) text.replace(noLabel, "\\1 ");
        }
        lines << text;
        if (line == item.last) break;
    }
    const int start = from.blockNumber(), at = start + int(head.size());
    const auto place = [&](int position)
    {
        const auto block = document()->findBlock(position);
        const int line = std::clamp(block.blockNumber() - firstLine, 0, int(lines.size()) - 1);
        const int column = position - block.position() - (block.text().startsWith(old) ? int(old.size()) : int(indentOf(block.text()).size()));
        return std::pair{at + line, block.blockNumber() - firstLine > line ? int(lines[line].size()) : std::min(int(lines[line].size()), int(indent.size()) + std::max(0, column))};
    };
    const auto anchor = place(cursor.anchor()), position = place(cursor.position());
    asOneEdit([&](QTextCursor &edit)
    {
        edit.setPosition(from.position());
        edit.setPosition(to.position() + to.length() - 1, QTextCursor::KeepAnchor);
        edit.insertText((head + lines + tail).join('\n'));
        edit.setPosition(document()->findBlockByNumber(anchor.first).position() + anchor.second);
        edit.setPosition(document()->findBlockByNumber(position.first).position() + position.second, QTextCursor::KeepAnchor);
        setTextCursor(edit);
    });
    clearPlaceholders();
}

static QStringList linesBetween(QTextBlock from, const QTextBlock &stop)
{
    QStringList texts;
    for (; from.isValid() && from != stop; from = from.next()) texts << from.text();
    return texts;
}

// Tab in an item: it moves into a list under the item above, joining the one that ends there.
bool Editor::nestItem()
{
    Item item;
    if (!selectedItems(item) || !item.before || item.first == item.begin || item.list == "tasks" || item.list.endsWith('*')) return false;
    auto above = item.first.previous();
    while (above.isValid() && above != item.begin && above.text().trimmed().isEmpty()) above = above.previous();
    const QString close = "\\end{" + item.list + "}";
    if (codeOf(above.text()).trimmed() == close)
    {
        static const QRegularExpression begins(R"(\\begin\s*\{)"), ends(R"(\\end\s*\{)");
        QString indent = indentOf(above.text()) + item.unit;
        int depth = 1;
        for (auto line = above.previous(); line.isValid() && line != item.begin; line = line.previous())
        {
            const QString code = codeOf(line.text());
            if (depth == 1 && itemLine.match(code).hasMatch()) { indent = indentOf(code); break; }
            depth += int(code.count(ends)) - int(code.count(begins));
            if (depth <= 0) break;
        }
        rewriteItem(item, above, item.last, {}, indent, {above.text()}, item.list);
        return true;
    }
    const QString indent = indentOf(item.first.text());
    rewriteItem(item, item.first, item.last, {indent + "\\begin{" + item.list + "}"}, indent + item.unit, {indent + close}, item.list);
    return true;
}

// Shift+Tab in an item of an inner list: it follows the outer item; the items after it stay under it.
bool Editor::unnestItem()
{
    Item item;
    if (!selectedItems(item) || !item.whole) return false;
    const auto outer = environmentAround(maskedSource(toPlainText()), item.begin.position());
    if (!anyList.match(outer.name).hasMatch() || outer.end < 0) return false;
    Item parent;
    const QString indent = itemAt(item.begin.position(), parent) && parent.first != parent.begin ? indentOf(parent.first.text()) : indentOf(item.begin.text());
    const QString close = "\\end{" + item.list + "}";
    // Comments and settings between \begin and the first item are kept.
    QTextBlock firstItem = item.begin.next();
    while (firstItem != item.first && !itemLine.match(codeOf(firstItem.text())).hasMatch()) firstItem = firstItem.next();
    QStringList settings = linesBetween(item.begin.next(), firstItem), head, tail;
    settings.removeIf([](const QString &line) { return line.trimmed().isEmpty(); });
    const QString rest = item.end.text().trimmed().mid(close.size()).trimmed(); // what follows \end on its line
    if (item.before) head = linesBetween(item.begin, item.first) << indentOf(item.begin.text()) + close + (item.after || rest.isEmpty() ? QString() : ' ' + rest);
    else if (!item.after) head = settings;
    if (item.after)
    {
        QStringList below = linesBetween(item.last.next(), item.end);
        while (!below.isEmpty() && below.first().trimmed().isEmpty()) below.removeFirst();
        const QString from = indentOf(item.first.text()), to = indent + item.unit;
        for (auto *lines : {&below, &settings}) for (auto &line : *lines) if (line.startsWith(from)) line = to + line.mid(from.size());
        if (codeOf(item.last.text()).trimmed() == close && item.last != item.first)
        {
            // The item has a list of its own: one list, so that the numbers go on.
            item.last = item.last.previous();
            tail = (item.before ? QStringList() : settings) + below << indent + close;
        }
        else tail = QStringList{indent + item.begin.text().trimmed()} + (item.before ? QStringList() : settings) + below << indent + close;
        if (!rest.isEmpty()) tail.last() += ' ' + rest;
    }
    else if (!item.before && !rest.isEmpty()) tail << indent + rest;
    rewriteItem(item, item.begin, item.end, head, indent, tail, outer.name);
    return true;
}

// Enter on an item without text: one list out, past the end of the outermost list, or no longer an item between others.
bool Editor::leaveList(const Item &item)
{
    if (item.whole && unnestItem()) return true;
    const bool plain = codeOf(item.begin.text()).trimmed().startsWith("\\begin") && item.first != item.begin;
    const QString outer = indentOf(item.begin.text());
    const auto replace = [this](const QTextBlock &from, const QTextBlock &to, const QString &text)
    {
        asOneEdit([&](QTextCursor &edit)
        {
            edit.setPosition(from.position());
            edit.setPosition(to.position() + to.length() - 1, QTextCursor::KeepAnchor);
            edit.insertText(text);
            setTextCursor(edit);
        });
        clearPlaceholders();
    };
    if (item.after || !plain || (item.end.isValid() && !item.whole)) { replace(item.first, item.first, indentOf(item.first.text())); return true; }
    if (!item.end.isValid()) { replace(item.first, item.first, outer + "\\end{" + item.list + "}\n" + outer); return true; }
    QStringList kept = linesBetween(item.first.next(), item.end);
    kept.removeIf([](const QString &line) { return line.trimmed().isEmpty(); });
    if (!item.before && kept.isEmpty() && item.begin.next() == item.first) { replace(item.begin, item.end, outer); return true; }
    replace(item.first, item.end, (kept << item.end.text() << outer).join('\n'));
    return true;
}

// Enter in a list always means the next item; Shift+Enter breaks the line within one.
bool Editor::nextItem()
{
    const auto cursor = textCursor();
    const auto block = cursor.block();
    if (cursor.hasSelection() || !latex() || rawText(block)) return false;
    const QString line = block.text(), before = line.left(cursor.positionInBlock()), after = line.mid(cursor.positionInBlock());
    if (codeOf(before).size() < before.size() && !after.trimmed().isEmpty()) return false; // the rest of a comment is no item
    Item item;
    const bool found = itemAt(cursor.position(), item);
    if (item.list.isEmpty()) return false;
    const QString mark = itemMark(item.list) + (labelled(item.list) ? "[\u2022] " : " ");
    const auto insert = [&](int from, int to, const QString &lead, const QString &trail = QString())
    {
        asOneEdit([&](QTextCursor &edit)
        {
            edit.setPosition(from);
            edit.setPosition(to, QTextCursor::KeepAnchor);
            edit.insertText(lead + trail);
            edit.setPosition(from + int(lead.size()));
            setTextCursor(edit);
            clearPlaceholders();
            insertTemplate(mark + (labelled(item.list) ? "\u2022" : ""));
            endSnippetInside();
        });
        m_completion->popup()->hide();
        return true;
    };
    if (!found)
    {
        // Right behind \begin{itemize} of a list that has items or an end already.
        static const QRegularExpression begin(R"(\\begin\s*\{[^{}]+\}(?:\s*\[[^\]]*\]|\([^)]*\))*\s*$)");
        if (block != item.begin || !item.end.isValid() || !codeOf(after).trimmed().isEmpty() || !begin.match(before).hasMatch()) return false;
        return insert(block.position() + block.length() - 1, block.position() + block.length() - 1, "\n" + indentOf(line) + item.unit);
    }
    const QString indent = item.first == item.begin ? indentOf(item.begin.text()) + item.unit : indentOf(item.first.text());
    if (block == item.end) return before.trimmed().isEmpty() && insert(block.position(), block.position(), indent, "\n");
    if (line.trimmed().isEmpty()) return insert(block.position(), block.position() + int(line.size()), indent);
    static const QRegularExpression token(R"(\\(?:item|task)(?![A-Za-z])(?:\s*<[^<>]*>)?)"),
        label(R"(\G\s*\[((?:[^\[\]{}]|\{(?:[^{}]|\{[^{}]*\})*\})*)\])");
    if (block == item.first)
    {
        const auto at = block == item.begin ? token.match(line, line.indexOf("\\begin") + 1) : token.match(line);
        if (block != item.begin && cursor.positionInBlock() <= at.capturedStart()) // a new item above this one
        {
            const int start = block.position() + int(at.capturedStart());
            asOneEdit([&](QTextCursor &edit) { edit.setPosition(start); edit.insertText(itemMark(item.list) + (labelled(item.list) ? "[] " : " ") + "\n" + indent); setTextCursor(edit); });
            clearPlaceholders();
            return true;
        }
        if (cursor.positionInBlock() < at.capturedEnd()) return false;
        const auto name = label.match(line, at.capturedEnd());
        const int text = int(name.hasMatch() ? name.capturedEnd() : at.capturedEnd());
        const bool blank = codeOf(line).mid(text).trimmed().isEmpty() && name.captured(1).trimmed().isEmpty();
        if (blank && item.last == item.first && block != item.begin) return leaveList(item);
        if (name.hasMatch() && cursor.positionInBlock() < text) // from the label to its text
        {
            auto next = cursor;
            next.setPosition(block.position() + text);
            if (line.mid(text, 1) == " ") next.movePosition(QTextCursor::NextCharacter);
            else next.insertText(" ");
            setTextCursor(next);
            clearPlaceholders();
            return true;
        }
    }
    // Not inside an argument or a formula: \textbf{a|b} would be torn apart.
    const QString code = maskedSource(toPlainText()).mid(item.first.position(), cursor.position() - item.first.position());
    int depth = 0;
    for (int i = 0; i < code.size(); ++i)
        if (code[i] == '\\') ++i;
        else if (code[i] == '{') ++depth;
        else if (code[i] == '}') --depth;
    if (depth > 0 || mathAtCursor() || !mathAt(cursor.position()).isEmpty()) return false;
    int cut = int(before.size());
    while (cut > 0 && before[cut - 1].isSpace()) --cut;
    if (block == item.first && cut < before.size() && token.match(before).capturedEnd() == cut) ++cut; // the space behind \\item
    return insert(block.position() + cut, cursor.position() + int(indentOf(after).size()), (cut > 0 ? "\n" : "") + indent);
}

// Enter in a Typst list: the next item, or out of the list when the item is empty.
bool Editor::nextTypstItem()
{
    auto cursor = textCursor();
    const auto block = cursor.block();
    static const QRegularExpression typstItem(R"(^(\s*)([-+]|(\d+)\.)\s+(?<text>.*)$)"),
        markdownItem(R"(^((?:\s*>)*\s*)([-+*]|(\d+)[.)])\s+(?<task>\[[ xX]\](?:\s+|$))?(?<text>.*)$)");
    const auto &item = markdown() ? markdownItem : typstItem;
    if (latex() || cursor.hasSelection() || (markdown() ? rawAt(cursor.position()) : typstAt(block, cursor.positionInBlock()) != 0)) return false;
    auto first = block; // the item may go on over indented lines
    while (!item.match(first.text()).hasMatch() && first.text().startsWith(' ') && !first.text().trimmed().isEmpty() && first.previous().isValid()) first = first.previous();
    const auto m = item.match(first.text());
    if (!m.hasMatch() || (first == block && cursor.positionInBlock() < m.capturedStart("text"))) return false;
    asOneEdit([&](QTextCursor &edit)
    {
        if (first == block && m.captured("text").trimmed().isEmpty())
        {
            QString outer;
            for (auto above = block.previous(); above.isValid() && !above.text().trimmed().isEmpty(); above = above.previous())
                if (const auto up = item.match(above.text()); up.hasMatch() && up.capturedLength(1) < m.capturedLength(1)) { outer = up.captured(1) + (up.hasCaptured(3) ? QString::number(up.captured(3).toInt() + markdown()) + up.captured(2).back() : up.captured(2)) + ' '; break; }
            edit.setPosition(block.position());
            edit.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            edit.insertText(outer);
        }
        else edit.insertText('\n' + m.captured(1) + (m.hasCaptured(3) ? QString::number(m.captured(3).toInt() + !(markdown() && sameNumbers(first))) + m.captured(2).back() : m.captured(2)) + (m.hasCaptured("task") ? " [ ] " : " "));
        if (markdown()) renumberLists(edit.block());
        setTextCursor(edit);
    });
    return true;
}

bool Editor::inItem() const
{
    Item item;
    return selectedItems(item);
}

// Backspace between \[ and \], \( and \), \left( and \right): both halves go.
bool Editor::dropEmptyPair()
{
    auto cursor = textCursor();
    if (cursor.hasSelection() || !latex() || rawText(cursor.block())) return false;
    static const QRegularExpression open(R"((?<!\\)(?:\\\\)*\K(\\left\s*(?:\\\{|[(\[|.<])|\\[(\[]|\$\$)$)"), close(R"(^(?:\\right\s*(?:\\\}|[)\]|.>])|\\[)\]]|\$\$))");
    const QString line = cursor.block().text();
    const auto a = open.match(line.left(cursor.positionInBlock())), b = close.match(line.mid(cursor.positionInBlock()));
    if (!a.hasMatch() || !b.hasMatch() || a.captured().startsWith("\\left") != b.captured().startsWith("\\right") || (a.captured() == "$$") != (b.captured() == "$$")) return false;
    const int at = cursor.position();
    cursor.setPosition(at - int(a.capturedLength()));
    cursor.setPosition(at + int(b.capturedLength()), QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
    setTextCursor(cursor);
    clearPlaceholders();
    return true;
}

// Backspace right behind an \item without text takes the item away.
bool Editor::dropEmptyItem()
{
    const auto cursor = textCursor();
    const auto block = cursor.block();
    static const QRegularExpression empty(R"(^\s*\\(?:item\s*(?:\[\s*\])?|task)\s*$)");
    Item item;
    if (cursor.hasSelection() || !empty.match(block.text()).hasMatch() || block.text().mid(cursor.positionInBlock()).contains('\\')
        || !block.text().left(cursor.positionInBlock()).contains(QRegularExpression(R"(\\(?:item|task)[\s\[])")) || !itemAt(cursor.position(), item) || !block.previous().isValid()) return false;
    asOneEdit([&](QTextCursor &edit)
    {
        edit.setPosition(block.position() - 1);
        edit.setPosition(block.position() + block.length() - 1, QTextCursor::KeepAnchor);
        edit.removeSelectedText();
        setTextCursor(edit);
    });
    clearPlaceholders();
    return true;
}

// \end{…} typed by hand although Enter had already written it below: the one below goes.
void Editor::dropSecondEnd()
{
    static const QRegularExpression end(R"(^\s*\\end\{([^{}]+)\}\s*$)");
    auto cursor = textCursor();
    const auto match = end.match(cursor.block().text());
    auto below = cursor.block().next();
    while (below.isValid() && below.text().trimmed().isEmpty()) below = below.next();
    if (!latex() || !match.hasMatch() || !below.isValid() || below.text().trimmed() != match.captured().trimmed() || rawText(cursor.block())) return;
    const QString source = maskedSource(toPlainText()), name = match.captured(1) + '}';
    if (source.count("\\begin{" + name) >= source.count("\\end{" + name)) return;
    const QString indent = indentOf(below.text());
    asOneEdit([&](QTextCursor &edit)
    {
        const auto line = edit.block();
        edit.movePosition(QTextCursor::EndOfBlock);
        edit.setPosition(below.position() + below.length() - 1, QTextCursor::KeepAnchor);
        edit.removeSelectedText();
        setTextCursor(indented(line, indent));
    });
}

// Tab and Shift+Tab between the cells of a table, also over rules and lines; behind the last one comes a new cell or row.
bool Editor::jumpCell(int step)
{
    auto cursor = textCursor();
    const auto block = cursor.block();
    if (!latex() || rawText(block) || document()->findBlock(cursor.selectionStart()) != document()->findBlock(cursor.selectionEnd())) return false;
    const QString source = maskedSource(toPlainText());
    const int at = cursor.selectionStart();
    const auto around = environmentAround(source, at);
    if (!cellEnvironment.match(around.name).hasMatch()) return false;
    const Grid grid = gridOf(source, around);
    const bool table = textTable.match(around.name).hasMatch(), matrix = around.name.contains("matrix");
    int columns = grid.columns;
    if (around.name.contains("cases") || !(table || matrix)) columns = std::max(columns, 2);
    if (at < grid.bodyFrom || grid.cells.isEmpty() || (around.end >= 0 && at > grid.bodyTo)) return false;
    int now = -1;
    for (int i = 0; i < grid.cells.size() && grid.cells[i].rawFrom <= at; ++i) now = i;
    if (now >= 0)
    {
        const auto &cell = grid.cells[now];
        // Before the text of a row Tab indents and Shift+Tab takes the indent back.
        const bool firstOfRow = now == 0 || grid.cells[now - 1].row != cell.row;
        if (firstOfRow && cell.from < cell.to && at < cell.from && document()->findBlock(cell.from) == block) return false;
        const bool lastOfRow = now + 1 == grid.cells.size() || grid.cells[now + 1].row != cell.row, behind = at > cell.rawTo;
        if (step > 0 && lastOfRow && !behind)
        {
            int size = 1;
            bool spanning = false;
            for (const auto &other : grid.cells)
                if (other.row == cell.row) { size += other.rawTo != cell.rawTo; spanning |= source.mid(other.from, other.to - other.from).contains("\\multicolumn"); }
            const bool open = matrix && grid.rows == 1;
            if (!spanning && (open || size < columns))
            {
                if (!table && !open && cell.from == cell.to) return false;
                asOneEdit([&](QTextCursor &edit)
                {
                    edit.setPosition(cell.to);
                    edit.insertText(cell.to > 0 && source[cell.to - 1] == ' ' && cell.from < cell.to ? "& " : " & ");
                    setTextCursor(edit);
                });
                clearPlaceholders();
                return true;
            }
        }
        if (step < 0 && behind) ++now;
    }
    const int next = now + step;
    if (next >= grid.cells.size())
    {
        if (!table && grid.columns < 2) return false;
        return nextRow();
    }
    if (next >= 0)
    {
        cursor.setPosition(grid.cells[next].from);
        cursor.setPosition(grid.cells[next].to, QTextCursor::KeepAnchor);
        setTextCursor(cursor);
    }
    return true;
}

bool Editor::alignColumns()
{
    if (markdown()) return editTable(TableStep::Format);
    const QString source = maskedSource(toPlainText());
    const auto around = environmentAround(source, textCursor().position());
    if (!latex() || !cellEnvironment.match(around.name).hasMatch()) return false;
    struct Line { QTextBlock block; Row row; };
    QList<Line> lines;
    QList<int> widths;
    QString indent;
    const Grid grid = gridOf(source, around);
    static const QRegularExpression begins(R"(\\begin\s*\{)"), ends(R"(\\end\s*\{)");
    int depth = 0;
    const auto last = document()->findBlock(grid.bodyTo);
    for (auto block = document()->findBlock(around.begin).next(); block.isValid() && (block.blockNumber() < last.blockNumber() || (around.end < 0 && block == last)); block = block.next())
    {
        const QString text = block.text(), code = codeOf(text);
        const int opened = int(code.count(begins)), closed = int(code.count(ends)), outside = depth;
        depth += opened - closed;
        const Row row = rowOf(text);
        // Spanning cells, lines that hold more than one row and other environments stay as they are.
        if (outside > 0 || opened || closed || row.cells.size() < 2 || code.contains("\\multicolumn") || rowOf(text.mid(row.end + 2)).cells.size() > 1) continue;
        if (lines.isEmpty() || (!indent.contains('\t') && indentOf(text).size() > indent.size())) indent = indentOf(text);
        lines << Line{block, row};
        for (int i = 0; i < row.cells.size(); ++i)
        {
            if (i == widths.size()) widths << 0;
            widths[i] = std::max(widths[i], widthOf(text.mid(row.cells[i].first, row.cells[i].second - row.cells[i].first)));
        }
    }
    if (lines.isEmpty()) return false;
    auto edit = textCursor(); // undo returns to where it stands now
    edit.beginEditBlock();
    for (const auto &[block, row] : lines)
    {
        const QString text = block.text();
        QString line = indent;
        for (int i = 0; i < row.cells.size(); ++i)
        {
            const QString cell = text.mid(row.cells[i].first, row.cells[i].second - row.cells[i].first);
            if (i > 0) line += cell.startsWith('=') && text[row.cells[i].first - 1] == '&' ? " &" : " & "; // a &= b
            line += cell;
            if (i + 1 < row.cells.size() || row.ended) line += QString(std::max(0, widths[i] - widthOf(cell)), ' ');
        }
        const QString rest = text.mid(row.end);
        if (!rest.isEmpty()) line += ' ' + rest;
        if (line == text) continue;
        edit.setPosition(block.position());
        edit.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        edit.insertText(line);
    }
    edit.endEditBlock();
    return true;
}

bool Editor::projectLoads(const QString &package) const
{
    const QRegularExpression loads(R"(\\(?:usepackage|RequirePackage)\s*(?:\[[^\]]*\])?\s*\{[^{}]*\b)" + QRegularExpression::escape(package) + R"(\b)");
    for (const auto &source : projectSources())
        if (loads.match(maskedSource(source.text)).hasMatch()) return true;
    return false;
}

void Editor::insertTable(int rows, int columns, bool caption)
{
    auto cursor = textCursor();
    cursor.clearSelection();
    setTextCursor(cursor);
    if (typst())
    {
        const QString cells = "  " + QStringList(columns, "[]").join(", ") + ",\n";
        const QString table = "table(\n  columns: " + QString::number(columns) + ",\n" + QString(cells).replace(0, 4, "  [\u2022]") + cells.repeated(rows - 1) + ')';
        insertTemplate(caption ? "#figure(\n  caption: [\u2022],\n  " + QString(table).replace('\n', "\n  ") + ",\n)" : '#' + table);
        return;
    }
    if (markdown())
    {
        const auto line = [columns](const QString &cell) { return '|' + QString(' ' + cell + " |").repeated(columns); };
        insertTemplate(line("   ").replace(0, 5, "| \u2022 ") + '\n' + line("---") + ('\n' + line("   ")).repeated(rows - 1));
        endSnippetInside();
        return;
    }
    const bool books = projectLoads("booktabs");
    // Tab goes from the first cell to the next as in any table.
    const QString row = "    " + QStringList(columns, QString()).join(" & ") + " \\\\\n";
    QString text = "\\begin{tabular}{" + QString(columns, 'l') + "}\n" + (books ? "    \\toprule\n" : "    \\hline\n") + QString(row).insert(4, "\u2022")
        + (books ? "    \\midrule\n" : "    \\hline\n") + row.repeated(rows - 1) + (books ? "    \\bottomrule\n" : "    \\hline\n") + "\\end{tabular}";
    if (caption)
        text = "\\begin{table}[ht]\n    \\centering\n    \\caption{\u2022}\n    \\label{tab:\u2022}\n    " + text.replace('\n', "\n    ") + "\n\\end{table}";
    insertTemplate(text);
    endSnippetInside();
}

// Cells copied from a spreadsheet (tabs) or a CSV file; "…" may hold separators and line breaks. Prose has no cells.
QList<QStringList> Editor::cellsOf(const QString &text)
{
    const QString firstLine = text.section('\n', 0, 0);
    const QChar separator = text.contains('\t') ? '\t' : firstLine.contains(';') ? ';' : ',';
    QList<QStringList> rows;
    QStringList row;
    QString cell;
    bool quoted = false;
    // 27" is inches: a quote opens a cell only when one closes it, right before a separator.
    const auto closes = [&](int i)
    {
        for (; i < text.size(); ++i)
        {
            if (text[i] != '"') continue;
            if (i + 1 < text.size() && text[i + 1] == '"') { ++i; continue; }
            return i + 1 == text.size() || text[i + 1] == separator || text[i + 1] == '\n' || text[i + 1] == '\r';
        }
        return false;
    };
    for (int i = 0; i < text.size(); ++i)
    {
        const QChar c = text[i];
        if (quoted && c == '"' && i + 1 < text.size() && text[i + 1] == '"') { cell += c; ++i; }
        else if (c == '"' && (quoted || (cell.isEmpty() && closes(i + 1)))) quoted = !quoted;
        else if (!quoted && c == separator) { row << cell; cell.clear(); }
        else if (!quoted && c == '\n') { row << cell; rows << row; row.clear(); cell.clear(); }
        else if (c != '\r') cell += c;
    }
    if (!cell.isEmpty() || !row.isEmpty()) { row << cell; rows << row; }
    qsizetype columns = 0;
    for (const auto &r : rows) columns = std::max(columns, r.size());
    if (columns < 2) return {};
    if (separator != '\t')
    {
        // Commas make a table only when every line has as many and none is followed by a space.
        static const QRegularExpression prose(R"([,;][ \t]+[^\s,;"])");
        for (const auto &r : rows) if (r.size() != columns) return {};
        if (rows.size() < 2 || prose.match(QString(text).remove(QRegularExpression(R"("[^"]*")"))).hasMatch()) return {};
    }
    for (auto &r : rows) while (r.size() < columns) r << QString();
    return rows;
}

bool Editor::insertCells(const QList<QStringList> &rows)
{
    if (rows.isEmpty()) return false;
    const bool books = projectLoads("booktabs");
    static const QRegularExpression number(R"(^\s*[-+−]?[\d.,\s]*\d(?:[eE][-+−]?\d+)?\s*%?\s*$)");
    QString spec;
    QList<int> widths;
    for (int column = 0; column < rows[0].size(); ++column)
    {
        bool numbers = rows.size() > 1, any = false;
        int width = 0;
        for (int i = 0; i < rows.size(); ++i)
        {
            if (i > 0 && !rows[i][column].trimmed().isEmpty() && !number.match(rows[i][column]).hasMatch()) numbers = false;
            any |= i > 0 && !rows[i][column].trimmed().isEmpty();
            width = std::max(width, widthOf(escapedCell(rows[i][column])));
        }
        spec += numbers && any ? 'r' : 'l';
        widths << width;
    }
    const auto line = [&](const QStringList &row)
    {
        QStringList cells;
        for (int column = 0; column < row.size(); ++column)
        {
            const QString cell = escapedCell(row[column]);
            cells << cell + QString(widths[column] - widthOf(cell), ' ');
        }
        return cells.join(" & ") + " \\\\";
    };
    // In a table already: only the rows, below the one with the cursor.
    const auto here = textCursor().block();
    if (const auto around = environmentAround(maskedSource(toPlainText()), textCursor().selectionStart()); cellEnvironment.match(around.name).hasMatch())
    {
        const QString code = codeOf(here.text());
        const bool blank = here.text().trimmed().isEmpty(), top = document()->findBlock(around.begin) == here;
        const QString indent = top ? indentOf(here.text()) + indentUnit(here) : indentOf(here.text());
        const Row row = rowOf(here.text());
        QStringList lines;
        for (const auto &cells : rows) lines << indent + line(cells);
        // The last row of a matrix or an equation has no \\\\: it would add an empty one.
        if (!textTable.match(around.name).hasMatch() && here.next().text().trimmed().startsWith("\\end")) lines.last().chop(3);
        asOneEdit([&](QTextCursor &edit)
        {
            edit.setPosition(here.position() + (blank ? 0 : row.cells.size() > 1 && !row.ended && !top ? int(code.trimmed().size() + indent.size()) : here.length() - 1));
            if (blank) edit.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            else if (row.cells.size() > 1 && !row.ended && !top) { edit.insertText(" \\\\"); edit.movePosition(QTextCursor::EndOfBlock); }
            edit.insertText((blank ? "" : "\n") + lines.join('\n'));
            setTextCursor(edit);
        });
        clearPlaceholders();
        return true;
    }
    const auto rule = [books](const char *name) { return QString("    \\") + (books ? name : "hline") + "\n"; };
    QString text = "\\begin{tabular}{" + spec + "}\n" + rule("toprule");
    for (int i = 0; i < rows.size(); ++i)
    {
        text += "    " + line(rows[i]) + '\n';
        if (i == 0 && rows.size() > 1) text += rule("midrule");
    }
    auto cursor = textCursor();
    const QString indent = indentOf(document()->findBlock(cursor.selectionStart()).text());
    cursor.beginEditBlock(); // not one undo step with the words typed before it
    cursor.insertText((text + rule("bottomrule") + "\\end{tabular}").replace('\n', '\n' + indent)); // cells may hold U+2022
    cursor.endEditBlock();
    setTextCursor(cursor);
    return true;
}

QStringList Editor::environmentNames()
{
    QStringList names;
    for (const auto &name : builtinEnvironments) names << name.section('{', 0, 0);
    names.removeDuplicates();
    names.sort();
    return names;
}

bool Editor::pasteAsLatex(const QString &text)
{
    if (text.isEmpty() || !latex()) return false;
    if (insertCells(cellsOf(text))) return true;
    auto cursor = textCursor();
    cursor.beginEditBlock();
    cursor.insertText(escapedText(text));
    cursor.endEditBlock();
    setTextCursor(cursor);
    return true;
}

QString Editor::environmentName() const
{
    return !latex() ? QString() : environmentAround(maskedSource(toPlainText()), textCursor().position()).name;
}

bool Editor::renameEnvironment(const QString &name)
{
    const auto around = environmentAround(maskedSource(toPlainText()), textCursor().position());
    if (around.begin < 0) return false;
    auto edit = textCursor(); // undo returns to where it stands now
    edit.beginEditBlock();
    for (int at : {around.end, around.begin}) // from the end, so the first offset stays right
    {
        if (at < 0) continue;
        edit.setPosition(at);
        edit.setPosition(at + int(around.name.size()), QTextCursor::KeepAnchor);
        edit.insertText(name);
    }
    edit.endEditBlock();
    return true;
}

// The selected lines become the body; in a list each of them becomes an item.
void Editor::wrapInEnvironment(const QString &name)
{
    auto cursor = textCursor();
    const auto [first, last] = selectedLines();
    const QString indent = indentOf(first.text());
    const bool list = anyList.match(name).hasMatch();
    QStringList lines{indent + "\\begin{" + name + "}"};
    for (auto block = first; block.isValid(); block = block.next())
    {
        const QString text = block.text(), content = text.trimmed();
        if (content.isEmpty()) lines << QString();
        else if (list && !content.startsWith(itemMark(name))) lines << indent + "    " + itemMark(name) + (labelled(name) ? "[] " : " ") + content;
        else lines << "    " + text;
        if (block == last) break;
    }
    lines << indent + "\\end{" + name + "}";
    cursor.setPosition(first.position());
    cursor.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
    cursor.insertText(lines.join('\n'));
    setTextCursor(cursor);
}

// The lines the selection touches; one that ends at the start of a line leaves that line out.
std::pair<QTextBlock, QTextBlock> Editor::selectedLines() const
{
    const auto cursor = textCursor();
    auto first = document()->findBlock(cursor.selectionStart()), last = document()->findBlock(cursor.selectionEnd());
    if (cursor.hasSelection() && last.position() == cursor.selectionEnd() && last != first) last = last.previous();
    for (auto block = first; block.isValid(); block = block.next())
    {
        if (isFolded(block.blockNumber())) const_cast<Editor *>(this)->toggleFold(block.blockNumber());
        if (block == last) break;
    }
    return {first, last};
}

void Editor::moveLines(int step)
{
    const auto [first, last] = selectedLines();
    const auto other = step < 0 ? first.previous() : last.next();
    if (!other.isValid()) return;
    if (isFolded(other.blockNumber())) toggleFold(other.blockNumber());
    if (!other.isVisible())
        for (auto owner = other; owner.isValid(); owner = owner.previous())
            if (owner.isVisible()) { toggleFold(owner.blockNumber()); break; }
    auto cursor = textCursor();
    const QString text = other.text();
    const int shift = (int(text.size()) + 1) * step, anchor = cursor.anchor() + shift, position = cursor.position() + shift;
    const int firstAt = first.position(), lastEnd = last.position() + last.length() - 1;
    auto edit = textCursor(); // undo returns to where it stands now
    edit.beginEditBlock();
    if (step < 0)
    {
        edit.setPosition(lastEnd);
        edit.insertText('\n' + text);
        edit.setPosition(other.position());
        edit.setPosition(firstAt, QTextCursor::KeepAnchor);
        edit.removeSelectedText();
    }
    else
    {
        edit.setPosition(lastEnd);
        edit.setPosition(lastEnd + 1 + int(text.size()), QTextCursor::KeepAnchor);
        edit.removeSelectedText();
        edit.setPosition(firstAt);
        edit.insertText(text + '\n');
    }
    edit.endEditBlock();
    const int limit = document()->characterCount() - 1; // a selection may end at the start of the next line
    cursor.setPosition(std::min(anchor, limit));
    cursor.setPosition(std::min(position, limit), QTextCursor::KeepAnchor);
    setTextCursor(cursor);
}

void Editor::duplicateLines()
{
    const auto [first, last] = selectedLines();
    const int from = first.position(), to = last.position() + last.length() - 1;
    auto cursor = textCursor();
    const int shift = to - from + 1, anchor = cursor.anchor() + shift, position = cursor.position() + shift;
    QTextCursor edit(document());
    edit.setPosition(from);
    edit.setPosition(to, QTextCursor::KeepAnchor);
    const QString text = edit.selectedText().replace(QChar::ParagraphSeparator, '\n');
    edit.setPosition(to);
    edit.beginEditBlock();
    edit.insertText('\n' + text);
    edit.endEditBlock();
    cursor.setPosition(anchor);
    cursor.setPosition(position, QTextCursor::KeepAnchor);
    setTextCursor(cursor);
}

void Editor::deleteLines()
{
    const auto [first, last] = selectedLines();
    auto cursor = textCursor();
    int from = first.position(), to = last.position() + last.length();
    if (!last.next().isValid()) { --to; from = std::max(0, from - 1); } // the last line takes the break before it
    cursor.setPosition(from);
    cursor.setPosition(to, QTextCursor::KeepAnchor);
    cursor.beginEditBlock();
    cursor.removeSelectedText();
    cursor.endEditBlock();
    setTextCursor(cursor);
}

// Files under the root's folder that a command can name, relative to it as the build reads them.
QStringList Editor::projectFiles(const QString &command) const
{
    const QString path = property("path").toString();
    if (path.isEmpty()) return {};
    const QDir base = QFileInfo(BuildRunner::rootFile(path)).absoluteDir();
    const QStringList suffixes = command == "markdown" ? QStringList{"png", "jpg", "jpeg", "svg", "gif", "webp", "pdf", "md", "markdown", "txt"} : command.startsWith("includegraphics") ? pictures
        : command.contains("bib") ? QStringList{"bib"} : QStringList{"tex"};
    // Each letter typed asks again: keep the walk for a moment.
    static QString walked;
    static QStringList files;
    static QElapsedTimer age;
    if (walked != base.path() || !age.isValid() || age.elapsed() > 3000)
    {
        files.clear();
        walked = base.path();
        // shortcut: looks at 5000 files at most, enough for a project folder; a document kept in the home folder sees a part.
        int seen = 0;
        for (QDirIterator it(walked, QDir::Files, QDirIterator::Subdirectories); it.hasNext() && ++seen < 5000;)
        {
            const QString file = base.relativeFilePath(it.next());
            if (!file.startsWith('.') && !file.contains("/.")) files << file;
        }
        age.start();
    }
    QStringList names;
    for (const QString &file : files)
    {
        const QString suffix = QFileInfo(file).suffix().toLower();
        if (!suffixes.contains(suffix) || base.absoluteFilePath(file) == path) continue;
        names << (command == "markdown" ? QString(file).replace(' ', "%20") : suffix == "tex" || command == "bibliography" ? file.chopped(4) : file);
    }
    return names;
}

void Editor::insertFigures(const QStringList &paths)
{
    if (paths.isEmpty()) return;
    QStringList figures;
    for (const QString &path : paths)
        figures << (markdown() ? "![\u2022](" + (path.contains(' ') ? '<' + path + '>' : path) + ')' : typst() ? "#figure(\n  image(\"" + path + "\", width: 80%),\n  caption: [\u2022],\n)" : "\\begin{figure}[ht]\n" + figure(path) + "\n\\end{figure}");
    asOneEdit([&](QTextCursor &edit)
    {
        edit.removeSelectedText();
        setTextCursor(edit);
        insertTemplate(figures.join("\n\n"));
    });
}

void Editor::insertFiles(const QStringList &paths)
{
    QMimeData data;
    QList<QUrl> urls;
    for (const QString &path : paths) urls << QUrl::fromLocalFile(path);
    data.setUrls(urls);
    auto cursor = textCursor();
    cursor.clearSelection(); // chosen in a menu, not pasted over it
    setTextCursor(cursor);
    insertFromMimeData(&data);
}

bool Editor::canInsertFromMimeData(const QMimeData *source) const
{
    return source->hasImage() || source->hasUrls() || QTextEdit::canInsertFromMimeData(source);
}

// A picture, copied or dropped, becomes a file of the project and a figure; other files open in a tab.
void Editor::insertFromMimeData(const QMimeData *source)
{
    if (!m_cursors.isEmpty() && source->hasText() && !source->hasUrls()) { pasteAll(source); return; }
    QStringList files;
    for (const QUrl &url : source->urls())
        if (url.isLocalFile()) files << url.toLocalFile();
    const bool image = files.isEmpty() && source->hasImage() && !source->hasText();
    if (files.isEmpty() && !image)
    {
        if (pasteLink(source->text())) return;
        const bool raw = rawAt(textCursor().selectionStart());
        QTextEdit::insertFromMimeData(source);
        // Prose with "35% of": all after the sign is a comment, and the PDF would lose it without a word.
        static const QRegularExpression percent(R"(\d\s?%[^\S\n]*[^\s%])");
        if (latex() && !source->text().contains('\\') && percent.match(source->text()).hasMatch() && !raw)
            emit notice("Text after % will not print · Undo, then Ctrl+Shift+V");
        return;
    }

    const QString path = property("path").toString();
    const QDir base = QFileInfo(path.isEmpty() ? QString() : BuildRunner::rootFile(path)).absoluteDir();
    QString folder = "figures";
    for (const char *name : {"figures", "images", "img", "figs", "graphics"})
        if (base.exists(name)) { folder = name; break; }
    const auto freeName = [&](const QString &stem, const QString &suffix)
    {
        QString name = folder + '/' + stem + '.' + suffix;
        for (int i = 2; base.exists(name); ++i) name = QString("%1/%2-%3.%4").arg(folder, stem).arg(i).arg(suffix);
        return name;
    };
    const auto unsaved = [&] { if (path.isEmpty()) emit notice("Save the document first, so the picture has a folder to go to"); return path.isEmpty(); };
    if (image)
    {
        if (unsaved()) return;
        const QString name = freeName("image", "png");
        if (!base.mkpath(folder) || !qvariant_cast<QImage>(source->imageData()).save(base.absoluteFilePath(name), "PNG"))
        {
            emit notice("Could not write " + name);
            return;
        }
        insertFigures({name});
        emit notice("Picture saved as " + name);
        return;
    }
    QStringList names;
    const auto step = qScopeGuard([&] { insertFigures(names); });
    for (const QString &file : files)
    {
        const QFileInfo info(file);
        if (!info.isFile()) continue;
        if (!pictures.contains(info.suffix().toLower())) { emit openRequested(file); continue; }
        if (unsaved()) return;
        QString name = base.relativeFilePath(info.absoluteFilePath());
        if (name.startsWith("..") || QDir::isAbsolutePath(name))
        {
            // From outside the project: a copy, so the document still builds elsewhere.
            name = freeName(info.completeBaseName(), info.suffix());
            if (!base.mkpath(folder) || !QFile::copy(file, base.absoluteFilePath(name)))
            {
                emit notice("Could not copy the picture to " + name);
                continue;
            }
            emit notice("Picture copied to " + name);
        }
        names << name;
    }
}
