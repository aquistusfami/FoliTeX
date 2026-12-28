#include "winterminal.h"
#include "editor.h"

#include <QClipboard>
#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QHash>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QProcessEnvironment>
#include <QSettings>
#include <QTimer>
#include <QWheelEvent>
#include <algorithm>
#include <array>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <qt_windows.h>
#include <vterm.h>

namespace
{
struct Handle
{
    HANDLE value = nullptr;
    ~Handle() { close(); }
    void close() { if (value) CloseHandle(value); value = nullptr; }
};

QString quoted(const QString &argument)
{
    QString result = "\"";
    int backslashes = 0;
    for (const QChar ch : argument)
    {
        if (ch == '\\') { ++backslashes; continue; }
        result += QString(ch == '"' ? 2 * backslashes + 1 : backslashes, '\\') + ch;
        backslashes = 0;
    }
    return result + QString(2 * backslashes, '\\') + '"';
}

QColor color(VTermScreen *screen, VTermColor value)
{
    vterm_screen_convert_color_to_rgb(screen, &value);
    return {value.rgb.red, value.rgb.green, value.rgb.blue};
}

QString cellText(const VTermScreenCell &cell)
{
    QString text;
    for (uint32_t code : cell.chars)
    {
        if (!code || code == UINT32_MAX) break;
        const char32_t c = code;
        text += QString::fromUcs4(&c, 1);
    }
    return text;
}

constexpr qsizetype bufferLimit = 256 * 1024;
constexpr size_t historyLimit = 2000; // lines; about 8 MB at 100 columns
}

struct WindowsTerminal::Session
{
    std::mutex mutex;
    std::condition_variable wake;
    QByteArray output, input;
    int columns = 80, rows = 24;
    bool stopped = false, done = false, writingClosed = false;
    QString error;

    void run(const QString &executable, const QStringList &arguments, const QString &directory)
    {
        const QString failure = launch(executable, arguments, directory);
        std::lock_guard lock(mutex);
        error = failure;
        done = true;
    }

    QString launch(QString executable, const QStringList &arguments, const QString &directory)
    {
        auto environment = QProcessEnvironment::systemEnvironment();
        environment.insert("TERM", "xterm-256color");
        environment.insert("COLORTERM", "truecolor");
        environment.insert("NoDefaultCurrentDirectoryInExePath", "1");
        QStringList paths;
        for (const auto &part : environment.value("PATH").split(';', Qt::SkipEmptyParts))
        {
            const QString path = part.trimmed();
            if (QDir::isAbsolutePath(path)) paths << path;
        }
        environment.insert("PATH", paths.join(';'));
        const bool shim = executable.endsWith(".cmd", Qt::CaseInsensitive)
                          || executable.endsWith(".bat", Qt::CaseInsensitive);
        QString command;
        if (shim)
        {
            if (executable.contains('%') || executable.contains('"') || executable.contains('\n')
                || executable.contains('\r'))
                return "The agent launcher path cannot be passed safely to cmd.exe.";
            wchar_t systemDirectory[MAX_PATH];
            const UINT length = GetSystemDirectoryW(systemDirectory, MAX_PATH);
            if (!length || length >= MAX_PATH) return "Could not find the Windows system directory.";
            const QString cmd = QDir::toNativeSeparators(QString::fromWCharArray(systemDirectory, length) + "/cmd.exe");
            command = quoted(cmd)
                      + " /d /v:off /s /c \"\"" + QDir::toNativeSeparators(executable) + "\"\"";
            executable = cmd;
        }
        else
        {
            command = quoted(QDir::toNativeSeparators(executable));
            for (const auto &argument : arguments) command += ' ' + quoted(argument);
        }

        Handle consoleIn, consoleOut, send, receive, job, process, thread;
        if (!CreatePipe(&consoleIn.value, &send.value, nullptr, 0)
            || !CreatePipe(&receive.value, &consoleOut.value, nullptr, 0))
            return "Could not create pipes for the Windows terminal.";
        job.value = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!job.value || !SetInformationJobObject(job.value, JobObjectExtendedLimitInformation, &limits, sizeof(limits)))
            return "Could not contain the agent process tree.";

