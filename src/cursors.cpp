// Several cursors at once. QTextEdit knows one: the others are kept in m_cursors, drawn in paintEvent()
// and edited together with it in changeAll(). Whatever else moves the cursor leaves only that one.
#include "editor.h"

#include <QAbstractItemView>
#include <QCompleter>
#include <QDataStream>
#include <QKeyEvent>
#include <QMimeData>
#include <QTextBlock>
#include <optional>

static bool meet(const QTextCursor &a, const QTextCursor &b) // a starts first
{
    return b.selectionStart() < a.selectionEnd() || (b.selectionStart() == a.selectionEnd() && !(a.hasSelection() && b.hasSelection()));
}

void Editor::dropCursors()
{
    m_composedAll = false;
    if (m_cursors.isEmpty()) return;
    m_cursors.clear();
    updateHighlights();
    viewport()->update();
}

// The newest cursor is the one of QTextEdit, which the view follows.
void Editor::useCursor(const QTextCursor &cursor)
{
    clearPlaceholders();
    m_completion->popup()->hide();
    m_atAll = true;
    m_composedAll = false;
    m_cursors << textCursor();
    setTextCursor(cursor);
    showAll();
}

void Editor::joinCursors()
{
    if (m_composedAll) return; // selections side by side have become one place, where each still gets its word
    auto own = textCursor();
    QList<std::pair<QTextCursor, bool>> all{{own, true}};
    for (const auto &cursor : std::as_const(m_cursors)) all.append({cursor, false});
    std::stable_sort(all.begin(), all.end(), [](const auto &a, const auto &b) { return a.first.selectionStart() < b.first.selectionStart(); });
    for (qsizetype i = 1; i < all.size();)
        if (meet(all[i - 1].first, all[i].first)) all.removeAt(all[i].second ? i - 1 : i);
        else ++i;
    m_cursors.clear();
    for (const auto &[cursor, isOwn] : std::as_const(all)) if (!isOwn && cursor.block().isVisible()) m_cursors << cursor;
}

// Each cursor says what it replaces (from the top, with its number). All is worked out before anything is
// written, so no change moves the place of another; together they are one undo step.
void Editor::changeAll(const std::function<Change(const QTextCursor &, int)> &make, bool join)
{
    m_atAll = true;
    joinCursors(); // a file read again puts them all in one place
    auto own = textCursor();
    auto all = m_cursors;
    all << own;
    std::sort(all.begin(), all.end(), [](const auto &a, const auto &b) { return a.selectionStart() < b.selectionStart(); });
    for (const auto &cursor : std::as_const(all)) if (isFolded(cursor.blockNumber())) toggleFold(cursor.blockNumber());
    QList<Change> changes;
    int ownIndex = 0, end = 0;
    for (int i = 0; i < all.size(); ++i)
    {
        auto change = make(all[i], i);
        if (all[i].position() == own.position() && all[i].anchor() == own.anchor()) ownIndex = i;
        if (change.from != change.to || !change.text.isEmpty())
        {
            change.from = std::max(change.from, end); // two words to delete may be one
            change.to = end = std::max(change.from, change.to);
        }
        if (!document()->findBlock(change.from).isVisible() || !document()->findBlock(change.to).isVisible()) change = {all[i].position(), all[i].position(), {}}; // not unseen
        changes << change;
    }
    // A block for each: one around them all would be highlighted from the first to the last.
    // shortcut: the indents of wrapped lines are still looked at from the first to the last, 40 ms a key over 30000 lines.
    for (qsizetype i = changes.size() - 1; i >= 0; --i)
    {
        const auto &change = changes[i];
        if (change.from == change.to && change.text.isEmpty()) continue;
        QTextCursor edit(document());
        edit.setPosition(change.from);
        edit.setPosition(change.to, QTextCursor::KeepAnchor);
        if (std::exchange(join, true)) edit.joinPreviousEditBlock();
        else edit.beginEditBlock();
        edit.insertText(change.text);
        edit.endEditBlock();
    }
    m_cursors.clear();
    int shift = 0;
    for (int i = 0; i < changes.size(); ++i)
    {
        const auto &change = changes[i];
        const int from = change.from + shift, size = int(change.text.size());
        QTextCursor cursor(document());
        cursor.setPosition(from + (change.anchor < 0 ? size : change.anchor));
        cursor.setPosition(from + (change.position < 0 ? size : change.position), QTextCursor::KeepAnchor);
        shift += size - (change.to - change.from);
        if (i == ownIndex) own = cursor;
        else m_cursors << cursor;
    }
    setTextCursor(own);
    showAll();
}

void Editor::moveAll(const std::function<void(QTextCursor &)> &move)
{
    m_atAll = true;
    for (auto &cursor : m_cursors) move(cursor);
    auto own = textCursor();
    move(own);
    setTextCursor(own);
    showAll();
}

void Editor::showAll()
{
    joinCursors();
    m_atAll = false;
    ensureCursorVisible();
    updateHighlights();
    viewport()->update();
}

