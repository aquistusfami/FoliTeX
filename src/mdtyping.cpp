// Typing aids for Markdown, after Inkdrop's editor: lists, tables, fences, "/" commands and links.
#include "editor.h"

#include <QCompleter>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMenu>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTimer>

namespace
{
struct Line
{
    QString quote, marker, space, task, text; // "> ", "-" or "1.", what follows it, "[x] ", the rest
    int indent = 0, chars = 0, number = -1; // the indent in columns and in characters
    int gap = 0; // columns from the mark to the text
    bool tabs = false;
    bool item() const { return !marker.isEmpty(); }
    bool blank() const { return marker.isEmpty() && text.isEmpty(); }
    int head() const { return int(quote.size()) + chars; }
    int content() const { return indent + int(marker.size()) + (gap < 1 || gap > 4 ? 1 : gap); } // where the text of its children begins
};

Line lineOf(const QString &text)
{
    static const QRegularExpression form(R"(^((?: {0,3}>(?: (?! {4}))?)*)([ \t]*)(?:([-+*]|(\d{1,9})[.)])([ \t]+|$)(\[[ xX]\](?:[ \t]+|$))?)?(.*)$)");
    const auto m = form.match(text);
    Line line{m.captured(1), m.captured(3), m.captured(5), m.captured(6), m.captured(7).trimmed()};
    const auto columns = [](const QString &blank, int from) { int at = from; for (QChar c : blank) at = c == '\t' ? (at / 4 + 1) * 4 : at + 1; return at - from; };
    const int quote = int(line.quote.size());
    line.chars = int(m.capturedLength(2));
    line.indent = columns(m.captured(2), quote);
    line.gap = columns(line.space, quote + line.indent + int(line.marker.size()));
    if (m.capturedLength(4)) line.number = m.captured(4).toInt();
    line.tabs = m.captured(2).contains('\t');
    return line;
}

const QRegularExpression &fence()
{
    static const QRegularExpression form(R"(^([ \t]*(?:>[ \t]*)*(?:(?:[-+*]|\d+[.)])[ \t]+)?)(`{3,}|~{3,})([^`]*)$)");
    return form;
}

bool isBar(const QString &text, qsizetype i)
{
    int slashes = 0;
    while (i - slashes > 0 && text[i - slashes - 1] == '\\') ++slashes;
    return text[i] == '|' && slashes % 2 == 0;
}

struct Table
{
    int first = 0, last = 0; // block numbers; the row of dashes is the second line
    QString prefix;
    QList<QStringList> rows; // without the dashes
    QList<int> align; // 0 none, 1 left, 2 centre, 3 right
    int row = 0, column = 0; // of the cursor
};

QStringList cellsIn(QString line, int prefix)
{
    line = line.mid(prefix).trimmed();
    if (line.startsWith('|')) line.remove(0, 1);
    if (line.endsWith('|') && isBar(line, line.size() - 1)) line.chop(1);
    QStringList cells;
    qsizetype from = 0;
    for (qsizetype i = 0; i < line.size(); ++i)
        if (isBar(line, i)) { cells << line.mid(from, i - from).trimmed(); from = i + 1; }
    return cells << line.mid(from).trimmed();
}

bool tableAt(const QTextCursor &cursor, Table &table)
{
    static const QRegularExpression dashes(R"(^\s*(?:>\s*)*\|?\s*:?-+:?\s*(?:\|\s*:?-+:?\s*)*\|?\s*$)"), quote(R"(^[ \t]*(?:>[ \t]*)*)");
    // Only lines of the same quotation or item belong together.
    const Line own = lineOf(cursor.block().text());
    const auto has = [&own](const QTextBlock &block)
    {
        if (!block.isValid() || !block.text().contains('|') || fence().match(block.text()).hasMatch()) return false;
        const Line line = lineOf(block.text());
        return !line.item() && line.quote.count('>') == own.quote.count('>') && std::abs(line.indent - own.indent) < 4;
    };
    if (!has(cursor.block())) return false;
    auto top = cursor.block();
    // The header is the line above the first row of dashes.
    while (has(top.previous()) && !(has(top) && has(top.next()) && dashes.match(top.next().text()).hasMatch())) top = top.previous();
    const auto rule = top.next();
    if (!has(rule) || !dashes.match(rule.text()).hasMatch()) return false;
    table.prefix = quote.match(top.text()).captured();
    const auto cells = [&](const QTextBlock &block) { return cellsIn(block.text(), int(quote.match(block.text()).capturedLength())); };
    table.rows = {cells(top)};
    for (const QString &cell : cells(rule)) table.align << (cell.startsWith(':') ? 1 : 0) + (cell.endsWith(':') ? (cell.startsWith(':') ? 1 : 3) : 0);
    if (table.align.size() != table.rows[0].size()) return false; // not a table to GitHub either
    table.first = top.blockNumber();
    auto last = rule;
    while (has(last.next())) { last = last.next(); table.rows << cells(last); }
    table.last = last.blockNumber();
    if (cursor.blockNumber() > table.last) return false;
    qsizetype columns = table.align.size();
    for (const auto &row : table.rows) columns = std::max(columns, row.size()); // a cell too many gets its column, not lost
    if (columns * table.rows.size() > 50'000) return false; // shortcut: filling up so large a table would take too much memory
    while (table.align.size() < columns) table.align << 0;
    for (auto &row : table.rows) while (row.size() < table.align.size()) row << QString();
    table.row = std::max(0, cursor.blockNumber() - table.first - (cursor.blockNumber() > table.first));
    const QString line = cursor.block().text();
    int bars = 0;
    for (int i = 0; i < cursor.positionInBlock(); ++i) bars += isBar(line, i);
    if (line.mid(quote.match(line).capturedLength()).startsWith('|')) --bars;
    table.column = std::clamp(bars, 0, int(table.align.size()) - 1);
    return true;
}

// The table with its columns lined up, and where the cell of its cursor begins.
QString written(const Table &table, int &at)
{
    QList<qsizetype> widths;
    for (int c = 0; c < table.align.size(); ++c)
    {
        qsizetype width = 3;
        for (const auto &row : table.rows) width = std::max(width, row[c].size());
        widths << std::min<qsizetype>(width, 40); // a long cell does not stretch the others
    }
    QString text;
    for (int r = 0; r < table.rows.size(); ++r)
    {
        text += (r ? "\n" : "") + table.prefix + '|';
        for (int c = 0; c < widths.size(); ++c)
        {
            const QString &cell = table.rows[r][c];
            const qsizetype spare = std::max<qsizetype>(0, widths[c] - cell.size()), left = table.align[c] == 3 ? spare : table.align[c] == 2 ? spare / 2 : 0;
            if (r == table.row && c == table.column) at = int(text.size() + 1 + (cell.isEmpty() ? 0 : left));
            text += ' ' + QString(left, ' ') + cell + QString(spare - left, ' ') + " |";
        }
        if (r) continue;
        text += '\n' + table.prefix + '|';
        for (int c = 0; c < widths.size(); ++c)
            text += ' ' + QString(table.align[c] == 1 || table.align[c] == 2 ? ":" : "-") + QString(widths[c] - 2, '-') + (table.align[c] > 1 ? ":" : "-") + " |";
    }
    return text;
}
}

// Tab, Shift+Tab, Enter and the commands of the context menu in a table. False when the cursor is in none.
bool Editor::editTable(TableStep step)
{
    auto cursor = textCursor();
    Table table;
    if (!markdown() || document()->findBlock(cursor.anchor()) != cursor.block() || rawAt(cursor.block().position()) || !tableAt(cursor, table)) return false;
    const int columns = int(table.align.size());
    const auto addRow = [&](int row) { table.rows.insert(row, QStringList(columns, QString())); table.row = row; };
    switch (step)
    {
    case TableStep::NextCell:
        if (++table.column < columns) break;
        table.column = 0;
        if (++table.row == table.rows.size()) addRow(table.row);
        break;
    case TableStep::PreviousCell:
        if (table.column) --table.column;
        else if (table.row) { --table.row; table.column = columns - 1; }
        break;
    case TableStep::Down:
        if (cursor.atBlockStart()) return false;
        if (table.row && table.row + 1 == table.rows.size() && table.rows[table.row].join(QString()).isEmpty())
        {
            // An empty last row: out of the table, as in a list.
            asOneEdit([&](QTextCursor &edit)
            {
                edit.movePosition(QTextCursor::StartOfBlock);
                edit.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
                edit.insertText(table.prefix.trimmed().isEmpty() ? "\n" : table.prefix + '\n' + table.prefix);
                setTextCursor(edit);
            });
            return true;
        }
        if (++table.row == table.rows.size()) addRow(table.row);
        break;
    case TableStep::AddRow: addRow(table.row + 1); break;
    case TableStep::AddColumn:
        for (auto &row : table.rows) row.insert(table.column + 1, QString());
        table.align.insert(++table.column, 0);
        break;
    case TableStep::DeleteRow:
        if (!table.row) { emit notice("A Markdown table needs its first row"); return true; }
        table.rows.removeAt(table.row);
        table.row = std::min(table.row, int(table.rows.size()) - 1);
        break;
    case TableStep::DeleteColumn:
        if (columns < 2) { emit notice("This is the only column"); return true; }
        for (auto &row : table.rows) row.removeAt(table.column);
        table.align.removeAt(table.column);
        table.column = std::min(table.column, columns - 2);
        break;
    case TableStep::Left: case TableStep::Centre: case TableStep::Right: table.align[table.column] = 1 + int(step) - int(TableStep::Left); break;
    case TableStep::Format: break;
    }
    int at = 0;
    const QString text = written(table, at);
    const int from = document()->findBlockByNumber(table.first).position();
    const auto last = document()->findBlockByNumber(table.last);
    clearPlaceholders();
    asOneEdit([&](QTextCursor &edit)
    {
        edit.setPosition(from);
        edit.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
        if (edit.selectedText().replace(QChar::ParagraphSeparator, '\n') != text) edit.insertText(text); // moving about changes nothing
        edit.setPosition(from + at);
        edit.setPosition(from + at + int(table.rows[table.row][table.column].size()), QTextCursor::KeepAnchor);
        setTextCursor(edit);
    });
    return true;
}

void Editor::addTableMenu(QMenu *menu)
{
    Table table;
    if (!markdown() || rawAt(textCursor().block().position()) || !tableAt(textCursor(), table)) return;
    auto *tableMenu = menu->addMenu("Table");
    for (const auto &[name, step] : {std::pair{"Add row below", TableStep::AddRow}, {"Add column after", TableStep::AddColumn}, {"Delete row", TableStep::DeleteRow}, {"Delete column", TableStep::DeleteColumn},
             {"", TableStep::Format}, {"Align left", TableStep::Left}, {"Align centre", TableStep::Centre}, {"Align right", TableStep::Right}})
    {
        if (!*name) tableMenu->addSeparator();
        else tableMenu->addAction(name, this, [this, step = step] { editTable(step); });
    }
}

// The numbers of the lists around a line, each list from its own first number on. Lists that say 1. all the way stay so.
void Editor::renumberLists(const QTextBlock &around)
{
    const auto inside = [this](const QTextBlock &block)
    {
        const Line line = lineOf(block.text());
        return line.item() || line.indent || line.blank() || rawAt(block.position());
    };
    auto block = around, end = around;
    while (block.previous().isValid() && inside(block.previous())) block = block.previous();
    while (end.next().isValid() && inside(end.next())) end = end.next();
    struct List { int indent, content, number, count; QChar kind; int step = 1; }; // step 0: every item has the same number
    QList<List> lists;
    QString quote = lineOf(block.text()).quote;
    bool gap = false;
    for (;; block = block.next())
    {
        const Line line = lineOf(block.text());
        if (rawAt(block.position())) gap = true; // what follows the code is a paragraph of its own
        else
        {
            if (line.quote.trimmed() != quote.trimmed()) { lists.clear(); quote = line.quote; }
            if (line.item())
            {
                while (!lists.isEmpty() && line.indent < lists.last().indent) lists.removeLast();
                const QChar kind = line.marker.back();
                if (!lists.isEmpty() && line.indent < lists.last().content)
                {
                    auto &list = lists.last();
                    if (list.kind != kind) list = {line.indent, line.content(), line.number, 1, kind};
                    else
                    {
                        if (++list.count == 2) list.step = line.number == list.number ? 0 : 1;
                        list.number += list.step;
                        list.content = line.content();
                        if (line.number >= 0 && line.number != list.number)
                        {
                            QTextCursor edit(block);
                            edit.setPosition(block.position() + line.head());
                            edit.setPosition(edit.position() + int(line.marker.size()) - 1, QTextCursor::KeepAnchor);
                            edit.insertText(QString::number(list.number));
                        }
                    }
                }
                else lists << List{line.indent, line.content(), line.number, 1, kind};
            }
            else if (!line.blank() && (gap || fence().match(block.text()).hasMatch())) while (!lists.isEmpty() && line.indent < lists.last().content) lists.removeLast();
            gap = line.blank();
        }
        if (block == end) break;
    }
}

// Whether the list of this numbered item repeats one number, so that the next item gets it too.
bool Editor::sameNumbers(const QTextBlock &item) const
{
    const Line line = lineOf(item.text());
    for (const bool down : {true, false})
        for (auto block = down ? item.next() : item.previous(); block.isValid(); block = down ? block.next() : block.previous())
        {
            const Line other = lineOf(block.text());
            if (rawAt(block.position()) || other.blank()) continue;
            if (other.quote.trimmed() != line.quote.trimmed() || other.indent < line.indent) break;
            if (other.indent >= line.content()) continue; // it stands under an item
            if (other.item() && other.number == line.number && other.marker == line.marker) return true;
            break;
        }
    return false;
}

// Tab and Shift+Tab in a list: the item goes under the one above it, or out to the level of its parent, with all it holds.
bool Editor::shiftItems(bool out)
{
    if (!markdown()) return false;
    const auto [first, end] = selectedLines();
    const Line line = lineOf(first.text());
    if (!line.item() || line.tabs || rawAt(first.position())) return false;
    int to = out ? 0 : -1, child = -1, number = 1;
    for (auto above = first.previous(); above.isValid(); above = above.previous())
    {
        const Line other = lineOf(above.text());
        if (other.blank()) continue;
        if (other.quote.trimmed() != line.quote.trimmed() || (!other.item() && !other.indent)) break;
        if (!other.item()) continue;
        if (out ? other.indent < line.indent : line.indent < other.content())
        {
            if (out && line.indent < other.content()) continue; // a little to the right, yet the same level
            if (!out && other.indent > line.indent) { child = other.indent; continue; }
            to = out ? other.indent : child >= 0 ? child : other.content();
            if (out) number = other.number + 1;
            break;
        }
        if (!out && other.content() <= line.indent) break; // the first item of its list has nothing to go under
    }
    if (to < 0 || to == line.indent) return true;
    const int by = to - line.indent;
    auto last = end;
    for (auto below = end.next(); below.isValid(); below = below.next())
    {
        const Line other = lineOf(below.text());
        if (other.blank()) continue;
        if (other.indent <= line.indent || other.quote.trimmed() != line.quote.trimmed()) break;
        last = below;
    }
    const bool lines = first != end;
    asOneEdit([&](QTextCursor &edit)
    {
        QTextCursor change(document());
        for (auto block = first;; block = block.next())
        {
            const Line now = lineOf(block.text());
            if (!now.blank())
            {
                change.setPosition(block.position() + int(now.quote.size()));
                if (now.tabs)
                {
                    change.setPosition(change.position() + now.chars, QTextCursor::KeepAnchor);
                    change.insertText(QString(std::max(0, now.indent + by), ' '));
                }
                else if (by > 0) change.insertText(QString(by, ' '));
                else
                {
                    change.setPosition(change.position() + std::min(-by, now.indent), QTextCursor::KeepAnchor);
                    change.removeSelectedText();
                }
            }
            if (block == last) break;
        }
        if (line.number >= 0 && number > 0)
        {
            change.setPosition(first.position() + int(line.quote.size()) + to);
            change.setPosition(change.position() + int(line.marker.size()) - 1, QTextCursor::KeepAnchor);
            change.insertText(QString::number(number));
        }
        renumberLists(first);
        if (!lines) return;
        edit.setPosition(first.position()); // so that Tab can be repeated
        edit.setPosition(end.position() + end.length() - 1, QTextCursor::KeepAnchor);
        setTextCursor(edit);
    });
    return true;
}

// Enter behind ``` writes the closing fence; in a quotation it goes on with the mark, and out of it on an empty line.
bool Editor::enterMarkdown()
{
    auto cursor = textCursor();
    const auto block = cursor.block();
    if (!markdown() || cursor.hasSelection() || rawAt(block.position())) return false;
    if (const auto m = fence().match(block.text()); m.hasMatch())
    {
        if (!cursor.atBlockEnd() || !fenceOpen(document()->lastBlock())) return false;
        QString indent = m.captured(1);
        for (QChar &c : indent) if (c != '>') c = ' '; // the mark of an item stands on the first line only
        asOneEdit([&](QTextCursor &edit)
        {
            edit.insertText('\n' + indent);
            const int inside = edit.position();
            edit.insertText('\n' + indent + m.captured(2));
            edit.setPosition(inside);
            setTextCursor(edit);
        });
        return true;
    }
    const Line line = lineOf(block.text());
    if (line.quote.trimmed().isEmpty() || line.item() || cursor.positionInBlock() < line.quote.size()) return false;
    asOneEdit([&](QTextCursor &edit)
    {
        if (line.blank())
        {
            edit.movePosition(QTextCursor::StartOfBlock);
            edit.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            edit.removeSelectedText();
        }
        else edit.insertText('\n' + line.quote + (line.quote.endsWith(' ') ? "" : " ") + QString(line.indent, ' '));
        setTextCursor(edit);
    });
    return true;
}

// Backspace right behind the mark of an item without text takes the mark away.
bool Editor::dropEmptyMark()
{
    auto cursor = textCursor();
    const Line line = lineOf(cursor.block().text());
    if (!markdown() || cursor.hasSelection() || !cursor.atBlockEnd() || !line.item() || !line.text.isEmpty() || line.space.isEmpty() || rawAt(cursor.position())) return false;
    asOneEdit([&](QTextCursor &edit)
    {
        edit.setPosition(edit.block().position() + line.head());
        edit.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        edit.removeSelectedText();
        setTextCursor(edit);
    });
    return true;
}

// A mark typed over selected words goes around them, which stay selected, so ** is * twice.
bool Editor::surround(QChar mark)
{
    auto cursor = textCursor();
    const QString text = cursor.selectedText();
    if (!markdown() || text.isEmpty() || text.contains(QChar::ParagraphSeparator) || !QString("*_~`$").contains(mark)) return false;
    asOneEdit([&](QTextCursor &edit)
    {
        const int from = edit.selectionStart();
        edit.insertText(mark + text + mark);
        edit.setPosition(from + 1);
        edit.setPosition(from + 1 + int(text.size()), QTextCursor::KeepAnchor);
        setTextCursor(edit);
    });
    return true;
}

// A web address pasted over words makes them a link.
bool Editor::pasteLink(const QString &pasted)
{
    static const QRegularExpression address(R"(^https?://[^\s<>]+$)", QRegularExpression::CaseInsensitiveOption);
    auto cursor = textCursor();
    const QString text = cursor.selectedText(), url = pasted.trimmed();
    if (!markdown() || text.trimmed().isEmpty() || text.contains(QChar::ParagraphSeparator) || text.contains('[') || text.contains(']') || !address.match(url).hasMatch() || address.match(text).hasMatch() || rawAt(cursor.selectionStart())) return false;
    asOneEdit([&](QTextCursor &edit)
    {
        edit.insertText('[' + text + "](" + (url.contains('(') || url.contains(')') ? '<' + url + '>' : url) + ')');
        setTextCursor(edit);
    });
    return true;
}

// The marks at the start of lines: # goes through the levels, the others switch on and off.
void Editor::markLines(const QString &mark)
{
    if (!markdown()) return;
    const auto [first, last] = selectedLines();
    if (rawAt(first.position())) return;
    const auto marked = [&mark](const QString &text)
    {
        const Line line = lineOf(text);
        return mark == ">" ? !line.quote.trimmed().isEmpty() : line.item() && line.number < 0 && line.task.isEmpty() == (mark == "-");
    };
    bool all = true;
    for (auto block = first; block.isValid(); block = block.next())
    {
        if (!block.text().trimmed().isEmpty() && !marked(block.text())) all = false;
        if (block == last) break;
    }
    const bool lines = first != last;
    asOneEdit([&](QTextCursor &edit)
    {
        QTextCursor change(document());
        for (auto block = first;; block = block.next())
        {
            const QString text = block.text();
            const Line line = lineOf(text);
            if (!text.trimmed().isEmpty() || !lines)
            {
                int from = line.head(), size = int(line.marker.size() + line.space.size() + line.task.size());
                QString with = all ? "" : mark == "-" ? "- " : "- [ ] ";
                if (mark == "#")
                {
                    static const QRegularExpression heading(R"(^(#{1,6})\s+)");
                    const auto m = heading.match(text.mid(from));
                    size = int(m.capturedLength());
                    with = m.capturedLength(1) >= 3 ? QString() : QString(m.capturedLength(1) + 1, '#') + ' ';
                }
                else if (mark == ">")
                {
                    static const QRegularExpression quote(R"(^ {0,3}> ?)");
                    from = 0;
                    size = all ? int(quote.match(text).capturedLength()) : 0;
                    with = all ? "" : "> ";
                }
                change.setPosition(block.position() + from);
                change.setPosition(change.position() + size, QTextCursor::KeepAnchor);
                change.insertText(with);
            }
            if (block == last) break;
        }
        if (!lines) return;
        edit.setPosition(first.position());
        edit.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
        setTextCursor(edit);
    });
}

void Editor::commentMarkdown()
{
    const auto [first, last] = selectedLines();
    const int end = last.position() + last.length() - 1;
    static const QRegularExpression open(R"(^\s*<!--\s?)"), close(R"(\s?-->\s*$)");
    const auto a = open.match(first.text()), b = close.match(last.text());
    if (!(a.hasMatch() && b.hasMatch()))
        for (auto block = first; block.isValid(); block = block.next())
        {
            if (block.text().contains("-->")) { emit notice("These lines hold a comment already"); return; } // it would end the new one early
            if (block == last) break;
        }
    asOneEdit([&](QTextCursor &)
    {
        QTextCursor change(document());
        const auto replace = [&](int from, int size, const QString &with) { change.setPosition(from); change.setPosition(from + size, QTextCursor::KeepAnchor); change.insertText(with); };
        if (a.hasMatch() && b.hasMatch())
        {
            replace(last.position() + int(b.capturedStart()), int(b.capturedLength()), {});
            replace(first.position(), int(first == last ? std::min(a.capturedLength(), b.capturedStart()) : a.capturedLength()), {}); // <!-- --> has one space for both
            return;
        }
        replace(end, 0, " -->");
        replace(first.position(), 0, "<!-- ");
    });
}

static const QList<std::pair<QString, QString>> &slashCommands()
{
    static const QList<std::pair<QString, QString>> commands{
        {"Heading 1", "# "}, {"Heading 2", "## "}, {"Heading 3", "### "}, {"Bullet list", "- "}, {"Numbered list", "1. "}, {"Task list", "- [ ] "},
        {"Quote", "> "}, {"Code block", "```\u2022\n\u2022\n```"}, {"Table", {}}, {"Formula", "$$\n\u2022\n$$"}, {"Image", "![\u2022](\u2022)"}, {"Link", "[\u2022](\u2022)"},
        {"Divider", "---\n"}, {"Note", "> [!NOTE]\n> "}, {"Tip", "> [!TIP]\n> "}, {"Important", "> [!IMPORTANT]\n> "}, {"Warning", "> [!WARNING]\n> "}, {"Caution", "> [!CAUTION]\n> "}};
    return commands;
}

const QHash<QString, QString> &emoji()
{
    static const QHash<QString, QString> all = []
    {
        QHash<QString, QString> names;
        QFile file(":/emoji.txt");
        if (file.open(QIODevice::ReadOnly))
            for (const QString &line : QString::fromUtf8(file.readAll()).remove('\r').split('\n', Qt::SkipEmptyParts)) names.insert(line.section(' ', 0, 0), line.section(' ', 1));
        return names;
    }();
    return all;
}

// What can be completed before the cursor: "/" on an empty line, the language of a fence, [!NOTE], the file of a link, :emoji and [[note.
QStringList Editor::markdownWords(const QString &before, QString &prefix)
{
    const auto block = textCursor().block();
    const QString after = block.text().mid(before.size());
    static const QRegularExpression slash(R"(^\s*(?:>\s*)*/([A-Za-z][A-Za-z0-9 ]*)?$)"), language(R"(^[ \t]*(?:>[ \t]*)*(?:`{3,}|~{3,})([\w+#-]*)$)"), alert(R"(^\s*(?:>\s*)+\[!([A-Za-z]*)$)"), link(R"(\]\(([^()\s<>:#]*)$)"),
        face(R"((?:^|[\s(>*_~|]):([a-z0-9_+-]{2,})$)"), note(R"(\[\[([^\[\]]*)$)");
    const bool code = rawAt(block.position());
    QRegularExpressionMatch m;
    QStringList words;
    if (code) return {};
    if (after.trimmed().isEmpty() && (m = slash.match(before)).hasMatch())
    {
        m_context = Context::Slash;
        for (const auto &command : slashCommands()) words << command.first;
    }
    else if (after.isEmpty() && (m = language.match(before)).hasMatch())
    {
        m_context = Context::Language;
        words = QString("bash c cmake cpp csharp css diff dockerfile go haskell html java javascript json julia kotlin latex lua make markdown matlab nix perl php powershell python r ruby rust scala sql swift text toml tsx typescript typst xml yaml").split(' ');
    }
    else if ((m = alert.match(before)).hasMatch())
    {
        m_context = Context::Alert;
        words = {"NOTE", "TIP", "IMPORTANT", "WARNING", "CAUTION"};
    }
    else if (!rawAt(textCursor().position()) && (m = link.match(before)).hasMatch())
    {
        m_context = Context::Name;
        words = projectFiles("markdown");
    }
    else if (!rawAt(textCursor().position()) && (m = note.match(before)).hasMatch())
    {
        m_context = Context::Note;
        for (const QString &file : projectFiles("markdown"))
            if (file.endsWith(".md", Qt::CaseInsensitive) || file.endsWith(".markdown", Qt::CaseInsensitive)) words << QString(file).replace("%20", " ");
    }
    else if (!rawAt(textCursor().position()) && (m = face.match(before)).hasMatch())
    {
        m_context = Context::Emoji;
        for (auto it = emoji().cbegin(); it != emoji().cend(); ++it) if (it.key().startsWith(m.captured(1))) words << it.key() + ' ' + it.value();
        words.sort();
    }
    prefix = m.captured(1);
    return words;
}

// Puts a word of markdownWords() in the place of what was typed, which cursor has removed.
void Editor::completeMarkdown(QTextCursor cursor, const QString &text)
{
    if (m_context == Context::Slash)
    {
        cursor.deletePreviousChar(); // the slash
        setTextCursor(cursor);
        if (text == "Table") { insertTable(3, 3, false); return; }
        for (const auto &[name, with] : slashCommands())
            if (name == text)
            {
                QString lines = with;
                const QString quote = lineOf(cursor.block().text()).quote;
                insertTemplate(lines.replace('\n', '\n' + quote));
            }
        if (text == "Code block") QTimer::singleShot(0, this, [this] { updateCompletion(true); });
        return;
    }
    if (m_context == Context::Alert)
    {
        if (document()->characterAt(cursor.position()) == ']') cursor.deleteChar();
        cursor.insertText(text + ']');
        if (cursor.atBlockEnd()) cursor.insertText('\n' + lineOf(cursor.block().text()).quote);
    }
    else if (m_context == Context::Emoji)
    {
        cursor.deletePreviousChar(); // the colon
        cursor.insertText(text.section(' ', 1));
    }
    else if (m_context == Context::Note)
    {
        // [[ becomes an ordinary link that says the title of the other note.
        cursor.setPosition(cursor.position() - 2);
        cursor.setPosition(cursor.position() + 2 + (cursor.block().text().mid(cursor.positionInBlock() + 2, 2) == "]]" ? 2 : 0), QTextCursor::KeepAnchor);
        QString title = QFileInfo(text).completeBaseName();
        if (QFile file(QFileInfo(property("path").toString()).dir().absoluteFilePath(text)); file.open(QIODevice::ReadOnly))
            if (const auto headings = outline(QString::fromUtf8(file.read(65536)).replace("\r\n", "\n"), false, true); !headings.isEmpty()) title = headings.first().title;
        cursor.insertText('[' + title.remove('[').remove(']') + "](" + QString(text).replace(' ', "%20") + ')');
    }
    else cursor.insertText(text);
    setTextCursor(cursor);
}