        COORD size;
        {
            std::lock_guard lock(mutex);
            if (stopped) return {};
            size = {SHORT(columns), SHORT(rows)};
        }
        HPCON console = nullptr;
        if (FAILED(CreatePseudoConsole(size, consoleIn.value, consoleOut.value, 0, &console)))
            return "Could not create a Windows pseudoconsole.";
        consoleIn.close();
        consoleOut.close();

        // Keep draining output until the pseudoconsole has closed, even after Stop.
        std::thread reader([&]
        {
            std::array<char, 16384> bytes;
            DWORD count;
            while (ReadFile(receive.value, bytes.data(), DWORD(bytes.size()), &count, nullptr) && count)
            {
                std::unique_lock lock(mutex);
                wake.wait(lock, [&] { return stopped || output.size() + count <= bufferLimit; });
                if (!stopped) output.append(bytes.data(), count);
            }
        });

        SIZE_T required = 0;
        InitializeProcThreadAttributeList(nullptr, 2, 0, &required);
        std::unique_ptr<char[]> storage(new char[required]);
        auto attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.get());
        const bool initialized = InitializeProcThreadAttributeList(attributes, 2, 0, &required);
        const bool configured = initialized
            && UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, console, sizeof(console), nullptr, nullptr)
            && UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_JOB_LIST, &job.value, sizeof(HANDLE), nullptr, nullptr);
        STARTUPINFOEXW startup{};
        startup.StartupInfo.cb = sizeof(startup);
        // Null stdio selects the pseudoconsole handles even if FoliTeX was started with redirected I/O.
        startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        startup.lpAttributeList = attributes;
        PROCESS_INFORMATION info{};
        QString block;
        auto entries = environment.toStringList();
        entries.sort(Qt::CaseInsensitive);
        for (const QString &variable : entries) block += variable + QChar(0);
        block += QChar(0);
        const auto application = QDir::toNativeSeparators(executable).toStdWString();
        const auto cwd = QDir::toNativeSeparators(directory).toStdWString();
        auto args = command.toStdWString();
        auto variables = block.toStdWString();
        const bool started = configured && CreateProcessW(application.c_str(), args.data(), nullptr, nullptr, FALSE,
            EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT, variables.data(),
            cwd.empty() ? nullptr : cwd.c_str(), &startup.StartupInfo, &info);
        const DWORD startError = started ? ERROR_SUCCESS : GetLastError();
        if (initialized) DeleteProcThreadAttributeList(attributes);
        process.value = info.hProcess;
        thread.value = info.hThread;
        thread.close();

        std::thread writer([&]
        {
            while (true)
            {
                QByteArray data;
                {
                    std::unique_lock lock(mutex);
                    wake.wait(lock, [&] { return writingClosed || !input.isEmpty(); });
                    if (writingClosed) break;
                    data.swap(input);
                }
                for (qsizetype offset = 0; offset < data.size();)
                {
                    DWORD count;
                    if (!WriteFile(send.value, data.constData() + offset, DWORD(data.size() - offset), &count, nullptr)
                        || !count) return;
                    offset += count;
                }
            }
        });

        while (started && WaitForSingleObject(process.value, 30) == WAIT_TIMEOUT)
        {
            COORD next;
            {
                std::lock_guard lock(mutex);
                if (stopped) break;
                next = {SHORT(columns), SHORT(rows)};
            }
            if (next.X != size.X || next.Y != size.Y)
            {
                ResizePseudoConsole(console, next);
                size = next;
            }
        }

        // Job close also stops descendants left behind by a shim that has already exited.
        job.close();
        {
            std::lock_guard lock(mutex);
            writingClosed = true;
        }
        wake.notify_all();
        ClosePseudoConsole(console);
        writer.join();
        reader.join();
        if (!started)
            return QString("Could not start the agent in the Windows terminal (error %1).").arg(startError);
        DWORD code = 0;
        if (GetExitCodeProcess(process.value, &code) && code != 0 && code != STILL_ACTIVE)
            return QString("The agent exited with code %1.").arg(code);
        return {};
    }

    void queue(const char *bytes, size_t count)
    {
        std::lock_guard lock(mutex);
        if (!writingClosed && !stopped && count <= size_t(bufferLimit - input.size()))
            input.append(bytes, qsizetype(count));
        wake.notify_all();
    }
};