void Editor::addCursor(int step)
{
    auto edge = textCursor();
    for (const auto &cursor : std::as_const(m_cursors)) if (step < 0 ? cursor.position() < edge.position() : cursor.position() > edge.position()) edge = cursor;
    edge.clearSelection();
    if (edge.movePosition(step < 0 ? QTextCursor::Up : QTextCursor::Down)) useCursor(edge);
}

// The word at the cursor first, then the next place with the selected text, from the top again after the end.
void Editor::addNextOccurrence()
{
    auto own = textCursor();
    if (!own.hasSelection())
    {
        own.select(QTextCursor::WordUnderCursor);
        if (own.hasSelection()) setTextCursor(own);
        return;
    }
    const QString text = document()->toRawText(), wanted = own.selectedText();
    bool wrapped = false;
    for (qsizetype at = own.selectionEnd();;)
    {
        at = text.indexOf(wanted, at);
        if (at < 0 && !std::exchange(wrapped, true)) { at = 0; continue; }
        if (at < 0 || (wrapped && at >= own.selectionStart())) break;
        QTextCursor found(document());
        found.setPosition(int(at));
        found.setPosition(int(at + wanted.size()), QTextCursor::KeepAnchor);
        if (std::none_of(m_cursors.cbegin(), m_cursors.cend(), [&](const QTextCursor &other) { return found.selectionStart() < other.selectionEnd() && other.selectionStart() < found.selectionEnd(); }))
        {
            useCursor(found);
            return;
        }
        ++at;
    }
    emit notice("No other place with this text");
}

// The keys that work at every cursor. False for any other, which leaves only one cursor.
bool Editor::keyAtAll(QKeyEvent *event)
{
    m_composedAll = false;
    if (m_cursors.isEmpty()) return false;
    const auto selected = [](const QTextCursor &cursor, const QString &text = {}) { return Change{cursor.selectionStart(), cursor.selectionEnd(), text}; };
    const int key = event->key();
    if (key == Qt::Key_Shift || key == Qt::Key_Control || key == Qt::Key_Alt || key == Qt::Key_AltGr || key == Qt::Key_Meta || key == Qt::Key_CapsLock) return true;
    if (key == Qt::Key_Escape) { dropCursors(); return true; }
    if (event->matches(QKeySequence::Copy)) { copy(); return true; }
    if (event->matches(QKeySequence::Paste)) { paste(); return true; }
    if (event->matches(QKeySequence::Cut))
    {
        if (!textCursor().hasSelection()) return true;
        copy();
        changeAll([&](const QTextCursor &cursor, int) { return selected(cursor); });
        return true;
    }
    const auto modifiers = event->modifiers() & ~Qt::KeypadModifier;
    const bool shift = modifiers & Qt::ShiftModifier, word = modifiers & (Qt::ControlModifier | Qt::AltModifier);
    const QString typed = event->text();
    if (key == Qt::Key_Backspace || key == Qt::Key_Delete)
    {
        const auto where = key == Qt::Key_Backspace ? (word ? QTextCursor::PreviousWord : QTextCursor::PreviousCharacter) : (word ? QTextCursor::NextWord : QTextCursor::NextCharacter);
        changeAll([&](QTextCursor cursor, int)
        {
            if (!cursor.hasSelection()) cursor.movePosition(where, QTextCursor::KeepAnchor);
            return selected(cursor);
        });
        return true;
    }
    static const QHash<int, std::pair<QTextCursor::MoveOperation, QTextCursor::MoveOperation>> moves{
        {Qt::Key_Left, {QTextCursor::Left, QTextCursor::WordLeft}}, {Qt::Key_Right, {QTextCursor::Right, QTextCursor::WordRight}}, {Qt::Key_Up, {QTextCursor::Up, QTextCursor::NoMove}},
        {Qt::Key_Down, {QTextCursor::Down, QTextCursor::NoMove}}, {Qt::Key_Home, {QTextCursor::StartOfLine, QTextCursor::NoMove}}, {Qt::Key_End, {QTextCursor::EndOfLine, QTextCursor::NoMove}}};
    if (const auto move = moves.constFind(key); move != moves.cend())
    {
        const auto where = word ? move->second : move->first;
        if (where == QTextCursor::NoMove) return false;
        moveAll([&](QTextCursor &cursor)
        {
            // As everywhere, Left and Right go to the edge of a selection first.
            if (!shift && !word && cursor.hasSelection() && (key == Qt::Key_Left || key == Qt::Key_Right)) cursor.setPosition(key == Qt::Key_Left ? cursor.selectionStart() : cursor.selectionEnd());
            else cursor.movePosition(where, shift ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor);
        });
        return true;
    }
    if (word) return false;
    if (key == Qt::Key_Return || key == Qt::Key_Enter)
    {
        changeAll([&](const QTextCursor &cursor, int)
        {
            const auto block = cursor.document()->findBlock(cursor.selectionStart());
            const QString line = block.text().left(cursor.selectionStart() - block.position());
            qsizetype indent = 0;
            while (indent < line.size() && line[indent].isSpace()) ++indent;
            return selected(cursor, '\n' + line.left(indent));
        });
        return true;
    }
    if (key == Qt::Key_Tab || key == Qt::Key_Backtab)
    {
        // Words that are selected stay as they are.
        if (!shift && key == Qt::Key_Tab && !textCursor().hasSelection() && std::none_of(m_cursors.cbegin(), m_cursors.cend(), [](const auto &cursor) { return cursor.hasSelection(); }))
            changeAll([&](const QTextCursor &cursor, int) { return selected(cursor, QString(4 - cursor.positionInBlock() % 4, ' ')); });
        return true;
    }
    if (typed.isEmpty() || !typed[0].isPrint()) return false;
    // Brackets, and in Markdown the marks, go around selected words.
    const QString open = QString("([{") + (markdown() ? "*_~`$" : ""), close = QString(")]}") + (markdown() ? "*_~`$" : "");
    const qsizetype pair = typed.size() == 1 ? open.indexOf(typed[0]) : -1;
    changeAll([&](const QTextCursor &cursor, int)
    {
        const int size = cursor.selectionEnd() - cursor.selectionStart();
        if (pair < 0 || !size) return selected(cursor, typed);
        return Change{cursor.selectionStart(), cursor.selectionEnd(), typed + cursor.selectedText() + close[pair], 1, size + 1};
    });
    return true;
}

