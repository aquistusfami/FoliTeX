#pragma once
#include "editor.h"
#include <algorithm>
#include <QTimer>
#include <QSpinBox>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QAbstractItemView>
#include <QCursor>
#include <QHelpEvent>
#include <QLabel>
#include <QPainter>
#include <QToolTip>

// A tree or list whose hovered or selected row is one rounded bar over the full width, like a native source list.
// A number that is entered whole: a click selects it, Enter takes it (or the nearest allowed one), Escape gives the old one back.
class NumberBox : public QSpinBox
{
public:
    explicit NumberBox(QWidget *returnFocus) : m_returnFocus(returnFocus) { setKeyboardTracking(false); }
private:
    QWidget *m_returnFocus;
    void focusInEvent(QFocusEvent *event) override
    {
        QSpinBox::focusInEvent(event);
        QTimer::singleShot(0, this, [this] { if (hasFocus()) selectAll(); }); // after the click has placed its cursor
    }
    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Escape) { setValue(value()); m_returnFocus->setFocus(); return; }
        QSpinBox::keyPressEvent(event);
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) m_returnFocus->setFocus();
    }
    QString digits(const QString &text) const { return QString(text).remove(suffix()).trimmed(); }
    QValidator::State validate(QString &text, int &position) const override
    {
        const auto state = QSpinBox::validate(text, position);
        bool number = false;
        digits(text).toLongLong(&number);
        return state == QValidator::Invalid && number ? QValidator::Intermediate : state;
    }
    void fixup(QString &text) const override
    {
        bool number = false;
        const qlonglong wanted = digits(text).toLongLong(&number);
        text = QString::number(number ? std::clamp<qlonglong>(wanted, minimum(), maximum()) : value()) + suffix();
    }
};

template<class Tree> class RowTree : public Tree
{
    // Only the primary button opens and closes a group; the others select its row.
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) { Tree::mousePressEvent(event); return; }
        if (const auto index = this->indexAt(event->position().toPoint()); index.isValid() && !this->selectionModel()->isSelected(index))
            this->setCurrentIndex(index);
    }
    void drawRow(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const bool selected = this->selectionModel()->isSelected(index);
        const QPoint cursor = this->viewport()->mapFromGlobal(QCursor::pos());
        const bool hovered = this->viewport()->underMouse() && cursor.y() >= option.rect.top() && cursor.y() <= option.rect.bottom();
        if (selected || hovered)
        {
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setPen(Qt::NoPen);
            painter->setBrush(themeColor(!selected ? "#1F2624" : this->hasFocus() ? "#3C625E" : "#324B48"));
            painter->drawRoundedRect(QRectF(0, option.rect.y() + 0.5, this->viewport()->width(), option.rect.height() - 1), 8, 8);
            painter->restore();
        }
        Tree::drawRow(painter, option, index);
    }
};

class ElidedLabel : public QLabel
{
public:
    explicit ElidedLabel(Qt::TextElideMode mode = Qt::ElideMiddle) : m_mode(mode) {}
private:
    Qt::TextElideMode m_mode;
    // The whole text, for the reader who gets only a part of it.
    bool event(QEvent *event) override
    {
        if (event->type() == QEvent::ToolTip && toolTip().isEmpty() && fontMetrics().horizontalAdvance(text()) > width())
        {
            QToolTip::showText(static_cast<QHelpEvent *>(event)->globalPos(), text(), this);
            return true;
        }
        return QLabel::event(event);
    }
    void paintEvent(QPaintEvent *) override
    {
        if (width() < 40) return; // no room for more than the dots
        QPainter painter(this);
        if (!text().isEmpty() && text() == property("alert").toString()) painter.setPen(themeColor("#FFB4AB")); // this text only, not the next one
        painter.drawText(rect(), Qt::AlignLeft | Qt::AlignVCenter, fontMetrics().elidedText(text(), m_mode, width()));
    }
};