struct WindowsTerminal::Screen
{
    VTerm *term = vterm_new(24, 80);
    VTermScreen *screen = vterm_obtain_screen(term);
    VTermState *state = vterm_obtain_state(term);
    int columns = 80, rows = 24;
    int width = 8, height = 16;
    bool cursorVisible = true, alternate = false;
    Session *session = nullptr;
    qint64 sent = 0; // bytes libvterm produced for the agent

    // Lines are numbered from the start of the session, so a selection keeps its text while output scrolls.
    std::deque<std::vector<VTermScreenCell>> history;
    qint64 dropped = 0; // history lines no longer kept
    int scrolled = 0;   // lines the view is above the live screen
    struct Position
    {
        qint64 line = 0;
        int column = 0;
        auto operator<=>(const Position &) const = default;
    } anchor, head; // the selection, from the smaller up to but not including the larger

    ~Screen() { vterm_free(term); }

    qint64 liveTop() const { return dropped + qint64(history.size()); }
    qint64 viewTop() const { return liveTop() - scrolled; }

    VTermScreenCell cell(qint64 line, int column) const
    {
        VTermScreenCell result{};
        if (line >= liveTop())
        {
            if (vterm_screen_get_cell(screen, {int(line - liveTop()), column}, &result)) return result;
        }
        else if (line >= dropped)
        {
            const auto &cells = history[size_t(line - dropped)];
            if (size_t(column) < cells.size()) return cells[size_t(column)];
        }
        result = {};
        result.width = 1;
        vterm_state_get_default_colors(vterm_obtain_state(term), &result.fg, &result.bg);
        return result;
    }

    QString text(Position from, Position to) const
    {
        QStringList lines;
        for (qint64 line = qMax(from.line, dropped); line <= to.line; ++line)
        {
            QString content;
            const int end = line == to.line ? to.column : 512;
            for (int column = line == from.line ? from.column : 0; column < end; ++column)
            {
                const auto value = cell(line, column);
                if (value.chars[0] == UINT32_MAX) continue; // continuation of the preceding wide cell
                content += value.chars[0] ? cellText(value) : " ";
            }
            while (content.endsWith(' ')) content.chop(1);
            lines << content;
        }
        return lines.join('\n');
    }
};

WindowsTerminal::WindowsTerminal(QWidget *parent)
    : QWidget(parent), m_screen(std::make_unique<Screen>()), m_session(std::make_shared<Session>())
{
    setFont(monoFont());
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::IBeamCursor);
    m_screen->session = m_session.get();
    setAttribute(Qt::WA_InputMethodEnabled);
    vterm_set_utf8(m_screen->term, 1);
    vterm_screen_enable_altscreen(m_screen->screen, 1);
    static const VTermScreenCallbacks callbacks = []
    {
        VTermScreenCallbacks c{};
        c.settermprop = [](VTermProp prop, VTermValue *value, void *data)
        {
            auto &s = *static_cast<Screen *>(data);
            if (prop == VTERM_PROP_CURSORVISIBLE) s.cursorVisible = value->boolean;
            if (prop == VTERM_PROP_ALTSCREEN) { s.alternate = value->boolean; s.scrolled = 0; }
            return 1;
        };
        c.sb_pushline = [](int columns, const VTermScreenCell *cells, void *data)
        {
            auto &s = *static_cast<Screen *>(data);
            s.history.emplace_back(cells, cells + columns);
            if (s.scrolled) ++s.scrolled; // keep the lines being read in place
            if (s.history.size() > historyLimit) { s.history.pop_front(); ++s.dropped; }
            s.scrolled = qMin(s.scrolled, int(s.history.size()));
            return 1;
        };
        c.sb_popline = [](int columns, VTermScreenCell *cells, void *data)
        {
            auto &s = *static_cast<Screen *>(data);
            if (s.history.empty()) return 0;
            for (int i = 0; i < columns; ++i) cells[i] = s.cell(s.liveTop() - 1, i);
            s.history.pop_back();
            s.scrolled = qMin(s.scrolled, int(s.history.size()));
            return 1;
        };
        c.sb_clear = [](void *data)
        {
            auto &s = *static_cast<Screen *>(data);
            s.dropped = s.liveTop();
            s.history.clear();
            s.scrolled = 0;
            return 1;
        };
        return c;
    }();
    vterm_screen_set_callbacks(m_screen->screen, &callbacks, m_screen.get());
    auto foreground = lightTheme() ? 29 : 235;
    auto background = lightTheme() ? 255 : 28;
    VTermColor fg, bg;
    vterm_color_rgb(&fg, foreground, foreground, foreground);
    vterm_color_rgb(&bg, background, background, background);
    vterm_state_set_default_colors(m_screen->state, &fg, &bg);
    // The sixteen colours of the scheme that the other platforms use.
    const QSettings scheme(lightTheme() ? ":/folitex-light.colorscheme" : ":/folitex-dark.colorscheme", QSettings::IniFormat);
    for (int i = 0; i < 16; ++i)
    {
        const QStringList rgb = scheme.value(QString("Color%1%2/Color").arg(i % 8).arg(i < 8 ? "" : "Intense")).toStringList();
        if (rgb.size() != 3) continue;
        VTermColor entry;
        vterm_color_rgb(&entry, uint8_t(rgb[0].toInt()), uint8_t(rgb[1].toInt()), uint8_t(rgb[2].toInt()));
        vterm_state_set_palette_color(m_screen->state, i, &entry);
    }
    vterm_screen_reset(m_screen->screen, 1);
    vterm_output_set_callback(m_screen->term, [](const char *bytes, size_t count, void *data)
    {
        auto &s = *static_cast<Screen *>(data);
        s.sent += qint64(count);
        s.session->queue(bytes, count);
    }, m_screen.get());
    auto *poll = new QTimer(this);
    connect(poll, &QTimer::timeout, this, &WindowsTerminal::readOutput);
    connect(this, &WindowsTerminal::finished, poll, &QTimer::stop);
    poll->start(20);
}

