#include "window.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QFileInfo>
#include <QTimer>
#include <QStyleFactory>
#include <QProxyStyle>
#include <QPushButton>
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
    app.setWindowIcon(QIcon(":/folitex.svg"));
    // Fusion without underlined menu mnemonics (File, Edit…); Alt+F and friends still work.
    struct Style : QProxyStyle
    {
        using QProxyStyle::QProxyStyle;
        int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget, QStyleHintReturn *data) const override
        {
            return hint == SH_UnderlineShortcut ? 0 : QProxyStyle::styleHint(hint, option, widget, data);
        }
        // Push buttons take focus from Tab only, like tool buttons: a click (Build) leaves focus
        // where it was, so the focus ring below means "the keyboard is here".
        void polish(QWidget *widget) override
        {
            QProxyStyle::polish(widget);
            if (qobject_cast<QPushButton *>(widget)) widget->setFocusPolicy(Qt::TabFocus);
        }
        using QProxyStyle::polish;
    };
    app.setStyle(new Style(QStyleFactory::create("Fusion")));
    setLightTheme(QSettings().value("theme").toString() == "light");
    // Colour roles, named by token; editor.cpp inkColors() resolves them for each theme.
    QPalette palette;
    palette.setColor(QPalette::Window, themeColor("#1A2120")); // gap between rounded panels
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
    QFont ui = app.font(); ui.setPointSizeF(10.5); app.setFont(ui);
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
        QCheckBox::indicator { width:13px; height:13px; border:1px solid #899391; border-radius:3px; background:#161D1C; }
        QCheckBox::indicator:checked { background:#00504B; border-color:#00504B; image:url(:/check.svg); }
        QDialog QPushButton { background:#161D1C; border:1px solid #899391; padding:4px 14px; min-width:52px; }
        QDialog QPushButton:hover { background:#1F2624; }
        QDialog QPushButton:default { background:#81D5CC; border-color:#81D5CC; color:#003733; }
        QDialog QPushButton:default:hover { background:#77C8C0; }
        QComboBox:focus, QSpinBox:focus, QLineEdit:focus { border-color:#81D5CC; }
        QComboBox QAbstractItemView { background:#252B2A; border:1px solid #3F4947; selection-background-color:#324B48; selection-color:#CCE8E4; }
        QToolButton::menu-indicator { image:none; width:0; }
        QTabWidget::pane { border:0; }
        QTabBar { background:#0E1514; }
        QWidget#topBar { background:#1A2120; border-bottom:1px solid #3F4947; }
        QTabBar::tab { background:transparent; color:#BEC9C6; height:25px; padding:0 8px 0 0; margin:5px 0 5px 2px; border:0; border-radius:6px; }
        QTabBar::tab:selected { background:#1F2624; color:#DDE4E2; }
        QTabBar::tab:hover:!selected { background:#161D1C; color:#BEC9C6; }
        QSplitter::handle { background:#3F4947; }
        QStatusBar { background:#1A2120; color:#BEC9C6; border:0; border-top:1px solid #3F4947; min-height:22px; max-height:22px; }
        QStatusBar QLabel { font-size:12px; }
        QWidget#pdfBar { background:#0E1514; border-bottom:1px solid #3F4947; }
        QWidget#findWidget { background:#252B2A; border:1px solid #3F4947; border-top:0; border-radius:0 0 8px 8px; }
        QWidget#findWidget QToolButton { padding:2px 5px; }
        QWidget#findWidget QToolButton:checked, QWidget#findWidget QToolButton:checked:hover { background:#1F2624; border:1px solid #81D5CC; }
        QWidget#findWidget QLabel { color:#BEC9C6; padding:0 4px; }
        QWidget#findWidget QToolButton#replaceToggle:checked { background:transparent; border:0; }
        QWidget#pdfFindBar { background:#0E1514; border-bottom:1px solid #3F4947; }
        QWidget#pdfBar QToolButton { min-width:22px; padding:3px 6px; }
        QWidget#pdfBar QToolButton:checked { background:#3F4947; }
        QToolButton#navButton { padding:2px; }
        QTreeView::item:focus { border:1px solid #81D5CC; border-radius:3px; }
        QLabel#welcomeTitle { font-size:15px; font-weight:500; color:#DDE4E2; padding-left:4px; }
        QLabel#welcomeHint { color:#BEC9C6; padding-left:4px; }
        QPushButton#welcomeAction { text-align:left; padding:0; border-radius:4px; background:transparent; }
        QPushButton#welcomeAction:hover { background:#1F2624; }
        QPushButton#welcomeAction:pressed { background:#3F4947; }
        QLabel#welcomeName { color:#81D5CC; }
        QLabel#welcomeKey { color:#BEC9C6; }
        QFrame#selectionBar { background:#252B2A; border:1px solid #3F4947; border-radius:8px; }
        QFrame#selectionBar QToolButton { padding:0; min-width:26px; max-width:26px; min-height:24px; max-height:24px; border-radius:4px; font-weight:bold; }
        QFrame#paletteBox { background:#252B2A; border:1px solid #3F4947; border-radius:8px; }
        QFrame#paletteBox QLineEdit { background:transparent; border:0; border-bottom:1px solid #3F4947; border-radius:0; padding:9px 12px; font-size:14px; }
        QLabel#paletteScope { color:#BEC9C6; font-size:11px; padding:6px 12px 0 12px; }
        QFrame#paletteBox QListWidget { background:transparent; border:0; outline:0; padding:3px; }
        QFrame#paletteBox QListWidget::item { border-radius:5px; }
        QFrame#paletteBox QListWidget::item:selected { background:#324B48; color:#CCE8E4; }
        QToolButton#focusButton { padding:3px 8px; }
        QTabWidget#editorTabs, QTabWidget#bottomPanel { background:#0E1514; }
        QTreeWidget#problems { background:#0E1514; }
        QTabBar::scroller { width:0; }
        QTabBar::tear { image:none; width:0; border:0; }
        QTabBar QToolButton#ScrollLeftButton, QTabBar QToolButton#ScrollRightButton { width:0; border:0; padding:0; }
        QWidget#buildCorner QComboBox { background:transparent; border:0; padding:2px 4px; }
        QWidget#buildCorner QComboBox:hover { background:#1F2624; }
        QWidget#buildCorner QComboBox::drop-down { border:0; width:16px; }
        QWidget#buildCorner QComboBox::down-arrow { image:url(:/chevron-down.svg); width:12px; height:12px; }
        QPushButton#editorAction { background:#81D5CC; color:#003733; border:0; border-radius:8px; padding:4px 12px 4px 8px; font-weight:600; }
        QPushButton#editorAction:hover { background:#77C8C0; }
        QPushButton#editorAction:focus { border:1px solid #003733; }
        QWidget#segments { background:#0E1514; border:1px solid #3F4947; border-radius:8px; }
        QToolButton#sideSegment { color:#BEC9C6; padding:3px 0; border-radius:6px; }
        QToolButton#sideSegment:hover { background:transparent; color:#DDE4E2; }
        QToolButton#sideSegment:checked { background:#1F2624; color:#DDE4E2; }
        QWidget#side { background:#121A19; }
        QWidget#side QTreeView { padding:0 6px; }
        QWidget#side QTreeView::item { border-radius:0 6px 6px 0; }
        QWidget#side QTreeView::branch { border-radius:6px 0 0 6px; }
        QWidget#side QTreeView::branch:hover { background:#1F2624; }
        QWidget#side QTreeView::branch:selected { background:#324B48; }
        QWidget#sideHeader { min-height:40px; max-height:40px; }
        QStatusBar::item { border:0; }
        QStatusBar QLabel { padding:0 6px; }
        QWidget#pdfBar QSpinBox { background:transparent; border:0; padding:1px 2px; }
        QWidget#pdfBar QSpinBox::up-button, QWidget#pdfBar QSpinBox::down-button { width:0; border:0; }
        QWidget#pdfBar QSpinBox:hover { background:#1F2624; }
        QTreeView { background:#121A19; border:0; outline:0; }
        QTreeView::item { height:28px; border-radius:6px; }
        QTreeView::branch:has-children:closed { image:url(:/chevron-right.svg); }
        QTreeView::branch:has-children:open { image:url(:/chevron-down.svg); }
        QToolButton#tabClose { border:0; border-radius:4px; padding:0; margin:0; min-width:16px; max-width:16px; min-height:16px; max-height:16px; }
        QTabWidget#bottomPanel QTabBar::tab { background:transparent; color:#BEC9C6; height:22px; padding:0 10px;
                                               margin:6px 0 6px 6px; border:0; border-radius:4px; }
        QTabWidget#bottomPanel QTabBar::tab:selected { background:#1F2624; color:#DDE4E2; }
        QTabWidget#bottomPanel QTabBar::tab:hover:!selected { color:#DDE4E2; }
        QToolButton#panelAction { padding:3px; }
        QLineEdit#problemFilter { padding:2px 6px; }
        QToolButton#problemCount { padding:2px 6px; font-weight:600; }
        QToolButton#tabClose:hover { background:#324B48; }
        QLabel#tabHint { color:#BEC9C6; padding:0 4px 0 0; margin:0; }
        QTreeView::item:hover { background:#1F2624; }
        QTreeView::item:selected { background:#324B48; color:#CCE8E4; }
        QPlainTextEdit { background:#0E1514; border:0; padding:4px 6px; }
        QScrollBar:vertical { background:transparent; width:8px; margin:0; }
        QScrollBar::handle:vertical { background:rgba(128, 128, 128, 0.2); min-height:28px; }
        QScrollBar::handle:vertical:hover { background:rgba(128, 128, 128, 0.4); }
        QScrollBar:horizontal { background:transparent; height:8px; margin:0; }
        QScrollBar::handle:horizontal { background:rgba(128, 128, 128, 0.2); min-width:28px; }
        QScrollBar::handle:horizontal:hover { background:rgba(128, 128, 128, 0.4); }
        QScrollBar::add-line, QScrollBar::sub-line { width:0; height:0; }
        QScrollBar::add-page, QScrollBar::sub-page { background:transparent; }
        QMenuBar { background:transparent; spacing:0; }
        QMenuBar::item { background:transparent; padding:4px 8px; border-radius:4px; color:#BEC9C6; }
        QMenuBar::item:selected, QMenuBar::item:pressed { background:#1F2624; }
        QMenu { background:#252B2A; color:#DDE4E2; border:1px solid #3F4947; border-radius:8px; padding:4px; }
        QMenu::item { padding:5px 24px; border-radius:3px; }
        QMenu::item:selected { background:#324B48; color:#CCE8E4; }
        QMenu::separator { height:1px; background:#3F4947; margin:4px 0; }
        QToolTip { background:#252B2A; color:#DDE4E2; border:1px solid #3F4947; }
        QToolButton#rootButton { font-weight:500; color:#BEC9C6; text-align:left; padding:3px 4px; border-radius:0; }
        QToolButton#rootButton:hover { background:transparent; }
        QToolButton#explorerAction { padding:3px; }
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
    window.setMenuBarShown(QSettings().value("menuBarShown", true).toBool());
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
        QSettings().setValue("menuBarShown", window.menuBarShown());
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
        for (auto *tabs : window.findChildren<QTabWidget *>()) tabs->hide();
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