static const QString piecesFormat = "application/x-folitex-pieces";

// What as many cursors copied, or as many lines as cursors: one for each. Else everything at each.
void Editor::pasteAll(const QMimeData *source)
{
    const QString text = source->text().replace("\r\n", "\n");
    QStringList pieces;
    QDataStream in(source->data(piecesFormat));
    in >> pieces;
    if (pieces.size() != m_cursors.size() + 1) pieces = text.split('\n');
    const bool share = pieces.size() == m_cursors.size() + 1;
    changeAll([&](const QTextCursor &cursor, int i) { return Change{cursor.selectionStart(), cursor.selectionEnd(), share ? pieces.value(i) : text}; });
}

// What an input method writes at the cursor of QTextEdit, it writes at all. Some rewrite the letter before the
// cursor: that is done where the same letter stands.
void Editor::composeAll(QInputMethodEvent *event)
{
    const QString written = event->commitString();
    const int start = event->replacementStart(), length = event->replacementLength();
    if (!written.isEmpty() || length)
    {
        m_atAll = true;
        QInputMethodEvent end; // takes the letters being composed away
        QTextEdit::inputMethodEvent(&end);
        const auto replaced = [&](const QTextCursor &cursor) -> std::optional<QString>
        {
            const auto block = document()->findBlock(cursor.selectionStart());
            const int from = cursor.selectionStart() - block.position() + start;
            if (from < 0 || from + length > block.text().size()) return {};
            return block.text().mid(from, length);
        };
        const auto letters = replaced(textCursor());
        changeAll([&](const QTextCursor &cursor, int)
        {
            Change change{cursor.selectionStart(), cursor.selectionEnd(), written};
            if (!length && !start) return change;
            if (!letters || replaced(cursor) != letters) return Change{cursor.position(), cursor.position(), {}};
            change.from += start;
            change.to += start + length;
            return change;
        }, m_composedAll);
        m_composedAll = false;
    }
    if (event->preeditString().isEmpty()) return;
    if (textCursor().hasSelection() || std::any_of(m_cursors.cbegin(), m_cursors.cend(), [](const QTextCursor &cursor) { return cursor.hasSelection(); }))
    {
        // Selected words go when the first letter comes, in one step with what is written in the end.
        m_composedAll = true;
        changeAll([](const QTextCursor &cursor, int) { return Change{cursor.selectionStart(), cursor.selectionEnd(), {}}; });
    }
    m_atAll = true;
    QInputMethodEvent composing(event->preeditString(), event->attributes());
    QTextEdit::inputMethodEvent(&composing);
    m_atAll = false;
}

QMimeData *Editor::createMimeDataFromSelection() const
{
    if (m_cursors.isEmpty()) return QTextEdit::createMimeDataFromSelection();
    auto all = m_cursors;
    all << textCursor();
    std::sort(all.begin(), all.end(), [](const auto &a, const auto &b) { return a.selectionStart() < b.selectionStart(); });
    QStringList parts;
    QByteArray pieces;
    for (const auto &cursor : std::as_const(all)) parts << cursor.selectedText().replace(QChar::ParagraphSeparator, '\n');
    auto *data = new QMimeData;
    data->setText(parts.join('\n'));
    QDataStream out(&pieces, QIODevice::WriteOnly);
    out << parts;
    data->setData(piecesFormat, pieces);
    return data;
}

void Editor::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && event->modifiers() == Qt::AltModifier && !reading())
    {
        const auto cursor = cursorForPosition(event->position().toPoint());
        const auto there = std::find_if(m_cursors.begin(), m_cursors.end(), [&](const QTextCursor &other) { return other.selectionStart() <= cursor.position() && cursor.position() <= other.selectionEnd(); });
        if (there == m_cursors.end()) useCursor(cursor);
        else { m_cursors.erase(there); updateHighlights(); viewport()->update(); }
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton) dropCursors();
    QTextEdit::mousePressEvent(event);
}