WindowsTerminal::~WindowsTerminal() { stop(); }

void WindowsTerminal::start(const QString &program, const QStringList &arguments, const QString &directory)
{
    resizeTerminal();
    std::thread([session = m_session, program, arguments, directory] { session->run(program, arguments, directory); }).detach();
}

void WindowsTerminal::stop()
{
    std::lock_guard lock(m_session->mutex);
    m_session->stopped = true;
    m_session->wake.notify_all();
}

void WindowsTerminal::readOutput()
{
    QByteArray bytes;
    bool done;
    QString error;
    {
        std::lock_guard lock(m_session->mutex);
        bytes.swap(m_session->output);
        done = m_session->done;
        if (done) error = m_session->error;
    }
    m_session->wake.notify_all();
    if (!bytes.isEmpty())
    {
        vterm_input_write(m_screen->term, bytes.constData(), size_t(bytes.size()));
        vterm_screen_flush_damage(m_screen->screen);
        update();
    }
    if (done) emit finished(error);
}

void WindowsTerminal::resizeTerminal()
{
    auto &s = *m_screen;
    const QFontMetrics metrics(font());
    s.width = qMax(1, metrics.horizontalAdvance('M'));
    s.height = qMax(1, metrics.height());
    s.columns = qBound(2, width() / s.width, 512);
    s.rows = qBound(2, height() / s.height, 160);
    vterm_set_size(s.term, s.rows, s.columns);
    std::lock_guard lock(m_session->mutex);
    m_session->rows = s.rows;
    m_session->columns = s.columns;
}

void WindowsTerminal::resizeEvent(QResizeEvent *) { resizeTerminal(); }

