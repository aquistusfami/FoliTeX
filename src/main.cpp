#include "window.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QFileInfo>
#include <QTimer>
#include <QStyleFactory>
#include <QProxyStyle>
#include <QPushButton>
#include <QMenu>
#include <QPalette>
#include <QIcon>
#include <QSettings>
#ifdef Q_OS_WIN
#include "windowsupdate.h"
#endif
#ifdef __GLIBC__
#include <malloc.h>
#endif

int main(int argc, char **argv)
{
#ifdef __GLIBC__
    // glibc raises its mmap threshold after large frees, so freed page images stayed in the
    // heap (≈20 MiB after zooming). A fixed threshold returns them to the system.
    mallopt(M_MMAP_THRESHOLD, 128 * 1024);
#endif
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    QApplication app(argc, argv);
#ifdef Q_OS_MACOS
    // Finder does not load the shell paths for MacTeX and Homebrew.
    qputenv("PATH", qgetenv("PATH") + ":/Library/TeX/texbin:/opt/homebrew/bin:/usr/local/bin");
#endif
    app.setApplicationName("FoliTeX");
    app.setApplicationVersion(FOLITEX_VERSION);
    app.setOrganizationName("Folitex");
    // Wayland app_id must match folitex.desktop so launchers and docks show the right icon.
    app.setDesktopFileName("folitex");
#ifdef Q_OS_WIN
    app.setWindowIcon(QIcon(":/folitex.ico"));
#else
    app.setWindowIcon(QIcon(":/folitex.svg"));
#endif
    // Fusion without underlined menu mnemonics (File, Edit…); Alt+F and friends still work.
    struct Style : QProxyStyle
    {
        using QProxyStyle::QProxyStyle;
        int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget, QStyleHintReturn *data) const override
        {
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
    app.setStyle(new Style(QStyleFactory::create("Fusion")));
    setLightTheme(QSettings().value("theme").toString() == "light");
    // Colour roles, named by token; editor.cpp inkColors() resolves them for each theme.
    QPalette palette;
    palette.setColor(QPalette::Window, themeColor("#1A2120")); 
    palette.setColor(QPalette::WindowText, themeColor("#BEC9C6"));
    palette.setColor(QPalette::Base, themeColor("#0E1514"));
    palette.setColor(QPalette::AlternateBase, themeColor("#161D1C"));
    palette.setColor(QPalette::Text, themeColor("#DDE4E2"));
    palette.setColor(QPalette::Button, themeColor("#161D1C"));
    palette.setColor(QPalette::ButtonText, themeColor("#DDE4E2"));
    palette.setColor(QPalette::Highlight, themeColor("#3C625E"));
    palette.setColor(QPalette::HighlightedText, themeColor("#DDE4E2"));
    palette.setColor(QPalette::PlaceholderText, themeColor("#BEC9C6"));
    palette.setColor(QPalette::ToolTipBase, themeColor("#252B2A"));
    palette.setColor(QPalette::ToolTipText, themeColor("#DDE4E2"));
    app.setPalette(palette);
    QFont ui = app.font();
    ui.setFamilies(QStringList{"SF Pro Text", "Inter"} + ui.families()); // where installed; the system font otherwise
    ui.setPointSizeF(10);
    app.setFont(ui);
    // Spin-box arrows are hidden with width:0, not NoButtons: styled NoButtons spin boxes collapse the text field (Qt 6.12).
    app.setStyleSheet(themed(R"(
        QToolButton, QPushButton { border:0; border-radius:7px; padding:4px 8px; background:transparent; }
        QPushButton:hover, QToolButton:hover { background:#1F2624; }
        QPushButton:pressed, QToolButton:pressed { background:#3F4947; }
        QPushButton:focus, QToolButton:focus { border:1px solid #81D5CC; }
        QPushButton#primary:focus { border-color:#003733; }
        QPushButton#primary { background:#81D5CC; color:#003733; padding:4px 12px; }
        QPushButton#primary:hover { background:#77C8C0; }
        QComboBox, QSpinBox, QLineEdit { background:#0E1514; border:1px solid #3F4947; border-radius:8px; padding:3px 6px; }
        QSpinBox QLineEdit { background:transparent; border:0; padding:0; }
        QComboBox::drop-down { border:0; width:20px; }
        QComboBox::down-arrow { image:url(:/chevron-up-down.svg); width:12px; height:12px; }
        QSpinBox::up-button, QSpinBox::down-button { border:0; background:transparent; width:16px; }
        QSpinBox::up-arrow { image:url(:/chevron-up.svg); width:9px; height:9px; }
        QSpinBox::down-arrow { image:url(:/chevron-down.svg); width:9px; height:9px; }
        QCheckBox::indicator { width:13px; height:13px; border:1px solid #899391; border-radius:4px; background:#0E1514; }
        QCheckBox::indicator:checked { background:#00504B; border-color:#00504B; image:url(:/check.svg); }
        QDialog QPushButton { background:#1F2624; border:1px solid transparent; padding:4px 14px; min-width:52px; }
        QDialog QPushButton:hover { background:#324B48; }
        QDialog QPushButton:default { background:#81D5CC; border-color:#81D5CC; color:#003733; }
        QDialog QPushButton:default:hover { background:#77C8C0; }
        QComboBox:focus, QSpinBox:focus, QLineEdit:focus { border-color:#81D5CC; }
        QComboBoxPrivateContainer { background:transparent; border:0; }
        QComboBox QAbstractItemView { background:#252B2A; border:1px solid #3F4947; border-radius:8px; padding:4px; outline:0; }
        QComboBox QAbstractItemView::item { min-height:26px; padding:0 8px; border-radius:6px; }
        QComboBox QAbstractItemView::item:hover, QComboBox QAbstractItemView::item:selected { background:#81D5CC; color:#003733; }
        QToolButton::menu-indicator { image:none; width:0; }
        QTabWidget::pane { border:0; }
        QTabBar { background:#0E1514; }
        QWidget#topBar { background:#161D1C; }
        QSplitter::handle:horizontal { background:transparent; }
        QSplitter::handle:vertical { background:#3F4947; }
        QWidget#capsule { background:#1F2624; border-radius:15px; }
        QWidget#capsule QComboBox { background:transparent; border:0; border-radius:12px; padding:4px 4px 4px 8px; font-weight:500; }
        QWidget#capsule QComboBox:focus { border:1px solid #81D5CC; }
        QWidget#capsule QLabel { padding:0 8px; font-weight:500; }
        QWidget#editorHeader, QWidget#editorFooter { background:#0E1514; }
        QWidget#editorHeader QToolButton, QWidget#pdfBar QToolButton { padding:0; min-width:30px; max-width:30px; min-height:30px; max-height:30px; border-radius:15px; }
        QWidget#editorHeader QToolButton:hover, QWidget#pdfBar QToolButton:hover { background:#324B48; }
        QLabel#pdfName { color:#899391; font-size:12px; }
        QToolButton#tabList { padding:0; min-width:24px; max-width:24px; min-height:24px; max-height:24px; border-radius:12px; }
        QListView#completion { background:#252B2A; border:1px solid #3F4947; padding:4px; outline:0; }
        QListView#completion::item { height:24px; padding:0 6px; border-radius:6px; }
        QListView#completion::item:selected { background:#324B48; color:#CCE8E4; }
        QLabel#documentTitle { color:#DDE4E2; font-size:14px; font-weight:600; }
        QWidget#editorFooter QLabel { color:#BEC9C6; font-size:12px; }
        QWidget#editorFooter QToolButton { padding:3px 5px; border-radius:6px; font-size:12px; }
        QWidget#pdfBar { background:#161D1C; }
        QWidget#pdfBar QWidget#capsule { background:#38383C; }
        QWidget#findWidget { background:#0E1514; }
        QWidget#findWidget QLineEdit, QWidget#pdfFindBar QLineEdit { background:#1F2624; border-color:transparent; }
        QWidget#findWidget QLineEdit:focus, QWidget#pdfFindBar QLineEdit:focus { border-color:#81D5CC; }
        QWidget#findWidget QToolButton, QWidget#pdfFindBar QToolButton { padding:2px 5px; min-height:22px; }
        QWidget#findWidget QToolButton:checked, QWidget#findWidget QToolButton:checked:hover, QWidget#pdfFindBar QToolButton:checked { background:#1F2624; border:1px solid #81D5CC; }
        QWidget#findWidget QLabel, QWidget#pdfFindBar QLabel { color:#BEC9C6; padding:0 4px; }
        QWidget#findWidget QToolButton#replaceToggle:checked { background:transparent; border:0; }
        QWidget#pdfFindBar { background:#161D1C; }
        QWidget#pdfBar QToolButton:checked { background:#324B48; }
        QLabel#welcomeTitle { font-size:15px; font-weight:500; color:#DDE4E2; padding-left:4px; }
        QLabel#welcomeHint { color:#BEC9C6; padding-left:4px; }
        QPushButton#welcomeAction { text-align:left; padding:0; border-radius:4px; background:transparent; }
        QPushButton#welcomeAction:hover { background:#1F2624; }
        QPushButton#welcomeAction:pressed { background:#3F4947; }
        QLabel#welcomeName { color:#81D5CC; }
        QLabel#welcomeKey { color:#BEC9C6; }
        QFrame#selectionBar { background:#252B2A; border:1px solid #3F4947; border-radius:8px; }
        QFrame#selectionBar QToolButton { padding:0; min-width:26px; max-width:26px; min-height:24px; max-height:24px; border-radius:4px; }
        QFrame#paletteBox { background:#252B2A; border:1px solid #3F4947; border-radius:8px; }
        QFrame#paletteBox QLineEdit { background:transparent; border:0; border-bottom:1px solid #3F4947; border-radius:0; padding:9px 12px; font-size:14px; }
        QLabel#paletteScope { color:#BEC9C6; font-size:11px; padding:6px 12px 0 12px; }
        QFrame#paletteBox QListWidget { background:transparent; border:0; outline:0; padding:3px; }
        QFrame#paletteBox QListWidget::item { border-radius:5px; }
        QFrame#paletteBox QListWidget::item:selected { background:#324B48; color:#CCE8E4; }
        QTabWidget#editorTabs, QTabWidget#bottomPanel { background:#0E1514; }
        QTabWidget#bottomPanel QTreeView { background:#0E1514; padding:0 8px; }
        GitPanel QTreeView { padding:0; }
        QMessageBox { messagebox-information-icon:url(:/info.svg); messagebox-question-icon:url(:/question.svg); messagebox-warning-icon:url(:/warning.svg); }
        QMessageBox QLabel#qt_msgbox_label { min-width:300px; }
        QTabBar::scroller { width:0; }
        QTabBar::tear { image:none; width:0; border:0; }
        QTabBar QToolButton#ScrollLeftButton, QTabBar QToolButton#ScrollRightButton { width:0; border:0; padding:0; }
        QPushButton#editorAction { background:#81D5CC; border-radius:15px; padding:0 0 0 1px; }
        QPushButton#editorAction:hover { background:#77C8C0; }
        QPushButton#editorAction:focus { border:1px solid #003733; }
        QWidget#segments { background:#3F4947; border-radius:15px; min-height:30px; max-height:30px; }
        QToolButton#sideSegment { color:#BEC9C6; padding:0; min-height:26px; max-height:26px; border-radius:13px; font-size:12px; }
        QToolButton#sideSegment:hover { background:transparent; color:#DDE4E2; }
        QToolButton#sideSegment:checked { background:#5B5B60; color:#DDE4E2; font-weight:500; }
        QWidget#side { background:#121A19; }
        QWidget#side QTreeView { padding:0 10px; }
        QTreeView { selection-background-color:transparent; }
        QWidget#sideHeader { min-height:52px; max-height:52px; }
        QWidget#pdfBar QSpinBox { background:transparent; border:0; padding:1px 2px; }
        QWidget#pdfBar QSpinBox::up-button, QWidget#pdfBar QSpinBox::down-button { width:0; border:0; }
        QWidget#pdfBar QSpinBox::up-arrow, QWidget#pdfBar QSpinBox::down-arrow { image:none; }
        QWidget#pdfBar QSpinBox:hover { background:#1F2624; }
        QTreeView { background:#121A19; border:0; outline:0; }
        QTreeView::item, QTreeView::item:hover, QTreeView::item:selected { height:28px; background:transparent; border:0; } /* RowTree paints the row */
        QTreeView::item:selected { color:#CCE8E4; }
        QDialog QTreeView::item:selected { background:#324B48; } /* the file dialog's own tree */
        QTreeView::branch { background:transparent; }
        QTreeView::branch:has-children:closed { image:url(:/chevron-right.svg); padding:7px 2px; }
        QTreeView::branch:has-children:open { image:url(:/chevron-down.svg); padding:7px 2px; }
        QToolButton#tabClose { border:0; border-radius:10px; padding:0; margin:0; min-width:20px; max-width:20px; min-height:20px; max-height:20px; }
        QTabWidget#editorTabs QTabBar::tab { background:transparent; color:#BEC9C6; height:24px; margin:2px 1px 8px 1px; padding:0 24px 0 0; border:0; border-radius:12px; font-size:12px; }
        QTabWidget#editorTabs QTabBar::tab:first { margin-left:2px; }
        QTabWidget#editorTabs QTabBar::tab:last { margin-right:2px; }
        QTabWidget#editorTabs QTabBar::tab:selected { background:#5B5B60; color:#DDE4E2; font-weight:500; }
        QTabWidget#editorTabs QTabBar::tab:hover:!selected { color:#DDE4E2; }
        QTabWidget#bottomPanel QTabBar::tab { background:transparent; color:#BEC9C6; height:22px; margin:8px 0 8px 6px; padding:0 11px; border:0; border-radius:11px; font-size:12px; }
        QTabWidget#bottomPanel QTabBar::tab:selected { background:#1F2624; color:#DDE4E2; }
        QTabWidget#bottomPanel[narrow="true"] QTabBar::tab { margin-left:2px; padding:0 6px; }
        QTabWidget#bottomPanel QTabBar::tab:hover:!selected { color:#DDE4E2; }
        QToolButton#panelAction { padding:3px; }
        AgentPanel QPushButton, GitPanel QPushButton { background:#1F2624; padding:4px 12px; }
        AgentPanel QPushButton:hover, GitPanel QPushButton:hover { background:#324B48; }
        AgentPanel QPushButton:disabled, GitPanel QPushButton:disabled { color:#5D6462; }
        AgentPanel QComboBox, GitPanel QLineEdit { background:#1F2624; border-color:transparent; padding:3px 8px; }
        AgentPanel QComboBox:focus, GitPanel QLineEdit:focus { border-color:#81D5CC; }
        GitPanel QSplitter::handle:horizontal { background:transparent; }
        QHeaderView { background:transparent; border:0; }
        QHeaderView::section { background:transparent; border:0; color:#899391; font-size:12px; padding:2px 4px 6px 2px; }
        QAbstractScrollArea::corner { background:transparent; border:0; }
        QLineEdit#problemFilter { padding:2px 6px; }
        QToolButton#tabClose:hover { background:#324B48; }
        QLabel#tabHint { color:#899391; padding:0 10px 6px 0; margin:0; }
        QPlainTextEdit { background:#0E1514; border:0; padding:4px 6px; }
        QScrollBar:vertical { background:transparent; width:10px; margin:0; }
        QScrollBar::handle:vertical { background:rgba(128, 128, 128, 0.35); min-height:28px; margin:2px; border-radius:3px; }
        QScrollBar::handle:vertical:hover { background:rgba(128, 128, 128, 0.6); }
        QScrollBar:horizontal { background:transparent; height:10px; margin:0; }
        QScrollBar::handle:horizontal { background:rgba(128, 128, 128, 0.35); min-width:28px; margin:2px; border-radius:3px; }
        QScrollBar::handle:horizontal:hover { background:rgba(128, 128, 128, 0.6); }
        QScrollBar::add-line, QScrollBar::sub-line { width:0; height:0; }
        QScrollBar::add-page, QScrollBar::sub-page { background:transparent; }
        QMenuBar { background:transparent; spacing:0; font-size:13px; }
        QMenuBar::item { background:transparent; padding:4px 9px; border-radius:6px; color:#BEC9C6; }
        QMenuBar::item:selected, QMenuBar::item:pressed { background:#1F2624; }
        QDialogButtonBox { dialogbuttonbox-buttons-have-icons:0; }
        QMenu { background:#252B2A; color:#DDE4E2; border:1px solid #3F4947; border-radius:10px; padding:5px; }
        QMenu::item { padding:5px 28px 5px 24px; border-radius:6px; }
        QMenu::item:selected { background:#81D5CC; color:#003733; }
        QMenu::item:disabled, QMenu::item:disabled:selected { background:transparent; color:#5D6462; }
        QMenu::indicator { width:14px; height:14px; left:6px; }
        QMenu::indicator:checked { image:url(:/check-menu.svg); }
        QMenu::right-arrow { image:url(:/chevron-right.svg); width:10px; height:10px; right:6px; }
        QInputDialog QLineEdit, QInputDialog QSpinBox { min-width:260px; }
        QLabel#formHint { color:#899391; font-size:12px; }
        QMenu::separator { height:1px; background:#3F4947; margin:4px 0; }
        QToolTip { background:#252B2A; color:#DDE4E2; border:1px solid #3F4947; }
        QToolButton#rootButton { color:#899391; font-size:11px; font-weight:600; padding:4px 6px 4px 0; }
        QToolButton#rootButton:hover { background:transparent; color:#BEC9C6; }
        QToolButton#explorerAdd { padding:3px; }
)"));
    // One-time move of settings saved under former names (Folitex.conf, then TeXLite).
    QSettings settings;
    for (auto [organization, application] : {std::pair{"Folitex", "Folitex"}, std::pair{"TeXLite", "TeXLite"}})
        if (settings.allKeys().isEmpty())
        {
            QSettings former(organization, application);
            for (const auto &key : former.allKeys()) settings.setValue(key, former.value(key));
        }
    QCommandLineParser parser;
    parser.setApplicationDescription("Native LaTeX and Typst editor and tiled PDF viewer");
    parser.addHelpOption(); parser.addVersionOption();
    parser.addPositionalArgument("files", "TeX, Typst or PDF documents", "[files…]");
    QCommandLineOption quitAfter("quit-after", "Exit after N milliseconds (offscreen testing).", "milliseconds");
    QCommandLineOption screenshot("screenshot", "Save a window screenshot after rendering.", "path");
    QCommandLineOption pdfOnly("pdf-only", "Start with the source editor hidden.");
    QCommandLineOption buildOpt("build", "Build the document immediately on startup.");
    QCommandLineOption quitOnBuild("quit-on-build", "Exit after the startup build finishes (code 0 on success, 1 on error).");
    parser.addOption(quitAfter); parser.addOption(screenshot); parser.addOption(pdfOnly);
    parser.addOption(buildOpt); parser.addOption(quitOnBuild);
    parser.process(app);
    Window window;
    window.openWorkspace(QSettings().value("workspace").toString());
    window.setWordWrap(QSettings().value("wordWrap", false).toBool());
#ifndef Q_OS_WIN
    window.setMenuBarShown(QSettings().value("menusShown", true).toBool()); // a new name: 0.12.0 saved "hidden" for everyone
#endif
    window.setDarkPdf(QSettings().value("darkPdf", false).toBool());
    window.setBuildOnSave(QSettings().value("buildOnSave", false).toBool());
    window.setSyncAfterBuild(QSettings().value("syncAfterBuild", false).toBool());
    window.setSelectionBar(QSettings().value("selectionBar", true).toBool());
    window.setRecentFiles(QSettings().value("recent").toStringList());
    if (QSettings().contains("editorFontChoice")) window.setEditorFont(QSettings().value("editorFontChoice").value<QFont>());
    window.setEngine(QSettings().value("engine").toString());
    // Saved here rather than in Window so tests never touch the user's settings.
    QObject::connect(&app, &QApplication::aboutToQuit, [&window]
    {
        QSettings().setValue("wordWrap", window.wordWrap());
#ifndef Q_OS_WIN
        QSettings().setValue("menusShown", window.menuBarShown());
#endif
        QSettings().setValue("buildOnSave", window.buildOnSave());
        QSettings().setValue("syncAfterBuild", window.syncAfterBuild());
        QSettings().setValue("selectionBar", window.selectionBar());
        QSettings().setValue("darkPdf", window.darkPdf());
        QSettings().setValue("recent", window.recentFiles());
        QSettings().setValue("session", window.session());
        QSettings().setValue("engine", window.engine());
        if (window.editorFont() != QFont()) QSettings().setValue("editorFontChoice", window.editorFont());
    });
    // Files on the command line replace the last session, as in VS Code.
    if (parser.positionalArguments().isEmpty()) window.restoreSession(QSettings().value("session").toMap());
    for (const auto &file : parser.positionalArguments())
    {
        if (file.endsWith(".pdf", Qt::CaseInsensitive)) window.openPdf(QFileInfo(file).absoluteFilePath());
        else window.openSource(QFileInfo(file).absoluteFilePath());
    }
    if (parser.isSet(pdfOnly))
        window.findChild<QWidget *>("editorColumn")->hide();
    window.show();
#ifdef Q_OS_WIN
    if (!parser.isSet(quitAfter) && !parser.isSet(screenshot) && !parser.isSet(pdfOnly)
        && !parser.isSet(buildOpt) && !parser.isSet(quitOnBuild))
        WindowsUpdate::attach(window, window.helpMenu(), [&window](const QString &text) { window.notify(text); });
#endif
    if (parser.isSet(quitOnBuild))
        QObject::connect(&window, &Window::buildFinished, [&app](bool ok) { app.exit(ok ? 0 : 1); });
    if (parser.isSet(buildOpt) || parser.isSet(quitOnBuild))
        window.build();
    if (parser.isSet(screenshot))
        QTimer::singleShot(2500, &window, [&window, path = parser.value(screenshot)] { window.grab().save(path); });
    if (parser.isSet(quitAfter))
    {
        bool ok = false; int ms = parser.value(quitAfter).toInt(&ok);
        if (ok && ms > 0) QTimer::singleShot(ms, &app, &QApplication::quit);
    }
    return app.exec();
}
