#pragma once

#include <QMenu>
#include <QMenuBar>
#include <QProxyStyle>
#include <QPushButton>

struct FoliTeXStyle : QProxyStyle
{
    using QProxyStyle::QProxyStyle;
    int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget, QStyleHintReturn *data) const override
    {
#ifdef Q_OS_WIN
        // A lone Alt toggles FoliTeX's menu without moving focus into Qt's menu bar.
        if (hint == SH_MenuBar_AltKeyNavigation && qobject_cast<const QMenuBar *>(widget)) return 0;
#endif
        // Combo boxes drop a list below them, which the style sheet draws like a menu.
        return hint == SH_UnderlineShortcut || hint == SH_ComboBox_Popup ? 0 : QProxyStyle::styleHint(hint, option, widget, data);
    }
    // Push buttons take focus from Tab only, like tool buttons: a click (Build) leaves focus
    // where it was, so the focus ring below means "the keyboard is here".
    void polish(QWidget *widget) override
    {
        QProxyStyle::polish(widget);
        if (qobject_cast<QPushButton *>(widget)) widget->setFocusPolicy(Qt::TabFocus);
#ifndef Q_OS_WIN // needs a frameless, shadowless window there
        if (qobject_cast<QMenu *>(widget) || widget->inherits("QComboBoxPrivateContainer")) widget->setAttribute(Qt::WA_TranslucentBackground); // nothing behind the round corners
#endif
    }
    using QProxyStyle::polish;
};