void WindowsTerminal::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), themeColor("#0E1514"));
    const auto &s = *m_screen;
    const auto [from, to] = std::minmax(s.anchor, s.head);
    for (int row = 0; row < s.rows; ++row)
        for (int column = 0; column < s.columns; ++column)
        {
            const Screen::Position position{s.viewTop() + row, column};
            const auto cell = s.cell(position.line, column);
            if (cell.chars[0] == UINT32_MAX) continue; // continuation of the preceding wide cell
            const QRect bounds(column * s.width, row * s.height, s.width * qMax(1, int(cell.width)), s.height);
            const bool inverse = cell.attrs.reverse;
            const bool selected = position >= from && position < to;
            painter.fillRect(bounds, selected ? palette().color(QPalette::Highlight) : color(s.screen, inverse ? cell.fg : cell.bg));
            painter.setPen(selected ? palette().color(QPalette::HighlightedText) : color(s.screen, inverse ? cell.bg : cell.fg));
            QFont face = font();
            face.setBold(cell.attrs.bold);
            face.setItalic(cell.attrs.italic);
            face.setUnderline(cell.attrs.underline);
            painter.setFont(face);
            painter.drawText(bounds, Qt::AlignVCenter | Qt::AlignLeft, cellText(cell));
        }
    VTermPos cursor;
    vterm_state_get_cursorpos(s.state, &cursor);
    if (hasFocus() && s.cursorVisible)
    {
        painter.setPen(lightTheme() ? Qt::black : Qt::white);
        painter.drawRect(QRect(cursor.col * s.width, (cursor.row + s.scrolled) * s.height, s.width - 1, s.height - 1));
    }
}

QString WindowsTerminal::screenText() const
{
    const auto &s = *m_screen;
    return s.text({s.viewTop(), 0}, {s.viewTop() + s.rows - 1, s.columns});
}

QString WindowsTerminal::selectedText() const
{
    const auto [from, to] = std::minmax(m_screen->anchor, m_screen->head);
    return from == to ? QString() : m_screen->text(from, to);
}

void WindowsTerminal::scrollBy(int lines)
{
    auto &s = *m_screen;
    s.scrolled = qBound(0, s.scrolled + lines, s.alternate ? 0 : int(s.history.size()));
    update();
}

void WindowsTerminal::paste(const QString &text, bool ask)
{
    if (text.size() > bufferLimit / 4) return;
    auto &s = *m_screen;
    QString content = text;
    content.replace("\r\n", "\n").replace('\r', '\n');
    const qint64 before = s.sent;
    vterm_keyboard_start_paste(s.term);
    // libvterm marks the paste only if the agent asked for it. Otherwise each line break acts as Enter.
    if (s.sent == before && content.contains('\n'))
    {
        if (!ask) content.replace('\n', ' ');
        else
        {
            const QPointer<WindowsTerminal> alive = this; // the agent may exit while the question is open
            if (QMessageBox::question(window(), "Paste several lines", "The program may run each pasted line. Paste them anyway?",
                    QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes || !alive) return;
        }
    }
    for (char32_t c : content.toUcs4())
    {
        if (c == '\n') vterm_keyboard_key(s.term, VTERM_KEY_ENTER, VTERM_MOD_NONE);
        else if (c == '\t') vterm_keyboard_key(s.term, VTERM_KEY_TAB, VTERM_MOD_NONE);
        else if (c >= 32 && c != 127 && (c < 128 || c >= 160)) vterm_keyboard_unichar(s.term, c, VTERM_MOD_NONE);
    }
    vterm_keyboard_end_paste(s.term);
    scrollBy(-s.scrolled);
}

void WindowsTerminal::wheelEvent(QWheelEvent *event)
{
    m_wheel += event->angleDelta().y();
    const int lines = m_wheel * 3 / 120;
    m_wheel -= lines * 120 / 3;
    if (m_screen->alternate) // full-screen programs keep their own history
        for (int i = 0; i < qAbs(lines); ++i)
            vterm_keyboard_key(m_screen->term, lines > 0 ? VTERM_KEY_UP : VTERM_KEY_DOWN, VTERM_MOD_NONE);
    else scrollBy(lines);
    event->accept();
}

void WindowsTerminal::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) return;
    m_screen->anchor = {};
    m_screen->head = {};
    extendSelection(event->position());
    m_screen->anchor = m_screen->head;
}

void WindowsTerminal::mouseMoveEvent(QMouseEvent *event)
{
    if (!(event->buttons() & Qt::LeftButton)) return;
    if (event->position().y() < 0) scrollBy(1);
    else if (event->position().y() >= height()) scrollBy(-1);
    extendSelection(event->position());
}

void WindowsTerminal::extendSelection(const QPointF &point)
{
    auto &s = *m_screen;
    s.head = {s.viewTop() + qBound(0, int(point.y()) / s.height, s.rows - 1), qBound(0, qRound(point.x() / s.width), s.columns)};
    update();
}

