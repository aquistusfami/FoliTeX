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
#include <QPainter>
#include <QProcessEnvironment>
#include <QTimer>
#include <array>
#include <condition_variable>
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
    bool cursorVisible = true;
    ~Screen() { vterm_free(term); }
};

WindowsTerminal::WindowsTerminal(QWidget *parent)
    : QWidget(parent), m_screen(std::make_unique<Screen>()), m_session(std::make_shared<Session>())
{
    setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_InputMethodEnabled);
    vterm_set_utf8(m_screen->term, 1);
    vterm_screen_enable_altscreen(m_screen->screen, 1);
    static const VTermScreenCallbacks callbacks = []
    {
        VTermScreenCallbacks c{};
        c.settermprop = [](VTermProp prop, VTermValue *value, void *data)
        {
            if (prop == VTERM_PROP_CURSORVISIBLE)
                static_cast<Screen *>(data)->cursorVisible = value->boolean;
            return 1;
        };
        return c;
    }();
    vterm_screen_set_callbacks(m_screen->screen, &callbacks, m_screen.get());
    auto foreground = lightTheme() ? 32 : 224;
    auto background = lightTheme() ? 255 : 26;
    VTermColor fg, bg;
    vterm_color_rgb(&fg, foreground, foreground, foreground);
    vterm_color_rgb(&bg, background, background, background);
    vterm_state_set_default_colors(m_screen->state, &fg, &bg);
    vterm_screen_reset(m_screen->screen, 1);
    vterm_output_set_callback(m_screen->term, [](const char *bytes, size_t count, void *data)
    {
        static_cast<Session *>(data)->queue(bytes, count);
    }, m_session.get());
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
    painter.fillRect(rect(), lightTheme() ? Qt::white : QColor(26, 26, 26));
    const auto &s = *m_screen;
    for (int row = 0; row < s.rows; ++row)
        for (int column = 0; column < s.columns; ++column)
        {
            VTermScreenCell cell{};
            if (!vterm_screen_get_cell(s.screen, {row, column}, &cell)) continue;
            if (cell.chars[0] == UINT32_MAX) continue; // continuation of the preceding wide cell
            const QRect bounds(column * s.width, row * s.height, s.width * qMax(1, int(cell.width)), s.height);
            const bool inverse = cell.attrs.reverse;
            painter.fillRect(bounds, color(s.screen, inverse ? cell.fg : cell.bg));
            painter.setPen(color(s.screen, inverse ? cell.bg : cell.fg));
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
        painter.drawRect(QRect(cursor.col * s.width, cursor.row * s.height, s.width - 1, s.height - 1));
    }
}

QString WindowsTerminal::screenText() const
{
    QString text;
    const auto &s = *m_screen;
    for (int row = 0; row < s.rows; ++row)
    {
        for (int column = 0; column < s.columns; ++column)
        {
            VTermScreenCell cell{};
            if (vterm_screen_get_cell(s.screen, {row, column}, &cell)) text += cellText(cell);
        }
        text += '\n';
    }
    return text;
}

void WindowsTerminal::paste(const QString &text)
{
    if (text.size() > bufferLimit / 4) return;
    vterm_keyboard_start_paste(m_screen->term);
    for (char32_t c : text.toUcs4())
        if (c >= 32 && c != 127 && (c < 128 || c >= 160)) vterm_keyboard_unichar(m_screen->term, c, VTERM_MOD_NONE);
    vterm_keyboard_end_paste(m_screen->term);
}

void WindowsTerminal::inputMethodEvent(QInputMethodEvent *event)
{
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
        paste(QGuiApplication::clipboard()->text());
        return;
    }
    if (event->key() == Qt::Key_C && event->modifiers() == (Qt::ControlModifier | Qt::ShiftModifier))
    {
        QGuiApplication::clipboard()->setText(screenText());
        return;
    }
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
