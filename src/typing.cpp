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
#include <QScrollBar>
#include <QTextBlock>
#include <QUrl>
#include <algorithm>

namespace
{
// Environments whose rows are cells separated by & and ended by a double backslash.
const QRegularExpression cellEnvironment(
    R"(^(tabular[xy]?|tabular\*|longtable|tabu|tblr|array|align(at|ed|edat)?\*?|alignat\*|flalign\*?|eqnarray\*?|split|cases|[pbBvV]?matrix|smallmatrix)$)");
const QRegularExpression textTable(R"(^(tabular[xy]?|tabular\*|longtable|tabu|tblr|array)$)");
const QRegularExpression listEnvironment(R"(^(itemize|enumerate|compactitem|compactenum)$)");
const QRegularExpression anyList(R"(^(itemize|enumerate|description|compactitem|compactenum)$)");
const QRegularExpression itemLine(R"(^\s*\\item(?![A-Za-z]))");
const QRegularExpression emptyItem(R"(^\s*\\item\s*(\[\s*\])?\s*$)");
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
    int inner = 0; // environments opened after the position
    for (auto it = mark.globalMatch(source); it.hasNext();)
    {
        const auto m = it.next();
        const bool begins = m.capturedLength(1) == 5;
        if (begins && m.capturedStart() < position) open << Around{m.captured(2), int(m.capturedStart(2)), -1};
        else if (begins) ++inner;
        else if (m.capturedEnd() <= position) { if (!open.isEmpty()) open.removeLast(); }
        else if (open.isEmpty()) break;
        else if (inner > 0) --inner;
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

bool ruleLine(const QString &line)
{
    static const QRegularExpression rule(R"(^\s*(\\(hline|cline|[a-z]*rule|begin|end|caption|label|endhead|endfirsthead|endfoot|endlastfoot)\b.*)?$)");
    return rule.match(line).hasMatch();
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
}

bool Editor::typeDollar()
{
    auto cursor = textCursor();
    const QString line = cursor.block().text(), before = line.left(cursor.selectionStart() - cursor.block().position());
    if (cursor.hasSelection())
    {
        if (document()->findBlock(cursor.selectionStart()) != document()->findBlock(cursor.selectionEnd())) return false;
        insertTemplate("$\u2022$");
        return true;
    }
    if (rawText(cursor.block()) || codeOf(before).size() < before.size() || escaped(document(), cursor.position())) return false;
    const QChar next = document()->characterAt(cursor.position());
    if (mathAtCursor())
    {
        if (next != '$') return false;
        moveCursor(QTextCursor::NextCharacter); // over the closing one
        return true;
    }
    if (next.isLetterOrNumber() || next == '$' || next == '\\') return false;
    cursor.insertText("$$");
    cursor.movePosition(QTextCursor::PreviousCharacter);
    setTextCursor(cursor);
    return true;
}

// Inside $…$, by the state the highlighter left at the line's start and the dollars since.
bool Editor::mathAtCursor() const
{
    const auto cursor = textCursor();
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
    if (cursor.hasSelection() || typst() || rawText(cursor.block())) return false;
    const QString line = cursor.block().text(), before = line.left(cursor.positionInBlock()), after = line.mid(cursor.positionInBlock());
    if (codeOf(before).size() < before.size()) return false;
    const int open = QString("([{").indexOf(typed), close = QString(")]}").indexOf(typed);
    const bool slash = escaped(document(), cursor.position());
    if (close >= 0 && slash && close < 2 && after.startsWith(QString('\\') + typed))
    {
        cursor.setPosition(cursor.position() + 2, QTextCursor::KeepAnchor); // the half written ahead
        cursor.insertText(typed);
        return true;
    }
    if (open < 0 || (!after.isEmpty() && after[0].isLetterOrNumber())) return false;
    const QChar closing = QString(")]}")[open];
    if (before.endsWith(slash ? "\\left\\" : "\\left"))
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
    if (!mathAtCursor() && mathAt(cursor.position()).isEmpty()) return false;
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
    if (typst() || cursor.hasSelection()) return;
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
    cursor.setPosition(cursor.position() + int(next.capturedLength()), QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
    setTextCursor(cursor);
}

// Enter between an opening and its closing half, or after an environment that has no \end yet.
bool Editor::enterBlock()
{
    auto cursor = textCursor();
    if (cursor.hasSelection() || typst() || rawText(cursor.block())) return false;
    const QString line = cursor.block().text(), before = line.left(cursor.positionInBlock()), after = line.mid(cursor.positionInBlock());
    if (codeOf(before).size() < before.size()) return false;
    if ((before.endsWith('{') && after.startsWith('}') && !escaped(document(), cursor.position() - 1))
        || (before.endsWith("\\[") && !before.endsWith("\\\\[") && after.startsWith("\\]")))
    {
        insertTemplate("\n    \u2022\n");
        m_placeholders.clear();
        m_placeholder = -1;
        return true;
    }
    static const QRegularExpression begin(R"(\\begin\{([^{}]+)\}(?:\[[^\[\]]*\]|\{[^{}]*\}|<[^<>]*>)*\s*$)");
    const auto match = begin.match(before);
    if (!match.hasMatch() || !after.trimmed().isEmpty()) return false;
    const QString name = match.captured(1), source = maskedSource(toPlainText());
    if (source.count("\\begin{" + name + "}") <= source.count("\\end{" + name + "}")) return false;
    insertTemplate("\n" + environmentBody(name) + "\n\\end{" + name + "}");
    return true;
}

QString Editor::environmentBody(const QString &name)
{
    if (listEnvironment.match(name).hasMatch()) return "    \\item \u2022";
    if (name == "description") return "    \\item[\u2022] \u2022";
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

// Shift+Enter in a table: ends this row and starts one with as many cells.
// Moving the cursor inside an edit block, or by undo, scrolls to the top, because the new lines have no layout yet.
void Editor::keepView(int top)
{
    verticalScrollBar()->setValue(top);
    ensureCursorVisible();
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

bool Editor::nextRow()
{
    if (typst() || textCursor().hasSelection() || rawText(textCursor().block())) return false;
    const QString source = maskedSource(toPlainText());
    const auto around = environmentAround(source, textCursor().position());
    if (!cellEnvironment.match(around.name).hasMatch()) return false;
    const auto first = document()->findBlock(around.begin);
    auto block = textCursor().block();
    const bool table = textTable.match(around.name).hasMatch();
    int cells = 1;
    for (auto row = block; row.isValid() && row != first; row = row.previous())
        if (int count = int(rowOf(row.text()).cells.size()); count > 1) { cells = count; break; }
    if (cells == 1 && table)
    {
        // The first row: one cell for each column letter of {l|cc p{3cm}}.
        static const QRegularExpression spec(R"(\}(?:\[[^\]]*\])?(?:\{[^{}]*\})??\{((?:[^{}]|\{[^{}]*\})*)\}\s*$)");
        QString columns = spec.match(codeOf(first.text())).captured(1);
        static const QRegularExpression argument(R"([@!><]?\{[^{}]*\})");
        cells = std::max(1, int(columns.remove(argument).count(QRegularExpression("[A-Za-z]"))));
    }
    const QString text = block.text(), code = codeOf(text);
    asOneEdit([&](QTextCursor &cursor)
    {
        int end = int(code.size());
        while (end > 0 && code[end - 1].isSpace()) --end;
        if (block != first && !ruleLine(code) && !rowOf(text).ended)
        {
            cursor.setPosition(block.position() + end);
            cursor.insertText(" \\\\");
        }
        cursor.movePosition(QTextCursor::EndOfBlock);
        setTextCursor(cursor);
        QStringList marks(cells, "\u2022");
        m_placeholders.clear();
        m_placeholder = -1;
        insertTemplate(QString(block == first ? "\n    " : "\n") + marks.join(" & ") + (table ? " \\\\" : ""));
    });
    m_completion->popup()->hide();
    return true;
}

// The item the cursor is on, with the lines that belong to it and the list around it.
struct Editor::Item
{
    QTextBlock first, last, begin, end; // begin and end are the lines of the list itself
    QString list, unit; // its name, and one step of indentation
    bool before = false, after = false; // other items stand there
};

bool Editor::itemAtCursor(Item &item) const
{
    const auto cursor = textCursor();
    const auto block = cursor.block();
    if (typst() || rawText(block) || !itemLine.match(block.text()).hasMatch()) return false;
    if (document()->findBlock(cursor.anchor()) != block) return false;
    const auto around = environmentAround(maskedSource(toPlainText()), block.position());
    if (around.end < 0 || !anyList.match(around.name).hasMatch()) return false;
    item.list = around.name;
    item.begin = document()->findBlock(around.begin);
    item.end = document()->findBlock(around.end);
    // Lists written on one line with other text are left alone.
    if (!item.begin.text().trimmed().startsWith("\\begin") || item.end.text().trimmed() != "\\end{" + item.list + "}") return false;
    static const QRegularExpression begins(R"(\\begin\s*\{)"), ends(R"(\\end\s*\{)");
    item.first = item.last = block;
    int depth = 0;
    bool past = false;
    for (auto line = item.begin.next(); line.isValid() && line != item.end; line = line.next())
    {
        const QString code = codeOf(line.text());
        const bool starts = depth == 0 && itemLine.match(code).hasMatch();
        if (starts && line.blockNumber() < block.blockNumber()) item.before = true;
        if (starts && line.blockNumber() > block.blockNumber()) past = item.after = true;
        if (!past && line.blockNumber() > block.blockNumber()) item.last = line;
        depth += int(code.count(begins)) - int(code.count(ends));
    }
    const QString outer = indentOf(item.begin.text()), inner = indentOf(block.text());
    item.unit = inner.size() > outer.size() && inner.startsWith(outer) ? inner.mid(outer.size()) : QString(4, ' ');
    return true;
}

// Replaces whole lines in one undo step; the cursor keeps its place in the item, which becomes line number `at`.
void Editor::rewriteItem(const Item &item, const QTextBlock &from, const QTextBlock &to, QStringList head, const QString &indent, const QStringList &tail)
{
    const QString old = indentOf(item.first.text());
    const int offset = std::max(0, textCursor().positionInBlock() - int(old.size()));
    const int at = int(head.size());
    for (auto line = item.first; line.isValid(); line = line.next())
    {
        const QString text = line.text();
        head << (text.trimmed().isEmpty() ? QString() : indent + (text.startsWith(old) ? text.mid(old.size()) : text.trimmed()));
        if (line == item.last) break;
    }
    head += tail;
    const int start = from.position();
    auto cursor = textCursor();
    cursor.setPosition(start);
    cursor.setPosition(to.position() + to.length() - 1, QTextCursor::KeepAnchor);
    cursor.insertText(head.join('\n'));
    cursor.setPosition(document()->findBlockByNumber(document()->findBlock(start).blockNumber() + at).position() + int(indent.size()) + offset);
    setTextCursor(cursor);
    m_placeholders.clear();
    m_placeholder = -1;
}

// Tab on an item: it moves into a list under the item above, joining the one that ends there.
bool Editor::nestItem()
{
    Item item;
    if (!itemAtCursor(item) || !item.before) return false;
    const auto above = item.first.previous();
    if (above.text().trimmed() == "\\end{" + item.list + "}")
    {
        rewriteItem(item, above, item.last, {}, indentOf(above.text()) + item.unit, {above.text()});
        return true;
    }
    const QString indent = indentOf(item.first.text()) + item.unit;
    rewriteItem(item, item.first, item.last, {indent + "\\begin{" + item.list + "}"}, indent + item.unit, {indent + "\\end{" + item.list + "}"});
    return true;
}

// Shift+Tab on an item of an inner list: it follows the outer item; the items after it stay under it.
bool Editor::unnestItem()
{
    Item item;
    if (!itemAtCursor(item)) return false;
    const auto outer = environmentAround(maskedSource(toPlainText()), item.begin.position());
    if (!anyList.match(outer.name).hasMatch()) return false;
    static const QRegularExpression begins(R"(\\begin\s*\{)"), ends(R"(\\end\s*\{)");
    QString indent = indentOf(item.begin.text());
    int depth = 0;
    for (auto line = item.begin.previous(); line.isValid(); line = line.previous())
    {
        const QString code = codeOf(line.text());
        depth += int(code.count(ends)) - int(code.count(begins));
        if (depth < 0) break;
        if (depth == 0 && itemLine.match(code).hasMatch()) { indent = indentOf(code); break; }
    }
    const auto lines = [](QTextBlock from, const QTextBlock &stop)
    {
        QStringList texts;
        for (; from.isValid() && from != stop; from = from.next()) texts << from.text();
        return texts;
    };
    QStringList head, tail;
    if (item.before) head = lines(item.begin, item.first) << item.end.text();
    if (item.after) tail = QStringList{item.begin.text()} << lines(item.last.next(), item.end) << item.end.text();
    rewriteItem(item, item.begin, item.end, head, indent, tail);
    return true;
}

// Shift+Enter on an item without text: one list out, or past the end of the outermost list.
bool Editor::leaveList()
{
    Item item;
    if (!emptyItem.match(textCursor().block().text()).hasMatch() || !itemAtCursor(item) || item.first != item.last) return false;
    if (unnestItem()) return true;
    if (!item.before || item.after) return false;
    auto cursor = textCursor();
    const QString end = item.end.text();
    cursor.setPosition(item.first.position());
    cursor.setPosition(item.end.position() + item.end.length() - 1, QTextCursor::KeepAnchor);
    cursor.insertText(end + '\n' + indentOf(end));
    setTextCursor(cursor);
    return true;
}

bool Editor::atItemEnd() const
{
    Item item;
    const auto cursor = textCursor();
    return !cursor.hasSelection() && cursor.block().text().mid(cursor.positionInBlock()).trimmed().isEmpty() && itemAtCursor(item);
}

// \end{…} typed by hand although Enter had already written it below: the one below goes.
void Editor::dropSecondEnd()
{
    static const QRegularExpression end(R"(^\s*\\end\{([^{}]+)\}\s*$)");
    auto cursor = textCursor();
    const auto match = end.match(cursor.block().text());
    auto below = cursor.block().next();
    while (below.isValid() && below.text().trimmed().isEmpty()) below = below.next();
    if (typst() || !match.hasMatch() || !below.isValid() || below.text().trimmed() != match.captured().trimmed() || rawText(cursor.block())) return;
    const QString source = maskedSource(toPlainText()), name = match.captured(1) + '}';
    if (source.count("\\begin{" + name) >= source.count("\\end{" + name)) return;
    cursor.movePosition(QTextCursor::EndOfBlock);
    cursor.setPosition(below.position() + below.length() - 1, QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
    setTextCursor(cursor);
}

// Tab and Shift+Tab between the cells of a row, then on to the next or previous row.
bool Editor::jumpCell(int step)
{
    if (typst()) return false;
    auto cursor = textCursor();
    const auto block = cursor.block();
    if (!block.text().contains('&') || rawText(block)) return false;
    if (document()->findBlock(cursor.selectionStart()) != document()->findBlock(cursor.selectionEnd())) return false;
    const Row row = rowOf(block.text());
    const int column = cursor.selectionStart() - block.position();
    if (row.cells.size() < 2) return false;
    // Before the text of the first cell Tab still indents.
    if (row.cells[0].first < row.cells[0].second && column < row.cells[0].first) return false;
    const auto around = environmentAround(maskedSource(toPlainText()), cursor.position());
    if (!cellEnvironment.match(around.name).hasMatch()) return false;
    const int cell = int(rowOf(block.text().left(column)).cells.size()) - 1;
    auto target = block;
    auto cells = row.cells;
    int next = cell + step;
    if (column > row.end && step > 0) next = int(cells.size());
    if (next >= cells.size())
    {
        for (target = block.next(); target.isValid() && ruleLine(target.text()) && !target.text().contains("\\end"); ) target = target.next();
        cells = rowOf(target.text()).cells;
        if (!target.isValid() || cells.size() < 2) { cursor.clearSelection(); setTextCursor(cursor); return nextRow(); }
        next = 0;
    }
    else if (next < 0)
    {
        for (target = block.previous(); target.isValid() && ruleLine(target.text()) && !target.text().contains("\\begin"); ) target = target.previous();
        cells = rowOf(target.text()).cells;
        if (!target.isValid() || cells.size() < 2) return false;
        next = int(cells.size()) - 1;
    }
    cursor.setPosition(target.position() + cells[next].first);
    cursor.setPosition(target.position() + cells[next].second, QTextCursor::KeepAnchor);
    setTextCursor(cursor);
    return true;
}

bool Editor::alignColumns()
{
    const auto around = environmentAround(maskedSource(toPlainText()), textCursor().position());
    if (typst() || around.end < 0 || !cellEnvironment.match(around.name).hasMatch()) return false;
    struct Line { QTextBlock block; Row row; };
    QList<Line> lines;
    QList<int> widths;
    int firstWidth = 0;
    const auto last = document()->findBlock(around.end);
    for (auto block = document()->findBlock(around.begin).next(); block.isValid() && block != last; block = block.next())
    {
        const QString text = block.text();
        const Row row = rowOf(text);
        // Spanning cells and lines that hold more than one row stay as they are.
        if (row.cells.size() < 2 || text.contains("\\multicolumn") || rowOf(text.mid(row.end + 2)).cells.size() > 1) continue;
        lines << Line{block, row};
        firstWidth = std::max(firstWidth, int(indentOf(text).size()));
        for (int i = 0; i < row.cells.size(); ++i)
        {
            if (i == widths.size()) widths << 0;
            widths[i] = std::max(widths[i], row.cells[i].second - row.cells[i].first);
        }
    }
    if (lines.isEmpty()) return false;
    auto edit = textCursor(); // undo returns to where it stands now
    edit.beginEditBlock();
    for (const auto &[block, row] : lines)
    {
        const QString text = block.text();
        QStringList cells;
        for (int i = 0; i < row.cells.size(); ++i)
        {
            const QString cell = text.mid(row.cells[i].first, row.cells[i].second - row.cells[i].first);
            const bool pad = i + 1 < row.cells.size() || row.ended;
            cells << (pad ? cell.leftJustified(widths[i]) : cell);
        }
        QString line = QString(firstWidth, ' ') + cells.join(" & ");
        const QString rest = text.mid(row.end);
        if (!rest.isEmpty()) line += (row.ended ? " " : "") + rest;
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
    const bool books = projectLoads("booktabs");
    const QString row = "    " + QStringList(columns, "\u2022").join(" & ") + " \\\\\n";
    QString text = "\\begin{tabular}{" + QString(columns, 'l') + "}\n" + (books ? "    \\toprule\n" : "    \\hline\n") + row
        + (books ? "    \\midrule\n" : "    \\hline\n") + row.repeated(rows - 1) + (books ? "    \\bottomrule\n" : "    \\hline\n") + "\\end{tabular}";
    if (caption)
        text = "\\begin{table}[ht]\n    \\centering\n    \\caption{\u2022}\n    \\label{tab:\u2022}\n    " + text.replace('\n', "\n    ") + "\n\\end{table}";
    auto cursor = textCursor();
    cursor.clearSelection();
    setTextCursor(cursor);
    insertTemplate(text);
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
    for (int i = 0; i < text.size(); ++i)
    {
        const QChar c = text[i];
        if (quoted && c == '"' && i + 1 < text.size() && text[i + 1] == '"') { cell += c; ++i; }
        else if (c == '"' && (quoted || cell.isEmpty())) quoted = !quoted;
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
    static const QRegularExpression number(R"(^\s*[-+−]?[\d.,\s]*\d\s*%?\s*$)");
    QString spec;
    QList<int> widths;
    for (int column = 0; column < rows[0].size(); ++column)
    {
        bool numbers = rows.size() > 1;
        int width = 0;
        for (int i = 0; i < rows.size(); ++i)
        {
            if (i > 0 && !rows[i][column].trimmed().isEmpty() && !number.match(rows[i][column]).hasMatch()) numbers = false;
            width = std::max(width, int(escapedCell(rows[i][column]).size()));
        }
        spec += numbers ? 'r' : 'l';
        widths << width;
    }
    const auto rule = [books](const char *name) { return QString("    \\") + (books ? name : "hline") + "\n"; };
    QString text = "\\begin{tabular}{" + spec + "}\n" + rule("toprule");
    for (int i = 0; i < rows.size(); ++i)
    {
        QStringList cells;
        for (int column = 0; column < rows[i].size(); ++column) cells << escapedCell(rows[i][column]).leftJustified(widths[column]);
        text += "    " + cells.join(" & ") + " \\\\\n";
        if (i == 0 && rows.size() > 1) text += rule("midrule");
    }
    auto cursor = textCursor();
    const QString indent = indentOf(document()->findBlock(cursor.selectionStart()).text());
    cursor.insertText((text + rule("bottomrule") + "\\end{tabular}").replace('\n', '\n' + indent)); // cells may hold U+2022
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
    if (text.isEmpty() || typst()) return false;
    if (insertCells(cellsOf(text))) return true;
    auto cursor = textCursor();
    cursor.insertText(escapedText(text));
    setTextCursor(cursor);
    return true;
}

QString Editor::environmentName() const
{
    return typst() ? QString() : environmentAround(maskedSource(toPlainText()), textCursor().position()).name;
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
    const bool list = listEnvironment.match(name).hasMatch();
    QStringList lines{indent + "\\begin{" + name + "}"};
    for (auto block = first; block.isValid(); block = block.next())
    {
        const QString text = block.text(), content = text.trimmed();
        if (content.isEmpty()) lines << QString();
        else if (list && !content.startsWith("\\item")) lines << indent + "    \\item " + content;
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
    edit.insertText('\n' + text);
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
    cursor.removeSelectedText();
    setTextCursor(cursor);
}

// Files under the root's folder that a command can name, relative to it as the build reads them.
QStringList Editor::projectFiles(const QString &command) const
{
    const QString path = property("path").toString();
    if (path.isEmpty()) return {};
    const QDir base = QFileInfo(BuildRunner::rootFile(path)).absoluteDir();
    const QStringList suffixes = command.startsWith("includegraphics") ? pictures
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
        names << (suffix == "tex" || command == "bibliography" ? file.chopped(4) : file);
    }
    return names;
}

void Editor::insertFigure(const QString &path)
{
    auto cursor = textCursor();
    cursor.clearSelection();
    setTextCursor(cursor);
    insertTemplate("\\begin{figure}[ht]\n" + figure(path) + "\n\\end{figure}");
}

void Editor::insertFiles(const QStringList &paths)
{
    QMimeData data;
    QList<QUrl> urls;
    for (const QString &path : paths) urls << QUrl::fromLocalFile(path);
    data.setUrls(urls);
    insertFromMimeData(&data);
}

bool Editor::canInsertFromMimeData(const QMimeData *source) const
{
    return source->hasImage() || source->hasUrls() || QTextEdit::canInsertFromMimeData(source);
}

// A picture, copied or dropped, becomes a file of the project and a figure; other files open in a tab.
void Editor::insertFromMimeData(const QMimeData *source)
{
    QStringList files;
    for (const QUrl &url : source->urls())
        if (url.isLocalFile()) files << url.toLocalFile();
    const bool image = files.isEmpty() && source->hasImage() && !source->hasText();
    if ((files.isEmpty() && !image) || typst())
    {
        QTextEdit::insertFromMimeData(source);
        // Prose with "35% of": all after the sign is a comment, and the PDF would lose it without a word.
        static const QRegularExpression percent(R"(\d\s?%[^\S\n]*[^\s%])");
        if (!typst() && !source->text().contains('\\') && percent.match(source->text()).hasMatch() && !rawText(textCursor().block()))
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
        insertFigure(name);
        emit notice("Picture saved as " + name);
        return;
    }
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
        insertFigure(name);
    }
}