void WindowsTerminal::inputMethodEvent(QInputMethodEvent *event)
{
    scrollBy(-m_screen->scrolled);
    for (char32_t c : event->commitString().toUcs4()) vterm_keyboard_unichar(m_screen->term, c, VTERM_MOD_NONE);
}

bool WindowsTerminal::event(QEvent *event)
{
    if (event->type() == QEvent::ShortcutOverride)
    {
        event->accept();
        return true;
    }
    if (event->type() == QEvent::KeyPress)
    {
        keyPressEvent(static_cast<QKeyEvent *>(event));
        return true;
    }
    if (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut) update();
    return QWidget::event(event);
}

void WindowsTerminal::keyPressEvent(QKeyEvent *event)
{
    if (event->matches(QKeySequence::Paste))
    {
        paste(QGuiApplication::clipboard()->text(), true);
        return;
    }
    const QString selection = selectedText();
    const bool copyKey = event->key() == Qt::Key_C;
    if ((copyKey && event->modifiers() == (Qt::ControlModifier | Qt::ShiftModifier))
        || (copyKey && event->modifiers() == Qt::ControlModifier && !selection.isEmpty()))
    {
        QGuiApplication::clipboard()->setText(selection.isEmpty() ? screenText() : selection);
        m_screen->anchor = m_screen->head; // the next Ctrl+C interrupts the agent
        update();
        return;
    }
    if (event->modifiers() == Qt::ShiftModifier && (event->key() == Qt::Key_PageUp || event->key() == Qt::Key_PageDown))
    {
        scrollBy(event->key() == Qt::Key_PageUp ? m_screen->rows - 1 : 1 - m_screen->rows);
        return;
    }
    if (!event->text().isEmpty()) scrollBy(-m_screen->scrolled);
    const auto qt = event->modifiers();
    auto mods = VTermModifier((qt.testFlag(Qt::ControlModifier) ? VTERM_MOD_CTRL : 0)
                               | (qt.testFlag(Qt::AltModifier) ? VTERM_MOD_ALT : 0)
                               | (qt.testFlag(Qt::ShiftModifier) ? VTERM_MOD_SHIFT : 0));
    static const QHash<int, VTermKey> keys = {
        {Qt::Key_Return, VTERM_KEY_ENTER}, {Qt::Key_Enter, VTERM_KEY_ENTER},
        {Qt::Key_Tab, VTERM_KEY_TAB}, {Qt::Key_Backtab, VTERM_KEY_TAB}, {Qt::Key_Backspace, VTERM_KEY_BACKSPACE},
        {Qt::Key_Escape, VTERM_KEY_ESCAPE}, {Qt::Key_Up, VTERM_KEY_UP}, {Qt::Key_Down, VTERM_KEY_DOWN},
        {Qt::Key_Left, VTERM_KEY_LEFT}, {Qt::Key_Right, VTERM_KEY_RIGHT}, {Qt::Key_Delete, VTERM_KEY_DEL},
        {Qt::Key_Insert, VTERM_KEY_INS}, {Qt::Key_Home, VTERM_KEY_HOME}, {Qt::Key_End, VTERM_KEY_END},
        {Qt::Key_PageUp, VTERM_KEY_PAGEUP}, {Qt::Key_PageDown, VTERM_KEY_PAGEDOWN}
    };
    if (keys.contains(event->key())) vterm_keyboard_key(m_screen->term, keys.value(event->key()), mods);
    else if (event->key() >= Qt::Key_F1 && event->key() <= Qt::Key_F12)
        vterm_keyboard_key(m_screen->term, VTermKey(VTERM_KEY_FUNCTION(event->key() - Qt::Key_F1 + 1)), mods);
    else if (qt.testFlag(Qt::ControlModifier) && !qt.testFlag(Qt::AltModifier)
             && event->key() >= Qt::Key_A && event->key() <= Qt::Key_Z)
        vterm_keyboard_unichar(m_screen->term, 'a' + event->key() - Qt::Key_A, mods);
    else
        for (char32_t c : event->text().toUcs4()) vterm_keyboard_unichar(m_screen->term, c, VTermModifier(mods & VTERM_MOD_ALT));
}
