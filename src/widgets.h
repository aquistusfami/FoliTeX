#pragma once
#include "editor.h"
#include <QAbstractItemView>
#include <QCursor>
#include <QHelpEvent>
#include <QLabel>
#include <QPainter>
#include <QToolTip>

// A tree or list whose hovered or selected row is one rounded bar over the full width, like a native source list.
template<class Tree> class RowTree : public Tree
{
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
        QPainter(this).drawText(rect(), Qt::AlignLeft | Qt::AlignVCenter, fontMetrics().elidedText(text(), m_mode, width()));
    }
};
