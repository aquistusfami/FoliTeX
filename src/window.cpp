#include "window.h"
#include "agent.h"
#include "gitpanel.h"
#include "live.h"
#include "palette.h"
#include <QApplication>
#include <QFileDialog>
#include <QMessageBox>
#include <QFileInfo>
#include <QSaveFile>
#include <QCryptographicHash>
#include <QTextStream>
#include <QRegularExpression>
#include <QMenu>
#include <QMenuBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QCheckBox>
#include <QLineEdit>
#include <QShortcut>
#include <QCloseEvent>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QWheelEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStandardPaths>
#include <QDir>
#include <QDateTime>
#include <QSignalBlocker>
#include <QSet>
#include <QStringDecoder>
#include <QInputDialog>
#include <QStatusBar>
#include <QTabBar>
#include <QTreeWidget>
#include <QHeaderView>
#include <QTreeView>
#include <QFileSystemModel>
#include <QGuiApplication>
#include <QClipboard>
#include <QStyledItemDelegate>
#include <QUrl>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDirIterator>
#include <QElapsedTimer>
#include <memory>
#include <QHelpEvent>
#include <QToolTip>
#include <QFontComboBox>
#include <QFormLayout>
#include <QDialog>
#include <QAbstractFileIconProvider>
#include <QSettings>
#include <QStackedWidget>
#include <QImageReader>
#include <QBuffer>
#include <QScrollBar>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif
#ifdef Q_OS_UNIX
#include <unistd.h>
#include <signal.h>
#endif

static QString decodeSource(const QByteArray &bytes, QString &text);

static bool isTypst(const QString &path)
{
    return path.endsWith(".typ", Qt::CaseInsensitive);
}

#ifdef Q_OS_WIN
struct BuildRunner::WindowsBuildJob
{
    HANDLE job = nullptr;
    std::unique_ptr<char[]> attributeStorage;
    LPPROC_THREAD_ATTRIBUTE_LIST attributes = nullptr;
    STARTUPINFOEXW startup{};

    bool initialize()
    {
        // A job with no security attributes has a non-inheritable handle.
        job = CreateJobObjectW(nullptr, nullptr);
        if (!job) return false;
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits))) return false;

        SIZE_T size = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
        if (size == 0) return false;
        attributeStorage = std::make_unique<char[]>(size);
        auto *list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attributeStorage.get());
        if (!InitializeProcThreadAttributeList(list, 1, 0, &size)) return false;
        attributes = list;
        return UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_JOB_LIST,
                                         &job, sizeof(job), nullptr, nullptr);
    }

    ~WindowsBuildJob()
    {
        if (attributes) DeleteProcThreadAttributeList(attributes);
        if (job) CloseHandle(job);
    }
};
#endif

BuildRunner::BuildRunner(QObject *parent) : QObject(parent)
{
    m_process.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_process, &QProcess::started, this, [this] { if (m_cancelRequested) stop(); });
#ifdef Q_OS_UNIX
    m_process.setChildProcessModifier([] { ::setsid(); });
#elif defined(Q_OS_WIN)
    m_process.setCreateProcessArgumentsModifier([this](QProcess::CreateProcessArguments *args)
    {
        // Qt supplies the stdio handles. Add a job at process creation, before
        // the compiler can spawn descendants, and let Qt manage the pipes.
        auto &startup = m_buildJob->startup;
        startup.StartupInfo = *args->startupInfo;
        startup.StartupInfo.cb = sizeof(startup);
        startup.lpAttributeList = m_buildJob->attributes;
        args->startupInfo = &startup.StartupInfo;
        args->flags |= EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW;
    });
#endif
    connect(&m_process, &QProcess::readyRead, this, [this] { emit output(QString::fromLocal8Bit(m_process.readAll())); });
    connect(&m_process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, [this](int exit, QProcess::ExitStatus status)
    {
#ifdef Q_OS_WIN
        m_buildJob.reset();
#endif
        const QString pdf = m_pdf;
        const bool success = status == QProcess::NormalExit && exit == 0 && QFileInfo::exists(pdf);
        emit output(QString::fromLocal8Bit(m_process.readAll()));
        emit finished(success, pdf);
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error)
    {
        if (error != QProcess::FailedToStart) return;
#ifdef Q_OS_WIN
        m_buildJob.reset();
#endif
        const QString pdf = m_pdf;
        emit output("Cannot start " + m_process.program() + ": " + m_process.errorString());
        emit finished(false, pdf);
    });
}

#ifndef Q_OS_WIN
static quint64 processStartTime(qint64 pid)
{
#ifdef Q_OS_UNIX
    QFile stat(QString("/proc/%1/stat").arg(pid));
    if (!stat.open(QIODevice::ReadOnly)) return 0;
    QByteArray text = stat.readAll();
    auto fields = text.mid(text.lastIndexOf(')') + 2).split(' ');
    return fields.size() > 19 ? fields[19].toULongLong() : 0;
#else
    Q_UNUSED(pid);
    return 0;
#endif
}

void BuildRunner::finishCancellation(qint64 pid)
{
    if (pid <= 0 || !m_cancelGroups.contains(pid)) return;
    quint64 originalStart = m_cancelGroups.take(pid);
#ifdef Q_OS_UNIX
    quint64 currentStart = processStartTime(pid);
    // An exited leader may leave compiler children alive. A reused leader PID is not ours.
    if (currentStart && currentStart != originalStart) return;
    ::kill(-pid_t(pid), SIGKILL);
#else
    Q_UNUSED(originalStart);
    if (running() && m_process.processId() == pid) m_process.kill();
#endif
}
#endif

BuildRunner::~BuildRunner()
{
#ifdef Q_OS_WIN
    m_buildJob.reset();
#else
    if (running() && m_process.processId() > 0)
        m_cancelGroups.insert(m_process.processId(), processStartTime(m_process.processId()));
    for (qint64 pid : m_cancelGroups.keys()) finishCancellation(pid);
#endif
    if (running()) m_process.waitForFinished(1000);
}

QString BuildRunner::rootFile(const QString &source)
{
    QString root = QFileInfo(source).absoluteFilePath();
    if (isTypst(root)) return QFileInfo(root).isFile() ? root : QString();
    QSet<QString> visited;
    for (int depth = 0; depth < 12; ++depth)
    {
        if (visited.contains(root)) return {};
        visited.insert(root);
        QFile file(root);
        if (!file.open(QIODevice::ReadOnly)) return {};
        QString head = QString::fromUtf8(file.read(16384));
        static const QRegularExpression magic(R"(^\s*%\s*!\s*TeX\s+root\s*=\s*(.+?)\s*$)",
            QRegularExpression::CaseInsensitiveOption | QRegularExpression::MultilineOption);
        auto match = magic.match(head);
        if (match.hasMatch())
        {
            root = QDir(QFileInfo(root).absolutePath()).absoluteFilePath(match.captured(1).trimmed());
            root = QDir::cleanPath(root);
            if (leavesServer(root, source)) return {};
            continue;
        }
        static const QRegularExpression documentClass(R"(^[^%\n]*\\documentclass\b)", QRegularExpression::MultilineOption);
        if (documentClass.match(head).hasMatch()) return root;
        // No magic comment and not a document: follow the file that \input/\include/\subfile's it, like Overleaf.
        QString includer = includingFile(root);
        if (includer.isEmpty()) return root;
        root = includer;
    }
    return {};
}

QString BuildRunner::magicProgram(const QString &root)
{
    if (root.isEmpty()) return {};
    QFile file(root);
    if (!file.open(QIODevice::ReadOnly)) return {};
    static const QRegularExpression magic(
        R"(^\s*%\s*!\s*(?:(?:TeX\s+)?TS-program|TeX\s+program)\s*=\s*(\S+)\s*$)",
        QRegularExpression::CaseInsensitiveOption);
    for (int line = 0; line < 20 && !file.atEnd(); ++line)
    {
        QString text = QString::fromUtf8(file.readLine(4096));
        if (line == 0 && text.startsWith(QChar(0xFEFF))) text.remove(0, 1);
        auto match = magic.match(text);
        if (!match.hasMatch()) continue;
        const QString value = match.captured(1).toLower();
        if (value == "pdflatex") return "pdfLaTeX";
        if (value == "lualatex") return "LuaLaTeX";
        if (value == "xelatex") return "XeLaTeX";
    }
    return {};
}

QString BuildRunner::includingFile(const QString &path)
{
    // shortcut: only the file's folder and 4 ancestors are searched; \import and deeper layouts need a magic comment.
    QFileInfo info(path);
    const QString suffix = info.suffix().toLower();
    QStringList folders{info.absolutePath()};
    QDir parent = info.absoluteDir();
    for (int up = 0; up < 4 && parent.cdUp(); ++up) folders << parent.absolutePath();
    static const QRegularExpression comment(R"((?<!\\)%[^\n]*)");
    static const QRegularExpression include(
        R"(\\(?:input|include|subfile|bibliography|addbibresource|usepackage)\s*(?:\[[^\]]*\])?\{([^{}]+)\})");
    for (const QString &folder : folders)
    {
        QDir dir(folder);
        for (const QString &name : dir.entryList({"*.tex"}, QDir::Files, QDir::Name))
        {
            QString candidate = dir.absoluteFilePath(name);
            if (candidate == info.absoluteFilePath()) continue;
            QFile file(candidate);
            if (!file.open(QIODevice::ReadOnly)) continue;
            QString text = QString::fromUtf8(file.read(1 << 20)).remove(comment);
            for (auto it = include.globalMatch(text); it.hasNext();)
            {
                for (QString argument : it.next().captured(1).split(',', Qt::SkipEmptyParts))
                {
                    argument = argument.trimmed();
                    if (argument.isEmpty()) continue;
                    if (QFileInfo(argument).suffix().isEmpty())
                    {
                        if (suffix == "bib") argument += ".bib";
                        else if (suffix == "sty") argument += ".sty";
                        else argument += ".tex";
                    }
                    // Nested inputs resolve against the (still unknown) root folder, so try every searched folder.
                    for (const QString &base : QStringList{folder} + folders)
                        if (QDir::cleanPath(QDir(base).absoluteFilePath(argument)) == info.absoluteFilePath()) return candidate;
                }
            }
        }
    }
    return {};
}

QString BuildRunner::pdfPath(const QString &source)
{
    QFileInfo info(source);
    return info.absolutePath() + "/.folitex-build/" + (isTypst(source) ? info.fileName() : info.completeBaseName()) + ".pdf";
}

QList<Problem> BuildRunner::parseLog(const QString &log, const QString &directory)
{
    static const QRegularExpression error(R"(^(\.{0,2}/[^:]*|[^:\s]+\.(?:tex|ltx|sty|cls|bbl)):(\d+): (.*)$)");
    static const QRegularExpression context(R"(^l\.\d+ (.*)$)");
    static const QRegularExpression warning(R"(^(?:LaTeX|Package (\S+)|Class (\S+)) Warning: (.*)$)");
    static const QRegularExpression inputLine(R"(on input line (\d+))");
    static const QRegularExpression box(R"(^((?:Over|Under)full \\[hv]box \([^)]*\))(?:.*? lines? (\d+))?)");
    static const QRegularExpression fileEnd(R"(\.[A-Za-z0-9]+(?=[\s()]|$))");
    QString base = QDir(directory).absolutePath() + '/';
    // "(" + path in the log opens a file and ")" closes it; other parentheses are pushed as "".
    QStringList files;
    QString root;
    auto current = [&]
    {
        for (auto it = files.crbegin(); it != files.crend(); ++it)
            if (it->startsWith(base)) return *it; // packages report against the document that loads them
        return root;
    };
    QList<Problem> problems;
    auto add = [&](const Problem &problem)
    {
        for (const auto &known : problems)
            if (known.file == problem.file && known.line == problem.line && known.message == problem.message) return;
        if (!problem.file.isEmpty()) problems << problem;
    };
    const QStringList lines = log.split('\n');
    for (int i = 0; i < lines.size(); ++i)
    {
        const QString text = lines[i].trimmed();
        QRegularExpressionMatch match;
        if ((match = error.match(text)).hasMatch())
        {
            Problem problem{QDir::cleanPath(QDir(directory).absoluteFilePath(match.captured(1))), match.captured(2).toInt(), true, match.captured(3).trimmed()};
            // An error inside a package (e.g. a bad option while geometry.sty loads) is reported in
            // the system file; it belongs to the project file that loaded it.
            if (!problem.file.startsWith(base))
                problem = {current(), 0, true, QFileInfo(problem.file).fileName() + ": " + problem.message};
            // TeX shows the offending source on the "l.<line>" line that follows.
            for (int j = i + 1; j < lines.size() && j <= i + 40 && !error.match(lines[j]).hasMatch(); ++j)
                if (auto source = context.match(lines[j]); source.hasMatch())
                {
                    if (QString code = source.captured(1).trimmed(); !code.isEmpty()) problem.message += "  " + code;
                    break;
                }
            add(problem);
        }
        else if ((match = warning.match(text)).hasMatch())
        {
            QString package = match.hasCaptured(1) ? match.captured(1) : match.captured(2);
            QString message = match.captured(3);
            // Package warnings continue on lines that start with "(package)".
            while (!package.isEmpty() && i + 1 < lines.size() && lines[i + 1].startsWith('(' + package + ')'))
                message += ' ' + lines[++i].mid(package.size() + 2).trimmed();
            auto at = inputLine.match(message);
            add({current(), at.hasMatch() ? at.captured(1).toInt() : 0, false, (package.isEmpty() ? "" : package + ": ") + message.simplified()});
        }
        else if ((match = box.match(text)).hasMatch())
            add({current(), match.captured(2).toInt(), false, match.captured(1)});
        for (int at = 0; at < text.size(); ++at)
        {
            if (text[at] == ')' && !files.isEmpty()) files.removeLast();
            if (text[at] != '(') continue;
            int end = at + 1;
            while (end < text.size() && !text[end].isSpace() && text[end] != '(' && text[end] != ')') ++end;
            QString name = text.mid(at + 1, end - at - 1);
            QString path = name.isEmpty() ? QString() : QDir::cleanPath(QDir(directory).absoluteFilePath(name));
            bool file = !path.isEmpty() && QFileInfo(path).isFile();
            // TeX leaves spaces and parentheses in file markers unquoted.
            if (!file)
                for (auto ends = fileEnd.globalMatch(text, end); ends.hasNext();)
                {
                    int candidateEnd = int(ends.next().capturedEnd());
                    QString candidate = QDir::cleanPath(QDir(directory).absoluteFilePath(text.mid(at + 1, candidateEnd - at - 1)));
                    if (!QFileInfo(candidate).isFile()) continue;
                    path = candidate;
                    end = candidateEnd;
                    file = true;
                    break;
                }
            files << (file ? path : QString());
            if (file && root.isEmpty() && path.startsWith(base)) root = path;
            if (file) at = end - 1;
        }
    }
    return problems;
}

static void prepareBuildSubdirs(const QString &root, const QDir &projectDir, const QDir &buildDir)
{
    static const QRegularExpression comment(R"((?<!\\)%[^\n]*)");
    static const QRegularExpression include(R"(\\(?:include|input|subfile)\s*\{([^{}]+)\})");
    QSet<QString> visited;
    QStringList queue{QDir::cleanPath(root)};
    for (int qi = 0; qi < queue.size() && visited.size() < 512; ++qi)
    {
        const QString filePath = queue[qi];
        if (visited.contains(filePath)) continue;
        visited.insert(filePath);
        QFile file(filePath);
        if (!file.open(QIODevice::ReadOnly)) continue;
        QString text = QString::fromUtf8(file.read(1 << 20)).remove(comment);
        for (auto it = include.globalMatch(text); it.hasNext();)
        {
            QString arg = it.next().captured(1).trimmed();
            if (arg.size() >= 2 && arg.startsWith('"') && arg.endsWith('"')) arg = arg.mid(1, arg.size() - 2).trimmed();
            if (arg.isEmpty()) continue;
            QString target = arg;
            if (QFileInfo(target).suffix().isEmpty()) target += ".tex";
            QString resolved = QDir::cleanPath(projectDir.absoluteFilePath(target));
            if (!QFileInfo::exists(resolved))
            {
                QString relative = QDir::cleanPath(QDir(QFileInfo(filePath).absolutePath()).absoluteFilePath(target));
                if (QFileInfo::exists(relative)) resolved = relative;
            }
            const QString relDir = QDir::cleanPath(projectDir.relativeFilePath(QFileInfo(resolved).absolutePath()));
            if (!relDir.isEmpty() && relDir != "." && !relDir.startsWith("..") && !QDir::isAbsolutePath(relDir))
                buildDir.mkpath(relDir);
            if (!visited.contains(resolved) && QFileInfo(resolved).isFile())
                queue << resolved;
        }
    }
}

bool BuildRunner::start(const QString &source, const QString &engine)
{
    if (running()) return false;
#ifdef Q_OS_WIN
    if (m_buildJob) return false;
#endif
    m_cancelRequested = false;
    QString root = rootFile(source);
    if (root.isEmpty())
    {
        emit output("Root file not found, or TeX root directives form a cycle.");
        emit finished(false, {});
        return false;
    }
    m_pdf = pdfPath(root);
    m_process.setWorkingDirectory(QFileInfo(root).absolutePath());
    // Ensure subdirectories referenced by \include/\input/\subfile exist in .folitex-build so aux files succeed.
    QDir projectDir(QFileInfo(root).absolutePath());
    QDir buildDir(projectDir.filePath(".folitex-build"));
    buildDir.mkpath(".");
    if (isTypst(root))
    {
        QString compiler = QStandardPaths::findExecutable("typst");
        if (compiler.isEmpty()) compiler = QStandardPaths::findExecutable("typst", {QDir::homePath() + "/.local/bin"});
        return startCompiler(compiler.isEmpty() ? findProgram("typst") : compiler,
            {"compile", "--diagnostic-format", "short", "./" + QFileInfo(root).fileName(), m_pdf});
    }
    prepareBuildSubdirs(root, projectDir, buildDir);
    // Unwrapped log lines (TeX folds at 79 characters by default), so messages parse whole.
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert("max_print_line", "10000");
    environment.insert("error_line", "254");
    environment.insert("half_error_line", "238");
    m_process.setProcessEnvironment(environment);
    const QString magic = magicProgram(root);
    const QString effective = magic.isEmpty() ? engine : magic;
    QString flag = effective == "LuaLaTeX" ? "-lualatex" : effective == "XeLaTeX" ? "-xelatex" : "-pdf";
    // Light PDF compression: images that cannot be copied as-is (e.g. PNGs with alpha) are
    // re-deflated on every run, at level 9 by default. Level 1 cut a screenshot-heavy report
    // from 3.0 s to 1.2 s per rebuild for ~12 % more PDF size; documents may still set their own.
    QString compression = effective == "LuaLaTeX" ? R"(\pdfvariable compresslevel=1)"
                        : effective == "XeLaTeX" ? R"(\special{dvipdfmx:config z 1})" : R"(\pdfcompresslevel=1)";
    // Arguments are passed directly, so spaces, Unicode and shell metacharacters stay filenames.
    return startCompiler(findProgram("latexmk"), {flag, "-interaction=nonstopmode", "-file-line-error", "-synctex=1", "-usepretex=" + compression,
        "-outdir=.folitex-build", "./" + QFileInfo(root).fileName()});
}

bool BuildRunner::startCompiler(const QString &program, const QStringList &arguments)
{
#ifdef Q_OS_WIN
    auto job = std::make_unique<WindowsBuildJob>();
    if (!job->initialize())
    {
        const DWORD error = GetLastError();
        const QString pdf = m_pdf;
        emit output(QString("Cannot start %1: could not set up the Windows compiler job (error %2).").arg(program).arg(error));
        emit finished(false, pdf);
        return false;
    }
    m_buildJob = std::move(job);
#endif
    m_process.start(program, arguments);
    return true;
}

void BuildRunner::stop()
{
    if (!running()) return;
    m_cancelRequested = true;
    if (m_process.state() == QProcess::Starting) return;
#ifdef Q_OS_WIN
    m_buildJob.reset();
#else
    qint64 pid = m_process.processId();
    if (pid <= 0) return;
    m_cancelGroups.insert(pid, processStartTime(pid));
#ifdef Q_OS_UNIX
    if (pid > 0) ::kill(-pid_t(pid), SIGTERM);
#else
    m_process.terminate();
#endif
    QTimer::singleShot(1500, this, [this, pid] { finishCancellation(pid); });
#endif
}

// Renders an SVG icon whose strokes use currentColor; 3x density stays sharp at fractional scales.
static QPixmap svgPixmap(const char *svg, const char *color, int size);

// A stroked 16-unit path as a button's face, replacing its text: the same drawn icons as the panel header.
static void setGlyph(QAbstractButton *button, const char *path)
{
    const QByteArray svg = QByteArray(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.3" stroke-linecap="round" stroke-linejoin="round"><path d=")") + path + R"("/></svg>)";
    button->setText({});
    button->setIcon(QIcon(svgPixmap(svg.constData(), "#BEC9C6", 14)));
    button->setIconSize(QSize(14, 14));
}

static QPixmap svgPixmap(const char *svg, const char *color, int size)
{
    QByteArray data = themed(QString::fromUtf8(svg).replace("currentColor", color)).toUtf8();
    QBuffer buffer(&data);
    QImageReader reader(&buffer, "svg");
    reader.setScaledSize(QSize(size * 3, size * 3));
    QPixmap pixmap = QPixmap::fromImage(reader.read());
    pixmap.setDevicePixelRatio(3);
    return pixmap;
}

// Build state beside the counts: a red circle with the error count, a green tick after a clean build.
static void styleProblemCounters(QToolButton *errorCount, QToolButton *warningCount, bool built, bool succeeded = false)
{
    static const char *errorSvg = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.3"><circle cx="8" cy="8" r="6"/><path d="M5.8 5.8l4.4 4.4m0-4.4l-4.4 4.4"/></svg>)";
    static const char *cleanSvg = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16"><circle cx="8" cy="8" r="6.5" fill="currentColor"/><path d="M5.2 8.2l1.9 1.9 3.8-4.2" fill="none" stroke="#0E1514" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"/></svg>)";
    const bool clean = built && succeeded && errorCount->text() == "0";
    static const char *warningSvg = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.3" stroke-linejoin="round"><path d="M8 2.2l6.2 11H1.8z"/><path d="M8 6.5v3.2m0 1.6v.1"/></svg>)";
    const QByteArray mutedHex = themeColor("#899391").name().toUtf8(); // outline: inactive until a build
    const QByteArray errHex = built ? themeColor("#FFB4AB").name().toUtf8() : mutedHex;
    const QByteArray warnHex = built ? themeColor("#CCA700").name().toUtf8() : mutedHex;
    const QByteArray okHex = themeColor("#3FB950").name().toUtf8();
    errorCount->setIcon(QIcon(svgPixmap(clean ? cleanSvg : errorSvg, clean ? okHex.constData() : errHex.constData(), 14)));
    warningCount->setIcon(QIcon(svgPixmap(warningSvg, warnHex.constData(), 14)));
    const QString style = built ? QString() : themed("color:#899391;");
    errorCount->setStyleSheet(style);
    warningCount->setStyleSheet(style);
    errorCount->setToolTip(built ? "Errors · F8" : "Build to check for problems");
    errorCount->setAccessibleName("Errors");
    warningCount->setAccessibleName("Warnings");
    warningCount->setToolTip(built ? "Warnings" : "Build to check for problems");
}

// Glyphs and colours in the style of VS Code's Seti icon theme (drawn for FoliTeX, not copied).
static QIcon fileIcon(const QString &fileName)
{
    static QHash<QString, QIcon> icons;
    QString suffix = QFileInfo(fileName).suffix().toLower();
    if (auto found = icons.constFind(suffix); found != icons.cend()) return *found;
    static const char *tex = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16"><path d="M3 3.5h10v2.2H9.2V13H6.8V5.7H3z" fill="currentColor"/></svg>)";
    static const char *bib = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16"><path d="M4 2.5h8v9H5.6A1.6 1.6 0 0 0 4 13.1zM5.6 12.3H12v1.2H5.6a.6.6 0 0 1 0-1.2z" fill="currentColor"/></svg>)";
    static const char *style = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="currentColor"><rect x="2.5" y="4" width="11" height="1.4" rx=".7"/><rect x="2.5" y="7.3" width="11" height="1.4" rx=".7"/><rect x="2.5" y="10.6" width="11" height="1.4" rx=".7"/><circle cx="5.5" cy="4.7" r="1.7"/><circle cx="10.5" cy="8" r="1.7"/><circle cx="7" cy="11.3" r="1.7"/></svg>)";
    static const char *pdf = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16"><path d="M4 2h5.5L12.5 5v9H4z" fill="none" stroke="currentColor" stroke-width="1.3" stroke-linejoin="round"/><path d="M6 8.5h4.5M6 11h3" stroke="currentColor" stroke-width="1.3"/></svg>)";
    static const char *image = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16"><rect x="2.5" y="3.5" width="11" height="9" rx="1" fill="none" stroke="currentColor" stroke-width="1.3"/><path d="M3.5 11.5l3-3.5 2.2 2.3 1.6-1.5 2.2 2.7z" fill="currentColor"/></svg>)";
    static const char *other = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" stroke="currentColor" stroke-width="1.4" stroke-linecap="round"><path d="M3.5 5h9M3.5 8h9M3.5 11h6"/></svg>)";
    static const QHash<QString, std::pair<const char *, const char *>> kinds = {
        {"tex", {tex, "#8DC149"}}, {"ltx", {tex, "#8DC149"}}, {"typ", {tex, "#79BFD6"}}, {"bib", {bib, "#CBCB41"}},
        {"sty", {style, "#A074C4"}}, {"cls", {style, "#A074C4"}}, {"pdf", {pdf, "#CC3E44"}},
        {"png", {image, "#A074C4"}}, {"jpg", {image, "#A074C4"}}, {"jpeg", {image, "#A074C4"}}, {"svg", {image, "#A074C4"}}};
    auto [svg, color] = kinds.value(suffix, {other, "#899391"});
    QIcon icon(svgPixmap(svg, color, 16));
    icons.insert(suffix, icon);
    return icon;
}

namespace
{
// No folder icons, only chevrons, like VS Code's explorer.
class FileIconProvider : public QAbstractFileIconProvider
{
public:
    QIcon icon(IconType) const override { return {}; }
    QIcon icon(const QFileInfo &info) const override { return info.isDir() ? QIcon() : fileIcon(info.fileName()); }
};
}

Window::Window() : m_runner(this)
{
    setWindowTitle("FoliTeX");
    resize(1280, 820);
    setMinimumSize(640, 420);
    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    m_topBar = new QWidget;
    m_topBar->setObjectName("topBar");
    m_topBar->setAttribute(Qt::WA_StyledBackground);
    auto *bar = new QHBoxLayout(m_topBar);
    bar->setContentsMargins(8, 2, 8, 0);
    auto *menuBar = new QMenuBar;
    m_menuBar = menuBar;
    menuBar->setNativeMenuBar(false);
    QMenu *menu = menuBar->addMenu("&File");
    auto add = [this, &menu](const QString &title, const QKeySequence &keys, auto handler)
    {
        auto *action = new QAction(title, menu);
        action->setShortcut(keys);
        connect(action, &QAction::triggered, this, handler);
        menu->addAction(action);
        addAction(action);
        return action;
    };
    auto focusedEditor = [this]() -> Editor *
    {
        auto *editor = currentEditor();
        return editor && (!m_viaShortcut || editor->hasFocus()) ? editor : nullptr;
    };
    auto insert = [focusedEditor](const QString &text) { return [focusedEditor, text] { if (auto *editor = focusedEditor()) editor->insertTemplate(text); }; };
    auto find = [this](bool backwards)
    {
        if (m_pdfFindBar->isVisible() && m_pdfPane->isAncestorOf(QApplication::focusWidget())) findInPdf(backwards);
        else findInEditor(backwards);
    };
    auto showFind = [this](bool replace)
    {
        // Ctrl+F inside the PDF pane searches the PDF, elsewhere the current source.
        if (!replace && m_pdfPane->isAncestorOf(QApplication::focusWidget()))
        {
            m_pdfFindBar->show();
            m_pdfFind->setFocus();
            m_pdfFind->selectAll();
            return;
        }
        auto *editor = currentEditor();
        if (!editor) return;
        if (editor->textCursor().hasSelection() && !editor->textCursor().selectedText().contains(QChar::ParagraphSeparator))
            m_find->setText(editor->textCursor().selectedText());
        m_replaceToggle->setChecked(replace);
        m_findBar->show();
        placeFind();
        updateFindCount();
        m_find->setFocus();
        m_find->selectAll();
    };
    add("New document", QKeySequence::New, [this] { newDocument(); });
    add("New Typst document", {}, [this]
    {
        auto *editor = newDocument();
        editor->setTypst(true);
        editor->insertPlainText("= Title\n\n");
        setTabTitle(editor);
    });
    auto *templates = m_templatesMenu = menu->addMenu("New from template");
    connect(templates, &QMenu::aboutToShow, this, [this, templates]
    {
        templates->clear();
        for (const auto &[name, text] : builtinTemplates())
            templates->addAction(name, this, [this, text] { newFromTemplate(text); });
        const auto mine = QDir(templatesFolder()).entryInfoList({"*.tex"}, QDir::Files, QDir::Name);
        if (!mine.isEmpty()) templates->addSeparator();
        for (const auto &info : mine)
            templates->addAction(info.completeBaseName(), this, [this, path = info.absoluteFilePath()]
            {
                QFile file(path);
                if (file.open(QIODevice::ReadOnly)) newFromTemplate(QString::fromUtf8(file.readAll()));
            });
        templates->addSeparator();
        templates->addAction("Open templates folder", this, [] 
        {
            QDir().mkpath(templatesFolder());
            QDesktopServices::openUrl(QUrl::fromLocalFile(templatesFolder()));
        });
    });
    templates->addAction("Article")->setVisible(false); // a submenu with no actions never opens
    add("Open file…", QKeySequence::Open, [this]
    {
        QString path = QFileDialog::getOpenFileName(this, "Open document", m_workspace, "TeX / Typst / PDF (*.tex *.typ *.bib *.sty *.cls *.pdf);;All files (*)");
        if (path.isEmpty()) return;
        if (path.endsWith(".pdf", Qt::CaseInsensitive)) openPdf(path); else openSource(path);
    });
    // Ctrl+Shift+E is \emph in TeXstudio, so the folder takes Ctrl+Alt+O (Ctrl+K opens the command palette).
    auto *openFolder = add("Open folder…", QKeySequence("Ctrl+Alt+O"), [this]
    {
        QString directory = QFileDialog::getExistingDirectory(this, "Open folder", m_workspace);
        if (directory.isEmpty()) return;
        openWorkspace(directory);
        QSettings().setValue("workspace", m_workspace);
        addRecent(m_workspace);
    });
    add("Import Overleaf ZIP…", {}, [this] { importZip(); });
    auto *recent = menu->addMenu("Open recent");
    recent->addAction("No recent files")->setEnabled(false);
    connect(recent, &QMenu::aboutToShow, this, [this, recent]
    {
        recent->clear();
        for (const auto &path : m_recent)
            recent->addAction(QDir::toNativeSeparators(path), this, [this, path] { openRecent(path); });
        if (m_recent.isEmpty()) recent->addAction("No recent files")->setEnabled(false);
        else { recent->addSeparator(); recent->addAction("Clear recent", this, [this] { m_recent.clear(); }); }
    });
    menu->addSeparator();
    add("Save", QKeySequence::Save, [this]
    {
        if (save(currentEditor()) && m_buildOnSaveAction->isChecked() && !m_runner.running()) build();
    });
    add("Save as…", QKeySequence::SaveAs, [this] { save(currentEditor(), true); });
    add("Create checkpoint", QKeySequence("Ctrl+Alt+S"), [this]
    {
        auto *e = currentEditor();
        if (!e) return;
        QString path = e->property("path").toString();
        if (path.isEmpty()) { keepStatus("Save the file before creating a checkpoint"); return; }
        if (checkpoint(path, e->document()->toRawText().replace(QChar::ParagraphSeparator, '\n'), "Checkpoint"))
            keepStatus("Checkpoint created");
    });
    add("Local history…", QKeySequence("Ctrl+Alt+H"), [this] { showHistory(false); });
    add("Close file", QKeySequence::Close, [this] { closeTab(m_tabs->currentIndex()); });
    menu->addSeparator();
    add("Settings…", QKeySequence("Ctrl+,"), [this] { showSettings(); });
    menu = menuBar->addMenu("&Edit");
    add("Undo", QKeySequence::Undo, [focusedEditor] { if (auto *editor = focusedEditor()) editor->undoText(); });
    add("Redo", QKeySequence::Redo, [focusedEditor] { if (auto *editor = focusedEditor()) editor->redoText(); });
    menu->addSeparator();
    add("Find", QKeySequence::Find, [showFind] { showFind(false); });
    add("Replace", QKeySequence("Ctrl+H"), [showFind] { showFind(true); })->setShortcuts({QKeySequence("Ctrl+H"), QKeySequence("Ctrl+R")});
    add("Find next", QKeySequence("F3"), [find] { find(false); });
    add("Find previous", QKeySequence("Shift+F3"), [find] { find(true); });
    add("Go to line…", QKeySequence("Ctrl+G"), [this]
    {
        auto *editor = currentEditor(); if (!editor) return;
        bool ok = false;
        int line = QInputDialog::getInt(this, "Go to line", "Line:", editor->lineNumber(), 1,
            editor->document()->blockCount(), 1, &ok);
        if (ok) editor->goToLine(line);
    });
    add("Check spelling…", QKeySequence("F9"), [this] { checkSpelling(); });
    add("Review agent changes…", QKeySequence("Ctrl+Alt+D"), [this] { showHistory(true); });
    add("Find in files…", QKeySequence("Ctrl+Alt+F"), [this]
    {
        if (!currentEditor()) return;
        QString query = QInputDialog::getText(this, "Find in files", "Search text:", QLineEdit::Normal,
            currentEditor()->textCursor().selectedText());
        if (!query.isEmpty()) searchProject(query, false);
    });
    add("Find references", QKeySequence("Shift+F12"), [this]
    {
        if (currentEditor()) searchProject(currentEditor()->labelAtCursor(), true);
    });
    m_renameLabel = add("Rename label…", QKeySequence("F2"), [this]
    {
        if (!currentEditor()) return;
        const QString key = currentEditor()->labelAtCursor();
        if (key.isEmpty()) { m_status->setText("Place the cursor on a label or reference"); return; }
        QString name = QInputDialog::getText(this, "Rename label", "New label across the document:", QLineEdit::Normal, key);
        if (name.isNull() || name == key) return;
        QString error = renameLabel(key, name);
        if (!error.isEmpty()) m_status->setText(error);
    });
    m_renameLabel->setShortcutContext(Qt::WidgetShortcut);
    add("Go to definition", QKeySequence("F12"), [this] { QString path; int line = 0; if (auto *e = currentEditor(); e && e->definitionAt(path, line) && (path.isEmpty() || openSource(path))) currentEditor()->goToLine(line); else if (currentEditor()) m_status->setText("No definition found"); });
    menu->addSeparator();
    add("Toggle comment", QKeySequence("Ctrl+/"), [focusedEditor] { if (auto *editor = focusedEditor()) editor->toggleComment(); });
    menu->addSeparator();
    add("Fold", QKeySequence("Ctrl+Shift+["), [this] { if (auto *editor = currentEditor()) editor->foldAtCursor(); });
    add("Unfold", QKeySequence("Ctrl+Shift+]"), [this]
    {
        auto *editor = currentEditor();
        if (!editor) return;
        // The fold whose first line holds the cursor, else the nearest folded line above.
        for (QTextBlock block = editor->textCursor().block(); block.isValid(); block = block.previous())
            if (editor->isFolded(block.blockNumber())) { editor->toggleFold(block.blockNumber()); return; }
    });
    add("Unfold all", QKeySequence("Ctrl+Alt+]"), [this] { if (auto *editor = currentEditor()) editor->unfoldAll(); });
    menu = menuBar->addMenu("&Insert");
    add("Cite from Zotero…", QKeySequence("Ctrl+Alt+C"), [this] { citeZotero(); });
    add("Bold", QKeySequence("Ctrl+B"), insert("\\textbf{\u2022}"));
    add("Italic", QKeySequence("Ctrl+I"), insert("\\textit{\u2022}"));
    add("Underline", QKeySequence("Ctrl+U"), insert("\\underline{\u2022}"));
    // `…' around the selection, which stays selected, so a second press gives ``…''.
    add("Quotes `\u2026' (twice for ``\u2026'')", QKeySequence("Ctrl+'"), [focusedEditor]
    {
        auto *editor = focusedEditor();
        if (!editor) return;
        auto cursor = editor->textCursor();
        QString inner = cursor.selectedText().replace(QChar::ParagraphSeparator, '\n');
        int start = cursor.selectionStart();
        cursor.insertText("`" + inner + "'");
        cursor.setPosition(start + 1);
        cursor.setPosition(start + 1 + int(inner.size()), QTextCursor::KeepAnchor);
        editor->setTextCursor(cursor);
    });
    add("Emphasis", QKeySequence("Ctrl+Shift+E"), insert("\\emph{\u2022}"));
    add("Typewriter", QKeySequence("Ctrl+Shift+T"), insert("\\texttt{\u2022}"));
    add("Small caps", QKeySequence("Ctrl+Shift+C"), insert("\\textsc{\u2022}"));
    add("Sans serif", QKeySequence("Ctrl+Shift+A"), insert("\\textsf{\u2022}"));
    add("New line \\\\", QKeySequence("Ctrl+Return"), insert("\\\\\n"));
    menu->addSeparator();
    add("Inline math", QKeySequence("Ctrl+Shift+M"), insert("$\u2022$"));
    add("Display math", QKeySequence("Alt+Shift+M"), insert("\\[\n\u2022\n\\]"));
    add("Equation", QKeySequence("Ctrl+Shift+N"), insert("\\begin{equation}\n\u2022\n\\end{equation}"));
    add("Subscript", QKeySequence("Ctrl+Shift+D"), insert("_{\u2022}"));
    add("Superscript", QKeySequence("Ctrl+Shift+U"), insert("^{\u2022}"));
    add("Fraction \\frac", QKeySequence("Alt+Shift+F"), insert("\\frac{\u2022}{\u2022}"));
    add("Fraction \\dfrac", QKeySequence("Ctrl+Shift+F"), insert("\\dfrac{\u2022}{\u2022}"));
    add("Square root", QKeySequence("Ctrl+Shift+Q"), insert("\\sqrt{\u2022}"));
    add("\\left", QKeySequence("Ctrl+Shift+L"), insert("\\left "));
    add("\\right", QKeySequence("Ctrl+Shift+R"), insert("\\right "));
    menu->addSeparator();
    add("Item", QKeySequence("Ctrl+Shift+I"), insert("\\item "));
    add("Environment…", QKeySequence("Ctrl+E"), [focusedEditor] { if (auto *editor = focusedEditor()) editor->insertEnvironment(); });
    add("Close environment", QKeySequence("Alt+Return"), [focusedEditor] { if (auto *editor = focusedEditor()) editor->closeEnvironment(); });
    menu = menuBar->addMenu("&Build");
    add("Build / stop", QKeySequence("F5"), [this] { build(); })->setShortcuts({QKeySequence("F5"), QKeySequence("F6")});
    add("Source → PDF", QKeySequence("F7"), [this] { forwardSync(); });
    add("Jump to source", QKeySequence("Shift+F7"), [this]
    {
        if (m_pdf->path().isEmpty() || m_pdf->pageCount() <= 0)
        {
            m_status->setText("Open or build a PDF to jump to source.");
            return;
        }
        int page = 0;
        QPointF point;
        if (m_pdf->viewCentre(page, point)) inverseSync(page, point.x(), point.y(), {}, -1);
    });
    add("Next problem", QKeySequence("F8"), [this] { if (!m_problems.isEmpty()) goToProblem((m_problemIndex + 1) % m_problems.size()); });
    add("Previous problem", QKeySequence("Shift+F8"), [this]
    {
        if (!m_problems.isEmpty()) goToProblem((m_problemIndex - 1 + m_problems.size()) % m_problems.size());
    });
    add("Fix problem with agent", QKeySequence(), [this]
    {
        if (!m_problems.isEmpty()) fixWithAgent(std::max(m_problemIndex, 0));
    });
    add("Ask agent about selection…", QKeySequence("Ctrl+L"), [this] { askAboutSelection(); });
    menu->addSeparator();
    m_buildOnSaveAction = add("Build on save", QKeySequence(), [] {});
    m_buildOnSaveAction->setCheckable(true);
    m_syncAfterBuildAction = add("Sync PDF after Build", QKeySequence(), [] {});
    m_syncAfterBuildAction->setCheckable(true);
    add("Clean auxiliary files", QKeySequence(), [this] { cleanAuxFiles(); });
    add("Word count", QKeySequence(), [this] { countWords(); });
    menu = menuBar->addMenu("&View");
    add("Git", QKeySequence("Ctrl+Alt+G"), [this]
    {
        if (m_panel->currentWidget() == m_git) m_git->refresh();
        m_panel->setCurrentWidget(m_git);
        m_panel->show();
        if (m_panelCollapsed) setPanelCollapsed(false);
    });
    add("Command palette…", QKeySequence("Ctrl+K"), [this] { showPalette(false); })->setShortcuts({QKeySequence("Ctrl+K"), QKeySequence("Ctrl+Shift+P")});
    add("Quick open…", QKeySequence("Ctrl+P"), [this] { showPalette(true); });
    add("Go back", QKeySequence("Alt+Left"), [this] { navigate(false); });
    add("Go forward", QKeySequence("Alt+Right"), [this] { navigate(true); });
    add("Focus", QKeySequence("Ctrl+Alt+Z"), [this] { toggleZen(); });
    menu->addSeparator();
    add("Toggle side bar", QKeySequence("Ctrl+Shift+O"), [this] { showSide(m_outlineButton->isChecked() ? m_outline : m_files); });
    add("Toggle PDF", QKeySequence("Ctrl+\\"), [this] { m_pdfPane->setVisible(!m_pdfPane->isVisible()); });
    add("Focus PDF / editor", QKeySequence("Ctrl+Alt+P"), [this]
    {
        if (m_pdfPane->isAncestorOf(QApplication::focusWidget()))
        {
            if (auto *editor = currentEditor()) editor->setFocus();
        }
        else
        {
            if (!m_pdfPane->isVisible()) m_pdfPane->show();
            m_pdf->setFocus();
        }
    });
    add("Toggle panel", QKeySequence("Ctrl+J"), [this]
    {
        if (m_panel->isVisible())
        {
            if (m_panelMaximized) toggleMaximizePanel();
            m_panel->hide();
        }
        else
        {
            m_panel->show();
            if (m_panelCollapsed) setPanelCollapsed(false);
            updatePanelActions();
        }
    });
    menu->addSeparator();
    m_wrapAction = add("Word wrap", QKeySequence("Alt+Z"), [this](bool on) { setWordWrap(on); });
    m_wrapAction->setCheckable(true);
    m_selectionBarAction = add("Selection toolbar", QKeySequence(), [](bool on) { Editor::selectionBarEnabled = on; });
    m_selectionBarAction->setCheckable(true);
    m_selectionBarAction->setChecked(Editor::selectionBarEnabled);
    // Like VS Code's menuBarVisibility "toggle": hidden, a lone Alt shows it until used.
    m_menuBarAction = add("Menu bar", QKeySequence(), [this](bool on) { setMenuBarShown(on); });
    m_menuBarAction->setCheckable(true);
    m_menuBarAction->setChecked(true);
    // Choosing an item hides a revealed menu bar again; a keyboard shortcut (Ctrl+S) is not a choice.
    connect(menuBar, &QMenuBar::triggered, this, [this]
    {
        if (!m_menuBarShown && !m_viaShortcut) m_topBar->hide();
        m_viaShortcut = false;
    });
    menu->addSeparator();
    add("Zoom in PDF", QKeySequence::ZoomIn, [this] { m_pdf->setZoom(m_pdf->zoom() * 1.25); })->setShortcuts({QKeySequence("Ctrl+="), QKeySequence::ZoomIn});
    add("Zoom out PDF", QKeySequence::ZoomOut, [this] { m_pdf->setZoom(m_pdf->zoom() / 1.25); });
    add("Fit PDF width", QKeySequence("Ctrl+0"), [this] { m_pdf->fitWidth(); });
    add("Present PDF", QKeySequence("Shift+F5"), [this] { present(); }); // PowerPoint's "from current slide"
    menu->addSeparator();
    add("Next tab", QKeySequence("Ctrl+PgDown"), [this] { m_tabs->setCurrentIndex((m_tabs->currentIndex() + 1) % m_tabs->count()); });
    add("Previous tab", QKeySequence("Ctrl+PgUp"), [this] { m_tabs->setCurrentIndex((m_tabs->currentIndex() + m_tabs->count() - 1) % m_tabs->count()); });
    m_live = new LiveSession(this);
    auto *liveMenu = menu = menuBar->addMenu("&Share");
    auto *host = add("Share current document…", {}, [this]
    {
        const QString code = m_live->host(currentEditor());
        if (code.isEmpty()) { keepStatus("Cannot start sharing · Limit 512 Ki characters"); return; }
        QMessageBox invite(QMessageBox::Information, "Share one document",
            "Anyone with this code and local access can read and edit this tab. Invite only someone you trust.\n\n"
            + code + "\n\nFor another computer, forward port " + code.section(':', 0, 0)
            + " over SSH. Closing this dialog leaves sharing active.", QMessageBox::Close, this);
        invite.setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
        auto *copy = invite.addButton("Copy invite", QMessageBox::ActionRole);
        invite.exec();
        if (invite.clickedButton() == copy && m_live->active()) QApplication::clipboard()->setText(code);
    });
    auto *join = add("Join session…", {}, [this]
    {
        QString code = QInputDialog::getText(this, "Join session", "One-time code from a trusted host (local or SSH tunnel):");
        if (!code.isEmpty() && !m_live->join(code)) keepStatus("Invalid invitation code");
    });
    auto *stop = add("Stop sharing", {}, [this] { m_live->stop(); });
    stop->setEnabled(false);
    connect(m_live, &LiveSession::incoming, this, [this](const QString &text, bool typst)
    {
        auto *editor = newDocument(text);
        editor->setTypst(typst);
        editor->document()->setModified(true);
        m_live->attach(editor);
    });
    connect(m_live, &LiveSession::changed, this, [this, liveMenu, host, join, stop](const QString &message)
    {
        const bool active = m_live->active();
        liveMenu->setTitle(active ? "● Live" : "&Share");
        host->setEnabled(!active);
        join->setEnabled(!active);
        stop->setEnabled(active);
        for (int i = 0; i < m_tabs->count(); ++i) setTabTitle(qobject_cast<Editor *>(m_tabs->widget(i)));
        keepStatus(message);
    });
    menu = m_helpMenu = menuBar->addMenu("&Help");
    add("Keyboard shortcuts", QKeySequence(), [this] { showPalette(false); }); // the palette lists every command with its key
    add("About FoliTeX", QKeySequence(), [this]
    {
        QMessageBox::about(this, "About FoliTeX", QString("FoliTeX %1\n\nA LaTeX and Typst editor with a built-in PDF viewer.\nBuilds use latexmk or typst.").arg(QApplication::applicationVersion()));
    });
    auto *sideToggle = new QToolButton;
    setGlyph(sideToggle, "M2.5 3.5h11v9h-11zM6 3.5v9");
    sideToggle->setToolTip("Toggle side bar · Ctrl+Shift+O");
    sideToggle->setAccessibleName("Toggle side bar");
    connect(sideToggle, &QToolButton::clicked, this, [this] { showSide(m_outlineButton->isChecked() ? m_outline : m_files); });
    bar->addWidget(sideToggle);
    bar->addWidget(menuBar);
    bar->addStretch();
    auto *focusButton = new QToolButton;
    focusButton->setObjectName("focusButton");
    focusButton->setText("Focus");
    focusButton->setIcon(QIcon(svgPixmap(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.3" stroke-linecap="round" stroke-linejoin="round"><path d="M2.5 6V2.5H6M10 2.5h3.5V6M13.5 10v3.5H10M6 13.5H2.5V10"/></svg>)", "#BEC9C6", 14)));
    focusButton->setIconSize(QSize(14, 14));
    focusButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    focusButton->setToolTip("Focus · Ctrl+Alt+Z");
    connect(focusButton, &QToolButton::clicked, this, [this] { toggleZen(); });
    bar->addWidget(focusButton);
    // Each control sits with what it acts on: Build with the editor tabs, zoom and pages with the PDF.
    // VS Code-style editor action: outlined run triangle, a stop square while building.
    m_runIcon = QIcon(svgPixmap(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.2" stroke-linejoin="round"><path d="M4.5 2.8v10.4L12.8 8z"/></svg>)", "#003733", 16));
    m_stopIcon = QIcon(svgPixmap(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16"><rect x="3.5" y="3.5" width="9" height="9" rx="1" fill="currentColor"/></svg>)", "#003733", 16));
    m_build = new QPushButton;
    m_build->setObjectName("editorAction");
    m_build->setIcon(m_runIcon);
    m_build->setIconSize(QSize(16, 16));
    m_build->setText("Build");
    m_build->setToolTip("Build · F5");
    m_build->setMinimumWidth(m_build->sizeHint().width()); // "Stop" is narrower; the engine box beside it must not shift
    connect(m_build, &QPushButton::clicked, this, &Window::build);
    m_pdf = new PdfView;
    m_status = new QLabel;
    // VS Code's problem counters: visible from start (muted until the first build), click to open Problems.
    auto counter = [this]
    {
        auto *button = new QToolButton;
        button->setObjectName("problemCount");
        button->setIconSize(QSize(14, 14));
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setText("0");
        connect(button, &QToolButton::clicked, this, [this]
        {
            m_panel->setCurrentWidget(m_problemsView);
            m_panel->show();
            if (m_panelCollapsed) setPanelCollapsed(false);
        });
        return button;
    };
    m_errorCount = counter();
    m_warningCount = counter();
    bar->insertWidget(bar->count() - 1, m_errorCount); // build state sits in the top bar, left of Focus
    bar->insertWidget(bar->count() - 1, m_warningCount);
    styleProblemCounters(m_errorCount, m_warningCount, false);
    statusBar()->addWidget(m_status, 1);
    m_position = new QLabel;
    m_position->setToolTip("Cursor position · line ending");
    statusBar()->addPermanentWidget(m_position);
    m_engine = new QComboBox;
    m_engine->addItems({"pdfLaTeX", "LuaLaTeX", "XeLaTeX"});
    m_engine->setToolTip("TeX engine");
    m_page = new QSpinBox;
    m_page->setRange(1, 1);
    m_page->setFixedWidth(16);
    m_page->setAlignment(Qt::AlignRight);
    m_page->setToolTip("PDF page");
    connect(m_page, qOverload<int>(&QSpinBox::valueChanged), this, [this](int page) { m_pdf->goToPage(page); });
    m_pageCount = new QLabel("/ 0");
    auto *pdfBar = m_pdfBar = new QWidget;
    pdfBar->setObjectName("pdfBar");
    pdfBar->setFixedHeight(35);
    auto *pdfBarLayout = new QHBoxLayout(pdfBar);
    pdfBarLayout->setContentsMargins(12, 0, 8, 0);
    pdfBarLayout->setSpacing(2);
    pdfBarLayout->addWidget(m_page);
    pdfBarLayout->addWidget(m_pageCount);
    pdfBarLayout->addStretch();
    auto pdfButton = [&](const QString &text, const QString &tip, auto handler)
    {
        auto *button = new QToolButton;
        button->setText(text);
        button->setAccessibleName(tip.section(" · ", 0, 0));
        button->setToolTip(tip);
        connect(button, &QToolButton::clicked, this, handler);
        pdfBarLayout->addWidget(button);
    };
    pdfButton("−", "Zoom out · Ctrl+-", [this] { m_pdf->setZoom(m_pdf->zoom() / 1.25); });
    // 100% is actual size at 96 dpi: a PDF point is 96/72 logical pixels, so percent = scale * 75.
    // Typing a percentage zooms to it; "–" until a document has a scale.
    m_zoomBox = new QSpinBox;
    m_zoomBox->setRange(9, 600);
    m_zoomBox->setSpecialValueText("–");
    m_zoomBox->setSuffix("%");
    m_zoomBox->setKeyboardTracking(false);
    m_zoomBox->setFixedWidth(52);
    m_zoomBox->setAlignment(Qt::AlignCenter);
    m_zoomBox->setToolTip("Zoom (100% = actual size)");
    connect(m_pdf, &PdfView::scaleChanged, m_zoomBox, [this](double scale)
    {
        m_pdfScale = scale;
        QSignalBlocker blocker(m_zoomBox);
        m_zoomBox->setValue(qRound(scale * 75));
    });
    connect(m_zoomBox, &QSpinBox::editingFinished, this, [this]
    {
        if (m_pdfScale > 0 && m_zoomBox->value() >= 10) m_pdf->setZoom(m_pdf->zoom() * m_zoomBox->value() / (m_pdfScale * 75));
    });
    pdfBarLayout->addWidget(m_zoomBox);
    pdfButton("+", "Zoom in · Ctrl+=", [this] { m_pdf->setZoom(m_pdf->zoom() * 1.25); });
    pdfButton("Fit width", "Fit PDF width · Ctrl+0", [this] { m_pdf->fitWidth(); });
    m_darkButton = new QToolButton;
    m_darkButton->setText("Dark");
    m_darkButton->setCheckable(true);
    m_darkButton->setToolTip("Dark PDF pages (images are inverted too)");
    m_darkButton->setIcon(QIcon(svgPixmap(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.2"><circle cx="8" cy="8" r="5.5"/><path d="M8 2.5a5.5 5.5 0 0 1 0 11z" fill="currentColor"/></svg>)", "#BEC9C6", 14)));
    m_darkButton->setIconSize(QSize(14, 14));
    m_darkButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon); // a toggle, drawn like the other state buttons (Focus, Build)
    connect(m_darkButton, &QToolButton::toggled, this, [this](bool on) { m_pdf->setDarkPages(on); });
    pdfBarLayout->addWidget(m_darkButton);
    setPdfLoaded(false);
    m_pdfFindBar = new QWidget;
    m_pdfFindBar->setObjectName("pdfFindBar");
    auto *pdfFindLayout = new QHBoxLayout(m_pdfFindBar);
    pdfFindLayout->setContentsMargins(8, 4, 8, 4);
    pdfFindLayout->setSpacing(4);
    auto *pdfFindClose = new QToolButton;
    setGlyph(pdfFindClose, "M4.5 4.5l7 7m0-7l-7 7");
    pdfFindClose->setToolTip("Close · Escape");
    pdfFindClose->setAccessibleName("Close");
    m_pdfFind = new QLineEdit;
    m_pdfFind->setPlaceholderText("Find in PDF");
    m_pdfFind->setToolTip("Enter: next match · Shift+Enter: previous");
    auto *pdfPrevious = new QToolButton;
    setGlyph(pdfPrevious, "M8 12.5v-9M4.5 7L8 3.5 11.5 7");
    pdfPrevious->setToolTip("Previous match · Shift+Enter");
    pdfPrevious->setAccessibleName("Previous match");
    auto *pdfNext = new QToolButton;
    setGlyph(pdfNext, "M8 3.5v9M4.5 9L8 12.5 11.5 9");
    pdfNext->setToolTip("Next match · Enter");
    pdfNext->setAccessibleName("Next match");
    m_pdfCase = new QCheckBox("Case sensitive");
    m_pdfWord = new QCheckBox("Whole words");
    m_pdfMatches = new QLabel;
    auto pdfFind = [this](bool backwards) { findInPdf(backwards); };
    connect(m_pdfFind, &QLineEdit::returnPressed, this, [pdfFind] { pdfFind(QGuiApplication::keyboardModifiers() & Qt::ShiftModifier); });
    connect(pdfPrevious, &QToolButton::clicked, this, [pdfFind] { pdfFind(true); });
    connect(pdfNext, &QToolButton::clicked, this, [pdfFind] { pdfFind(false); });
    connect(m_pdfCase, &QCheckBox::toggled, this, [pdfFind] { pdfFind(false); });
    connect(m_pdfWord, &QCheckBox::toggled, this, [pdfFind] { pdfFind(false); });
    connect(pdfFindClose, &QToolButton::clicked, this, [this]
    {
        m_pdfFindBar->hide();
        m_pdf->clearSearch();
        m_pdf->setFocus();
    });
    connect(m_pdf, &PdfView::matchChanged, this, [this](int index, int count)
    {
        m_pdfMatches->setText(count < 0 ? QString() : count == 0 ? "No results" : QString("%1 of %2").arg(index + 1).arg(count));
    });
    auto *pdfEscape = new QShortcut(QKeySequence(Qt::Key_Escape), m_pdfFindBar);
    pdfEscape->setContext(Qt::WidgetWithChildrenShortcut);
    connect(pdfEscape, &QShortcut::activated, pdfFindClose, &QToolButton::click);
    pdfFindLayout->addWidget(pdfFindClose);
    pdfFindLayout->addWidget(m_pdfFind, 1);
    pdfFindLayout->addWidget(pdfPrevious);
    pdfFindLayout->addWidget(pdfNext);
    pdfFindLayout->addWidget(m_pdfCase);
    pdfFindLayout->addWidget(m_pdfWord);
    pdfFindLayout->addWidget(m_pdfMatches);
    m_pdfFindBar->hide();
    m_pdfPane = new QWidget;
    auto *pdfLayout = new QVBoxLayout(m_pdfPane);
    pdfLayout->setContentsMargins(0, 0, 0, 0);
    pdfLayout->setSpacing(0);
    pdfLayout->addWidget(pdfBar);
    pdfLayout->addWidget(m_pdfFindBar);
    pdfLayout->addWidget(m_pdf);
    statusBar()->setSizeGripEnabled(false);
    layout->addWidget(m_topBar);
    m_tabs = new QTabWidget;
    m_tabs->setObjectName("editorTabs");
    m_tabs->setAttribute(Qt::WA_StyledBackground); // otherwise the corner beside the tabs shows the window gap colour
    m_tabs->setDocumentMode(true);
    m_tabs->tabBar()->setDrawBase(false);
    m_tabs->setIconSize(QSize(16, 16));
    // Crowded tabs keep their full names and scroll sideways, like VS Code. Qt's scroll arrows
    // get zero width in the style sheet; the wheel drives them instead (see eventFilter).
    m_tabs->setUsesScrollButtons(true);
    m_tabs->setElideMode(Qt::ElideNone);
    m_tabs->tabBar()->setMouseTracking(true);
    m_tabs->tabBar()->installEventFilter(this);
    m_tabs->setMovable(true);
    // VS Code-style find widget floating over the top-right corner of the editor.
    m_findBar = new QWidget(m_tabs);
    m_findBar->setObjectName("findWidget");
    m_findBar->setAttribute(Qt::WA_StyledBackground);
    auto *findLayout = new QGridLayout(m_findBar);
    findLayout->setContentsMargins(4, 4, 6, 4);
    findLayout->setHorizontalSpacing(4);
    findLayout->setVerticalSpacing(4);
    auto toolButton = [](const QString &text, const QString &tip, bool checkable = false)
    {
        auto *button = new QToolButton;
        button->setText(text);
        button->setAccessibleName(tip.section(" · ", 0, 0));
        button->setToolTip(tip);
        button->setCheckable(checkable);
        return button;
    };
    m_replaceToggle = toolButton("", "Toggle replace · Ctrl+H", true);
    setGlyph(m_replaceToggle, "M6 4l4 4-4 4");
    m_replaceToggle->setObjectName("replaceToggle");
    m_find = new QLineEdit;
    m_find->setPlaceholderText("Find");
    m_find->setMinimumWidth(120);
    m_findCase = toolButton("Aa", "Match case", true);
    m_findWord = toolButton("ab", "Match whole word", true);
    { QFont underlined = m_findWord->font(); underlined.setUnderline(true); m_findWord->setFont(underlined); } // VS Code's whole-word mark
    m_findCount = new QLabel;
    m_findCount->setMinimumWidth(70);
    auto *previous = toolButton("", "Previous match · Shift+F3");
    setGlyph(previous, "M8 12.5v-9M4.5 7L8 3.5 11.5 7");
    auto *next = toolButton("", "Next match · F3 or Enter");
    setGlyph(next, "M8 3.5v9M4.5 9L8 12.5 11.5 9");
    auto *close = toolButton("", "Close · Escape");
    setGlyph(close, "M4.5 4.5l7 7m0-7l-7 7");
    m_replace = new QLineEdit;
    m_replace->setPlaceholderText("Replace");
    auto *replaceOne = toolButton("Replace", "Replace · Enter");
    auto *replaceAll = toolButton("Replace all", "Replace all");
    auto *findRow = new QHBoxLayout;
    findRow->setSpacing(2);
    for (QWidget *widget : std::initializer_list<QWidget *>{m_findCase, m_findWord, m_findCount, previous, next, close}) findRow->addWidget(widget);
    auto *replaceRow = new QHBoxLayout;
    replaceRow->setSpacing(2);
    replaceRow->addWidget(replaceOne);
    replaceRow->addWidget(replaceAll);
    replaceRow->addStretch();
    m_replaceRow = new QWidget;
    m_replaceRow->setLayout(replaceRow);
    replaceRow->setContentsMargins(0, 0, 0, 0);
    findLayout->addWidget(m_replaceToggle, 0, 0, Qt::AlignTop);
    findLayout->addWidget(m_find, 0, 1);
    findLayout->addLayout(findRow, 0, 2);
    findLayout->addWidget(m_replace, 1, 1);
    findLayout->addWidget(m_replaceRow, 1, 2);
    auto incremental = [this]
    {
        // As in VS Code, typing searches again from the start of the current match.
        auto *editor = currentEditor();
        if (!editor) return;
        auto cursor = editor->textCursor();
        cursor.setPosition(cursor.selectionStart());
        editor->setTextCursor(cursor);
        editor->findText(m_find->text(), findFlags());
        updateFindCount();
    };
    connect(m_find, &QLineEdit::textEdited, this, incremental);
    connect(m_findCase, &QToolButton::toggled, this, incremental);
    connect(m_findWord, &QToolButton::toggled, this, incremental);
    connect(m_find, &QLineEdit::returnPressed, this, [this] { findInEditor(QGuiApplication::keyboardModifiers() & Qt::ShiftModifier); });
    connect(previous, &QToolButton::clicked, this, [this] { findInEditor(true); });
    connect(next, &QToolButton::clicked, this, [this] { findInEditor(false); });
    connect(m_replaceToggle, &QToolButton::toggled, this, [this](bool on)
    {
        setGlyph(m_replaceToggle, on ? "M4 6l4 4 4-4" : "M6 4l4 4-4 4");
        m_replace->setVisible(on);
        m_replaceRow->setVisible(on);
        placeFind();
    });
    connect(replaceOne, &QToolButton::clicked, this, [this]
    {
        if (auto *editor = currentEditor()) editor->replaceNext(m_find->text(), m_replace->text(), findFlags());
        updateFindCount();
    });
    connect(m_replace, &QLineEdit::returnPressed, replaceOne, &QToolButton::click);
    connect(replaceAll, &QToolButton::clicked, this, [this]
    {
        auto *editor = currentEditor();
        if (!editor) return;
        m_status->setText(QString("Replaced %1 occurrences").arg(editor->replaceAll(m_find->text(), m_replace->text(), findFlags())));
        updateFindCount();
    });
    connect(close, &QToolButton::clicked, this, [this] { m_findBar->hide(); if (auto *editor = currentEditor()) editor->setFocus(); });
    auto *escape = new QShortcut(QKeySequence(Qt::Key_Escape), m_findBar);
    escape->setContext(Qt::WidgetWithChildrenShortcut);
    connect(escape, &QShortcut::activated, close, &QToolButton::click);
    connect(m_tabs, &QTabWidget::currentChanged, this, [this] { if (m_findBar->isVisible()) updateFindCount(); });
    m_replaceToggle->setChecked(true);
    m_replaceToggle->setChecked(false);
    m_findBar->hide();
    m_tabs->installEventFilter(this);
    auto *buildCorner = new QWidget;
    buildCorner->setObjectName("buildCorner");
    auto *cornerLayout = new QHBoxLayout(buildCorner);
    // QTabWidget bottom-aligns corner widgets; the bottom margin centers the 24 px controls on the 35 px tabs.
    cornerLayout->setContentsMargins(0, 0, 8, 6);
    cornerLayout->setSpacing(6);
    cornerLayout->addWidget(m_engine);
    m_typstLabel = new QLabel("Typst");
    m_typstLabel->hide();
    cornerLayout->addWidget(m_typstLabel);
    cornerLayout->addWidget(m_build);
    m_tabs->setCornerWidget(buildCorner, Qt::TopRightCorner);
    auto *navCorner = new QWidget;
    auto *navLayout = new QHBoxLayout(navCorner);
    navLayout->setContentsMargins(4, 0, 0, 6);
    navLayout->setSpacing(0);
    auto navButton = [&](const char *svg, const QString &tip, bool forward)
    {
        auto *button = new QToolButton;
        button->setObjectName("navButton");
        button->setAccessibleName(tip.section(" · ", 0, 0));
        QIcon icon(svgPixmap(svg, "#BEC9C6", 16));
        icon.addPixmap(svgPixmap(svg, "#5D6462", 16), QIcon::Disabled); // Qt's own greying barely dims it
        button->setIcon(icon);
        button->setIconSize(QSize(16, 16));
        button->setToolTip(tip);
        button->setEnabled(false);
        connect(button, &QToolButton::clicked, this, [this, forward] { navigate(forward); });
        navLayout->addWidget(button);
        return button;
    };
    m_backButton = navButton(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"><path d="M10 3L5 8l5 5"/></svg>)", "Go back · Alt+Left", false);
    m_forwardButton = navButton(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"><path d="M6 3l5 5-5 5"/></svg>)", "Go forward · Alt+Right", true);
    m_tabs->setCornerWidget(navCorner, Qt::TopLeftCorner);
    m_palette = new Palette(this);
    connect(m_tabs, &QTabWidget::currentChanged, this, [this] { if (currentEditor()) setTabTitle(currentEditor()); m_outlineTimer.start(); updateTabButtons(); updatePosition(); noteLocation(); updateWelcome(); syncPdfToTab(currentEditor()); });
    m_outline = new QTreeWidget;
    m_outline->setHeaderHidden(true);
    m_outline->setIndentation(16);
    m_outline->setFrameShape(QFrame::NoFrame);
    m_fileModel = new QFileSystemModel(this);
    static FileIconProvider iconProvider;
    m_fileModel->setIconProvider(&iconProvider);
    m_fileModel->setFilter(QDir::AllDirs | QDir::Files | QDir::NoDotAndDotDot); // no QDir::Hidden: hides .folitex-build
    m_fileModel->setNameFilters({"*.tex", "*.typ", "*.bib", "*.sty", "*.cls", "*.pdf", "*.png", "*.jpg", "*.jpeg", "*.svg", "*.eps",
        "*.txt", "*.md"});
    m_fileModel->setReadOnly(false); // inline rename (F2)
    connect(m_fileModel, &QAbstractItemModel::rowsInserted, this, [this](const QModelIndex &parent, int first, int last)
    {
        for (int row = first; row <= last && !m_pendingRename.isEmpty(); ++row)
            if (m_fileModel->filePath(m_fileModel->index(row, 0, parent)) == m_pendingRename)
                QTimer::singleShot(0, this, [this, path = m_pendingRename] { startRename(path); }); // after the view has the row
    });
    connect(m_fileModel, &QFileSystemModel::fileRenamed, this, [this](const QString &directory, const QString &from, const QString &to)
    {
        entryRenamed(QDir(directory).filePath(from), QDir(directory).filePath(to));
    });
    m_fileModel->setNameFilterDisables(false);
    m_files = new QTreeView;
    m_files->setModel(m_fileModel);
    m_files->setHeaderHidden(true);
    for (int column = 1; column < m_fileModel->columnCount(); ++column) m_files->hideColumn(column);
    m_files->setIndentation(16);
    m_files->setFrameShape(QFrame::NoFrame);
    connect(m_files, &QTreeView::clicked, this, [this](const QModelIndex &index)
    {
        if (m_fileModel->isDir(index)) { m_files->setExpanded(index, !m_files->isExpanded(index)); return; }
        QString path = m_fileModel->filePath(index);
        QString suffix = QFileInfo(path).suffix().toLower();
        if (suffix == "pdf") openPdf(path);
        else if (QStringList{"png", "jpg", "jpeg", "svg", "eps"}.contains(suffix)) QDesktopServices::openUrl(QUrl::fromLocalFile(path));
        else openSource(path);
    });
    // Rename selects the name without its extension, as VS Code does.
    struct RenameDelegate : QStyledItemDelegate
    {
        using QStyledItemDelegate::QStyledItemDelegate;
        void setEditorData(QWidget *editor, const QModelIndex &index) const override
        {
            QStyledItemDelegate::setEditorData(editor, index);
            // After QAbstractItemView::edit(), which selects all once the editor is open.
            if (auto *line = qobject_cast<QLineEdit *>(editor))
                QTimer::singleShot(0, line, [line]
                {
                    int dot = int(line->text().lastIndexOf('.'));
                    line->setSelection(0, dot > 0 ? dot : int(line->text().size()));
                });
        }
    };
    auto *delegate = new RenameDelegate(m_files);
    m_files->setItemDelegate(delegate);
    m_files->setEditTriggers(QAbstractItemView::EditKeyPressed);
    connect(delegate, &QAbstractItemDelegate::closeEditor, this, [this]
    {
        // A new file opens once its name is set (or kept with Escape).
        QString path = std::exchange(m_newFile, QString());
        if (!path.isEmpty() && QFileInfo(path).isFile() && !QStringList{"pdf", "png", "jpg", "jpeg", "svg", "eps"}.contains(QFileInfo(path).suffix().toLower()))
            openSource(path);
    });
    auto selectedPath = [this] { return m_files->currentIndex().isValid() ? m_fileModel->filePath(m_files->currentIndex()) : QString(); };
    auto *rename = new QAction("Rename", m_files);
    rename->setShortcut(QKeySequence("F2"));
    rename->setShortcutContext(Qt::WidgetShortcut);
    connect(rename, &QAction::triggered, this, [this] { if (m_files->currentIndex().isValid()) m_files->edit(m_files->currentIndex()); });
    auto *remove = new QAction("Delete", m_files);
    remove->setShortcuts({QKeySequence::Delete, QKeySequence("Ctrl+Backspace")});
    remove->setShortcutContext(Qt::WidgetShortcut);
    connect(remove, &QAction::triggered, this, [this, selectedPath] { if (!selectedPath().isEmpty()) deleteEntry(selectedPath()); });
    m_files->addActions({rename, remove});
    m_files->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_files, &QWidget::customContextMenuRequested, this, &Window::explorerMenu);
    // Side bar: a segmented Files | Outline header over 22 px rows.
    m_noFolder = new QWidget;
    auto *noFolderLayout = new QVBoxLayout(m_noFolder);
    noFolderLayout->setContentsMargins(20, 12, 20, 12);
    auto *noFolderText = new QLabel("No folder opened.");
    noFolderText->setWordWrap(true);
    auto *openFolderButton = new QPushButton("Open folder");
    openFolderButton->setObjectName("primary");
    connect(openFolderButton, &QPushButton::clicked, openFolder, &QAction::trigger);
    noFolderLayout->addWidget(noFolderText);
    noFolderLayout->addWidget(openFolderButton);
    noFolderLayout->addStretch();
    m_sideStack = new QStackedWidget;
    m_sideStack->addWidget(m_noFolder);
    // VS Code's root folder row: bold name with a chevron that collapses the tree.
    auto *filesPage = new QWidget;
    auto *filesLayout = new QVBoxLayout(filesPage);
    filesLayout->setContentsMargins(0, 0, 0, 0);
    filesLayout->setSpacing(0);
    m_rootButton = new QToolButton;
    m_rootButton->setObjectName("rootButton");
    m_rootButton->setCheckable(true);
    m_rootButton->setChecked(true);
    m_rootButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_rootButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    QIcon chevrons(":/chevron-right.svg");
    chevrons.addFile(":/chevron-down.svg", {}, QIcon::Normal, QIcon::On);
    m_rootButton->setIcon(chevrons);
    m_rootButton->setIconSize(QSize(16, 16));
    connect(m_rootButton, &QToolButton::toggled, m_files, &QWidget::setVisible);
    // VS Code's explorer title actions: new file, new folder, collapse all.
    auto *rootRow = new QHBoxLayout;
    rootRow->setContentsMargins(0, 0, 6, 0);
    rootRow->setSpacing(0);
    rootRow->addWidget(m_rootButton, 1);
    auto target = [this]
    {
        // The selected folder, or the selected file's folder, else the workspace.
        QModelIndex index = m_files->currentIndex();
        if (!index.isValid()) return m_workspace;
        return m_fileModel->isDir(index) ? m_fileModel->filePath(index) : QFileInfo(m_fileModel->filePath(index)).absolutePath();
    };
    auto rootAction = [&](const char *svg, const QString &tip, auto handler)
    {
        auto *button = new QToolButton;
        button->setObjectName("explorerAction");
        button->setIcon(QIcon(svgPixmap(svg, "#BEC9C6", 16)));
        button->setIconSize(QSize(16, 16));
        button->setToolTip(tip);
        button->setAccessibleName(tip.section(" · ", 0, 0));
        button->setAutoRaise(true);
        connect(button, &QToolButton::clicked, this, handler);
        rootRow->addWidget(button);
        return button;
    };
    rootAction(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.1" stroke-linejoin="round"><path d="M9.5 1.5h-6v13h5"/><path d="M9.5 1.5l3 3v4"/><path d="M9.5 1.5v3h3"/><path d="M12.5 10.5v5M10 13h5"/></svg>)",
        "New file…", [this, target] { newEntry(target(), false); });
    rootAction(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.1" stroke-linejoin="round"><path d="M8.5 13.5h-7v-11h4.5l1.5 1.5h7v4"/><path d="M12.5 9.5v5M10 12h5"/></svg>)",
        "New folder…", [this, target] { newEntry(target(), true); });
    m_collapseButton = rootAction(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.1" stroke-linejoin="round"><rect x="3.5" y="3.5" width="9" height="9" rx="1"/><path d="M6 8h4"/><path d="M5.5 1.5h9v9"/></svg>)",
        "Collapse Folders", [this]
        {
            m_files->collapseAll();
            m_expandedFolders.clear();
            m_collapseButton->setEnabled(false);
        });
    m_collapseButton->setEnabled(false);
    connect(m_files, &QTreeView::expanded, this, [this](const QModelIndex &index)
    {
        m_expandedFolders.insert(m_fileModel->filePath(index));
        m_collapseButton->setEnabled(true);
    });
    connect(m_files, &QTreeView::collapsed, this, [this](const QModelIndex &index)
    {
        m_expandedFolders.remove(m_fileModel->filePath(index));
        m_collapseButton->setEnabled(!m_expandedFolders.isEmpty());
    });
    filesLayout->addLayout(rootRow);
    filesLayout->addWidget(m_files, 1);
    filesLayout->addStretch(); // keeps the root row at the top while the tree is collapsed
    m_sideStack->addWidget(filesPage);
    m_sideStack->addWidget(m_outline);
    // Files | Outline as a segmented control at the top of the side bar (no activity bar).
    auto *sideHeader = new QWidget;
    sideHeader->setObjectName("sideHeader");
    auto *headerLayout = new QHBoxLayout(sideHeader);
    headerLayout->setContentsMargins(10, 6, 10, 6);
    auto *segments = new QWidget;
    segments->setObjectName("segments");
    segments->setAttribute(Qt::WA_StyledBackground);
    auto *segmentLayout = new QHBoxLayout(segments);
    segmentLayout->setContentsMargins(2, 2, 2, 2);
    segmentLayout->setSpacing(2);
    headerLayout->addWidget(segments);
    m_side = new QWidget;
    m_side->setObjectName("side");
    auto *sideLayout = new QVBoxLayout(m_side);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    sideLayout->setSpacing(0);
    sideLayout->addWidget(sideHeader);
    sideLayout->addWidget(m_sideStack);
    m_side->hide();
    auto segment = [&](const QString &text, const QString &tip, QWidget *page)
    {
        auto *button = new QToolButton;
        button->setObjectName("sideSegment");
        button->setText(text);
        button->setToolTip(tip);
        button->setCheckable(true);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(button, &QToolButton::clicked, this, [this, page] { showSide(page, false); });
        segmentLayout->addWidget(button);
        return button;
    };
    m_filesButton = segment("Files", "Explorer · Ctrl+Shift+O toggles the side bar", m_files);
    m_outlineButton = segment("Outline", "Outline", m_outline);
    connect(m_outline, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item)
    {
        const QString path = item->data(0, Qt::UserRole + 2).toString();
        const int line = item->data(0, Qt::UserRole).toInt();
        if (line && (path.isEmpty() || openSource(path))) currentEditor()->goToLine(line);
    });
    m_outlineTimer.setSingleShot(true);
    m_outlineTimer.setInterval(300);
    connect(&m_outlineTimer, &QTimer::timeout, this, [this]
    {
        if (m_outline->isVisible() || (currentEditor() && currentEditor()->property("path").toString().isEmpty()))
            refreshOutline();
    });
    m_log = new QPlainTextEdit;
    m_log->setReadOnly(true);
    m_log->setMaximumBlockCount(1500);
    m_log->setFont(QFont("monospace", 10));
    m_problemsView = new QTreeWidget;
    m_problemsView->setObjectName("problems");
    m_problemsView->setColumnCount(2);
    m_problemsView->setHeaderHidden(true);
    m_problemsView->header()->setStretchLastSection(false);
    m_problemsView->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_problemsView->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_problemsView->setIndentation(16);
    m_problemsView->setFrameShape(QFrame::NoFrame);
    // Until the first build the list is empty: say what will appear and offer the build.
    m_problemsEmpty = new QWidget(m_problemsView->viewport());
    auto *emptyLayout = new QVBoxLayout(m_problemsEmpty);
    emptyLayout->setAlignment(Qt::AlignVCenter);
    emptyLayout->setContentsMargins(24, 0, 24, 0);
    emptyLayout->setSpacing(8);
    auto *emptyTitle = new QLabel("No problems yet");
    emptyTitle->setObjectName("emptyTitle");
    emptyTitle->setStyleSheet(themed("font-weight:500; color:#BEC9C6;"));
    auto *emptyText = new QLabel("Build the document to check it. Warnings and errors appear here, and F8 steps through them.");
    emptyText->setObjectName("emptyText");
    emptyText->setWordWrap(true);
    emptyText->setAlignment(Qt::AlignCenter);
    emptyText->setStyleSheet(themed("color:#BEC9C6;"));
    auto *emptyBuild = new QPushButton("Build · F5");
    emptyBuild->setObjectName("primary");
    connect(emptyBuild, &QPushButton::clicked, this, &Window::build);
    emptyLayout->addWidget(emptyTitle, 0, Qt::AlignHCenter);
    emptyLayout->addWidget(emptyText); // full width, so it wraps only when the panel is narrow
    emptyLayout->addWidget(emptyBuild, 0, Qt::AlignHCenter);
    auto *viewportLayout = new QVBoxLayout(m_problemsView->viewport());
    viewportLayout->setContentsMargins(0, 0, 0, 0);
    viewportLayout->addWidget(m_problemsEmpty);
    m_problemsView->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_problemsView, &QWidget::customContextMenuRequested, this, [this](const QPoint &at)
    {
        auto *item = m_problemsView->itemAt(at);
        if (!item || !item->data(0, Qt::UserRole).isValid()) return;
        QMenu menu;
        menu.addAction("Fix with agent", this, [this, index = item->data(0, Qt::UserRole).toInt()] { fixWithAgent(index); });
        menu.exec(m_problemsView->viewport()->mapToGlobal(at));
    });
    auto openProblem = [this](QTreeWidgetItem *item)
    {
        if (!item) return;
        if (item->data(0, Qt::UserRole).isValid()) goToProblem(item->data(0, Qt::UserRole).toInt());
        else item->setExpanded(!item->isExpanded());
    };
    connect(m_problemsView, &QTreeWidget::itemClicked, this, openProblem);
    connect(m_problemsView, &QTreeWidget::itemActivated, this, openProblem);
    m_panel = new QTabWidget;
    m_panel->setObjectName("bottomPanel");
    m_panel->setAttribute(Qt::WA_StyledBackground); // its corner (filter, buttons) would show the window gap colour
    m_panel->setDocumentMode(true);
    m_panel->tabBar()->setDrawBase(false);
    m_panel->addTab(m_problemsView, "Problems");
    m_panel->addTab(m_log, "Output");
    m_agent = new AgentPanel([this]
    {
        if (!m_workspace.isEmpty()) return m_workspace;
        const QString path = currentEditor() ? currentEditor()->property("path").toString() : QString();
        return path.isEmpty() ? QDir::homePath() : QFileInfo(BuildRunner::rootFile(path)).absolutePath();
    });
    m_panel->addTab(m_agent, "Agent");
    connect(m_agent, &AgentPanel::starting, this, [this]
    {
        if (!currentEditor()) return;
        for (const auto &file : currentEditor()->projectSources())
        {
            QFile source(file.path);
            QString text;
            if (source.open(QIODevice::ReadOnly) && decodeSource(source.readAll(), text).isEmpty()
                && source.error() == QFile::NoError)
                checkpoint(file.path, text.replace("\r\n", "\n").replace('\r', '\n'), "Agent");
        }
    });
    m_results = new QTreeWidget;
    m_results->setRootIsDecorated(false);
    m_results->setUniformRowHeights(true);
    m_results->setAccessibleName("Search results");
    m_panel->addTab(m_results, "Search");
    m_git = new GitPanel([this]
    {
        if (!m_workspace.isEmpty()) return m_workspace;
        const auto path = currentEditor() ? currentEditor()->property("path").toString() : QString();
        return path.isEmpty() ? QString() : QFileInfo(path).absolutePath();
    });
    m_panel->addTab(m_git, "Git");
    auto jumpToResult = [this](QTreeWidgetItem *item)
    {
        const QString path = item->data(0, Qt::UserRole).toString();
        if (path.isEmpty())
        {
            if (!m_searchOrigin || m_tabs->indexOf(m_searchOrigin) < 0) return;
            m_tabs->setCurrentWidget(m_searchOrigin);
        }
        else if (!openSource(path)) return;
        currentEditor()->goToLine(item->data(0, Qt::UserRole + 1).toInt(), item->data(0, Qt::UserRole + 2).toInt());
        currentEditor()->setFocus();
    };
    connect(m_results, &QTreeWidget::itemClicked, this, jumpToResult);
    connect(m_results, &QTreeWidget::itemActivated, this, jumpToResult);
    // VS Code's panel header: filter, collapse all, maximize and close on the right of the tabs.
    auto *panelActions = new QWidget;
    auto *panelLayout = new QHBoxLayout(panelActions);
    panelLayout->setContentsMargins(0, 0, 6, 0);
    panelLayout->setSpacing(2);
    auto *filter = m_problemFilter = new QLineEdit;
    filter->setObjectName("problemFilter");
    filter->setPlaceholderText("Filter problems");
    filter->setFixedWidth(150);
    filter->setClearButtonEnabled(true);
    connect(filter, &QLineEdit::textChanged, this, [this](const QString &text)
    {
        for (int i = 0; i < m_problemsView->topLevelItemCount(); ++i)
        {
            auto *group = m_problemsView->topLevelItem(i);
            bool fileMatches = group->text(0).contains(text, Qt::CaseInsensitive);
            int shown = 0;
            for (int j = 0; j < group->childCount(); ++j)
            {
                bool match = fileMatches || group->child(j)->text(0).contains(text, Qt::CaseInsensitive);
                group->child(j)->setHidden(!match);
                shown += match;
            }
            group->setHidden(group->childCount() && !shown);
        }
    });
    auto panelButton = [&](const char *svg, const QString &tip)
    {
        auto *button = new QToolButton;
        button->setObjectName("panelAction");
        button->setIcon(QIcon(svgPixmap(svg, "#BEC9C6", 16)));
        button->setToolTip(tip);
        button->setAccessibleName(tip.section(" · ", 0, 0));
        panelLayout->addWidget(button);
        return button;
    };
    panelLayout->addWidget(filter);
    auto *collapse = m_collapseProblems = panelButton(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.2"><rect x="2.5" y="2.5" width="11" height="11" rx="1.5"/><path d="M5.5 8h5"/></svg>)", "Collapse all");
    connect(collapse, &QToolButton::clicked, m_problemsView, &QTreeWidget::collapseAll);
    auto *maximize = m_panelMaximize = panelButton(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.2" stroke-linecap="round"><path d="M4 10l4-4 4 4"/></svg>)", "Maximize panel");
    connect(maximize, &QToolButton::clicked, this, &Window::toggleMaximizePanel);
    auto *closePanel = panelButton(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16"><path d="M4.5 4.5l7 7m0-7l-7 7" stroke="currentColor" stroke-width="1.2" stroke-linecap="round" fill="none"/></svg>)", "Close panel · Ctrl+J");
    connect(closePanel, &QToolButton::clicked, this, [this] { if (m_panelMaximized) toggleMaximizePanel(); m_panel->hide(); });
    m_panel->setCornerWidget(panelActions, Qt::TopRightCorner);
    connect(m_panel, &QTabWidget::currentChanged, this, [this](int)
    {
        updatePanelActions();
        if (!m_vertical) return;
        if (m_panel->currentWidget() == m_git) m_git->refresh();
        else if (m_panel->currentWidget() == m_agent) m_agent->refresh();
        else return;
        // Give diffs and terminal sessions enough vertical room.
        if (m_panelCollapsed) setPanelCollapsed(false);
        if (const QList<int> sizes = m_vertical->sizes(); !m_panelMaximized && sizes.size() == 2)
        {
            const int total = sizes[0] + sizes[1], wanted = total * 45 / 100;
            if (sizes[1] < wanted) m_vertical->setSizes({total - wanted, wanted});
        }
    });
    updatePanelActions();
    setProblems({}, {}); // shows the empty-state line
    // The build log opens under the editor only, like VS Code's panel inside the editor column.
    m_vertical = new QSplitter(Qt::Vertical);
    m_vertical->addWidget(m_tabs);
    m_vertical->addWidget(m_panel);
    m_vertical->setStretchFactor(0, 1);
    m_vertical->setStretchFactor(1, 0);
    m_vertical->setChildrenCollapsible(false);
    setPanelCollapsed(true);
    connect(m_panel, &QTabWidget::tabBarClicked, this, [this] { if (m_panelCollapsed) setPanelCollapsed(false); });
    m_horizontal = new QSplitter;
    m_horizontal->addWidget(m_side);
    m_horizontal->addWidget(m_vertical);
    m_horizontal->addWidget(m_pdfPane);
    m_horizontal->setSizes({200, 540, 540});
    m_horizontal->setStretchFactor(0, 0);
    m_horizontal->setStretchFactor(1, 1);
    m_horizontal->setStretchFactor(2, 1);
    m_horizontal->setChildrenCollapsible(false);
    for (auto *splitter : {m_horizontal, m_vertical}) splitter->setHandleWidth(1); // hairlines between flush panes
    auto *row = m_row = new QHBoxLayout;
    row->setSpacing(0);
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(m_horizontal);
    layout->addLayout(row, 1); // the top bar keeps its height; panes take the rest
    setCentralWidget(central);
    qApp->installEventFilter(this); // last: eventFilter uses the widgets built above
    connect(&m_runner, &BuildRunner::output, this, [this](const QString &text)
    {
        auto *bar = m_log->verticalScrollBar();
        const bool atBottom = bar->value() >= bar->maximum();
        QTextCursor cursor(m_log->document());
        cursor.movePosition(QTextCursor::End);
        cursor.insertText(text);
        if (atBottom) bar->setValue(bar->maximum());
    });
    m_buildTimer.setInterval(1000);
    connect(&m_buildTimer, &QTimer::timeout, this, [this]
    {
        const qint64 seconds = std::max<qint64>(1, qRound(m_buildElapsed.elapsed() / 1000.0));
        m_status->setText(QString("%1 %2 s").arg(m_buildLabel).arg(seconds));
    });
    connect(&m_runner, &BuildRunner::finished, this, [this](bool success, const QString &pdf)
    {
        m_buildTimer.stop();
        m_build->setIcon(m_runIcon);
        m_build->setText("Build");
        m_build->setToolTip("Build · F5");
        if (m_runner.cancelled()) { m_pendingSyncAfterBuild = false; keepStatus("Build stopped"); return; }
        // Always the latest log: when nothing changed, latexmk does not rerun and keeps the old
        // one, which still describes the document.
        QList<Problem> problems;
        QString directory = QFileInfo(QFileInfo(pdf).absolutePath()).absolutePath();
        QFile log(QFileInfo(pdf).absolutePath() + '/' + QFileInfo(pdf).completeBaseName() + ".log");
        if (isTypst(m_lastRoot))
        {
            static const QRegularExpression diagnostic(R"(^(.+?):(\d+):\d+: (error|warning): (.+)$)",
                QRegularExpression::MultilineOption);
            for (auto it = diagnostic.globalMatch(m_log->toPlainText()); it.hasNext();)
            {
                const auto m = it.next();
                problems.append({QDir::cleanPath(QDir(directory).absoluteFilePath(m.captured(1))),
                    m.captured(2).toInt(), m.captured(3) == "error", m.captured(4)});
            }
        }
        else if (!pdf.isEmpty() && log.open(QIODevice::ReadOnly))
            problems = BuildRunner::parseLog(QString::fromUtf8(log.readAll()), directory);
        setProblems(problems, directory, success);
        styleProblemCounters(m_errorCount, m_warningCount, true, success);
        int errors = int(std::count_if(problems.cbegin(), problems.cend(), [](const Problem &p) { return p.error; }));
        int warnings = int(problems.size()) - errors;
        m_status->setStyleSheet(success ? QString() : themed("color:#FFB4AB;"));
        if (success)
            keepStatus(warnings ? QString("Build succeeded · %1 warning%2").arg(warnings).arg(warnings == 1 ? "" : "s") : "Build succeeded");
        else
            keepStatus(errors ? QString("Build failed: %1 error%2 · F8 to go to the first").arg(errors).arg(errors == 1 ? "" : "s")
                                     : "Build failed: see Output");
        // nonstopmode still writes a PDF after most errors; show it so the edits are visible.
        const QFileInfo pdfInfo(pdf);
        const bool rewritten = pdfInfo.exists()
            && (!m_buildPdfExisted || pdfInfo.lastModified() != m_buildPdfMtime || pdfInfo.size() != m_buildPdfSize);
        m_pendingSyncAfterBuild = success && !isTypst(m_lastRoot) && syncAfterBuild();
        if (success || (!isTypst(m_lastRoot) && pdfInfo.exists() && (m_pdf->path().isEmpty() || rewritten)))
            openPdf(pdf);
        else if (!success && !m_pdf->path().isEmpty() && m_pdfPages > 0)
        {
            m_pdfStale = true;
            updatePageCountLabel();
        }
        if (!success)
        {
            m_panel->setCurrentWidget(errors ? static_cast<QWidget *>(m_problemsView) : m_log);
            m_panel->show();
            setPanelCollapsed(false);
        }
        emit buildFinished(success);
    });
    connect(m_pdf, &PdfView::documentReady, this, [this](int pages)
    {
        m_pdfPages = pages;
        setPdfLoaded(pages > 0);
        m_page->setMaximum(std::max(1, pages));
        updatePageCountLabel();
        // As wide as its digits, so "1 / 12" reads as one phrase from the left edge, not a box with a gap.
        m_page->setFixedWidth(m_page->fontMetrics().horizontalAdvance(QString(QString::number(std::max(1, pages)).size(), '0')) + 8);
        if (m_pendingPage) { m_pdf->goToPage(m_pendingPage, m_pendingY); m_pendingPage = 0; }
        if (std::exchange(m_pendingSyncAfterBuild, false)) forwardSync();
    });
    connect(m_pdf, &PdfView::loadFailed, this, [this](const QString &error) { m_pendingSyncAfterBuild = false; m_status->setText(error); setPdfLoaded(false); });
    connect(m_pdf, &PdfView::pageChanged, this, [this](int page)
    {
        QSignalBlocker blocker(m_page); m_page->setValue(page);
    });
    connect(m_pdf, &PdfView::sourceRequested, this, &Window::inverseSync);
    // External edits (e.g. an AI agent) reload silently; tools that write in bursts are coalesced.
    m_sourceReload.setSingleShot(true); m_sourceReload.setInterval(200);
    connect(&m_sourceWatcher, &QFileSystemWatcher::fileChanged, this, [this](const QString &path)
    {
        m_changedSources.insert(path);
        m_sourceReload.start();
    });
    connect(&m_sourceReload, &QTimer::timeout, this, [this]
    {
        const auto paths = std::exchange(m_changedSources, {});
        for (int i = 0; i < m_tabs->count(); ++i)
            if (auto *editor = qobject_cast<Editor *>(m_tabs->widget(i)); editor && paths.contains(editor->property("path").toString()))
                reloadSource(editor);
    });
    connect(&m_sourceWatcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString &)
    {
        for (int i = 0; i < m_tabs->count(); ++i)
        {
            auto *editor = qobject_cast<Editor *>(m_tabs->widget(i));
            if (!editor) continue;
            QString path = editor->property("path").toString();
            if (!path.isEmpty() && QFileInfo::exists(path) && !m_sourceWatcher.files().contains(path))
            {
                watchSource(path);
                reloadSource(editor);
            }
        }
    });
    m_reload.setSingleShot(true); m_reload.setInterval(250);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, &m_reload, qOverload<>(&QTimer::start));
    connect(&m_reload, &QTimer::timeout, this, [this]
    {
        if (!QFileInfo::exists(m_pdf->path()) || m_runner.running()) return;
        if (!m_watcher.files().contains(m_pdf->path())) m_watcher.addPath(m_pdf->path());
        m_pdf->open(m_pdf->path());
    });
    newDocument();
}

Editor *Window::currentEditor() const { return qobject_cast<Editor *>(m_tabs->currentWidget()); }

// Decodes a source file; empty error means success. Shared by open and external-change reload.
static QString decodeSource(const QByteArray &bytes, QString &text)
{
    QStringDecoder decoder(QStringDecoder::Utf8, QStringConverter::Flag::Stateless);
    text = decoder(bytes);
    if (decoder.hasError()) return "Only UTF-8 sources are supported; convert the encoding first.";
    QByteArray endings = bytes;
    const bool crlf = endings.contains("\r\n");
    endings.replace("\r\n", "");
    if (int(crlf) + int(endings.contains('\r')) + int(endings.contains('\n')) > 1)
        return "Source contains mixed line endings; convert them to LF or CRLF first to avoid changing bytes on save.";
    if (text.contains(QChar::LineSeparator) || text.contains(QChar::ParagraphSeparator))
        return "Source contains Unicode line separators U+2028/U+2029; convert them to LF or CRLF first.";
    return {};
}

static QString lineEndingOf(const QByteArray &bytes)
{
    return bytes.contains("\r\n") ? "\r\n" : !bytes.contains("\n") && bytes.contains("\r") ? "\r" : "\n";
}

static QByteArray sourceHash(const QByteArray &bytes)
{
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
}

void Window::setSelectionBar(bool on)
{
    m_selectionBarAction->setChecked(on);
    Editor::selectionBarEnabled = on;
}

void Window::setWordWrap(bool on)
{
    m_wordWrap = on;
    m_wrapAction->setChecked(on);
    for (int i = 0; i < m_tabs->count(); ++i)
        if (auto *editor = qobject_cast<Editor *>(m_tabs->widget(i))) editor->setWordWrap(on);
}

void Window::watchSource(const QString &path)
{
    // Atomic writers replace the inode, which drops the watch, so it is re-added after every change.
    if (QFileInfo::exists(path) && !m_sourceWatcher.files().contains(path)) m_sourceWatcher.addPath(path);
    QString dir = QFileInfo(path).absolutePath();
    if (QDir(dir).exists() && !m_sourceWatcher.directories().contains(dir)) m_sourceWatcher.addPath(dir);
}

void Window::reloadSource(Editor *editor)
{
    QString path = editor->property("path").toString(), name = QFileInfo(path).fileName();
    watchSource(path);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { m_status->setText(name + " was removed or renamed on disk."); return; }
    QByteArray bytes = file.readAll();
    const QByteArray hash = sourceHash(bytes);
    if (hash == editor->property("diskHash").toByteArray())
    {
        editor->setProperty("mtime", QFileInfo(path).lastModified());
        if (editor->property("conflict").toBool())
        {
            editor->setProperty("conflict", false);
            setTabTitle(editor);
        }
        return;
    }
    QString text, error = decodeSource(bytes, text);
    if (!error.isEmpty()) { m_status->setText(name + " changed on disk: " + error); return; }
    text.replace("\r\n", "\n").replace('\r', '\n');
    QString current = editor->document()->toRawText();
    current.replace(QChar::ParagraphSeparator, QChar::LineFeed);
    if (text == current)
    {
        editor->setProperty("bom", bytes.startsWith("\xef\xbb\xbf"));
        editor->setProperty("lineEnding", lineEndingOf(bytes));
        editor->setProperty("mtime", QFileInfo(path).lastModified());
        editor->setProperty("diskHash", hash);
        editor->setProperty("conflict", false);
        setTabTitle(editor);
        if (editor == currentEditor()) updatePosition();
        return;
    }
    if (editor->document()->isModified())
    {
        // Never discard unsaved edits; saving still asks before overwriting the newer file.
        editor->setProperty("conflict", true);
        setTabTitle(editor);
        keepStatus(name + " changed on disk, but has unsaved edits here; not reloaded.");
        return;
    }
    checkpoint(path, current, "External");
    // Replace only the changed middle so the cursor, scroll position and undo history stay useful.
    qsizetype prefix = 0, suffix = 0;
    qsizetype limit = std::min(text.size(), current.size());
    while (prefix < limit && text[prefix] == current[prefix]) ++prefix;
    while (suffix < limit - prefix && text[text.size() - 1 - suffix] == current[current.size() - 1 - suffix]) ++suffix;
    QTextCursor cursor(editor->document());
    cursor.setPosition(prefix);
    cursor.setPosition(current.size() - suffix, QTextCursor::KeepAnchor);
    cursor.insertText(text.mid(prefix, text.size() - prefix - suffix));
    editor->markChanged(prefix, text.size() - suffix);
    editor->setProperty("bom", bytes.startsWith("\xef\xbb\xbf"));
    editor->setProperty("lineEnding", lineEndingOf(bytes));
    editor->setProperty("mtime", QFileInfo(path).lastModified());
    editor->setProperty("diskHash", hash);
    editor->document()->setModified(false);
    editor->setProperty("conflict", false);
    setTabTitle(editor);
    const QString reloaded = "Reloaded " + name + " (changed on disk) · Ctrl+Alt+D to review · Ctrl+Z to undo";
    keepStatus(reloaded);
    QTimer::singleShot(8000, this, [this, reloaded] { if (m_status->text() == reloaded) m_status->clear(); });
}

void Window::searchProject(const QString &query, bool references)
{
    if (query.isEmpty()) { m_status->setText("Place the cursor on a label or reference"); return; }
    delete m_searchTimer;
    m_results->clear();
    m_searchOrigin = currentEditor();
    const bool workspace = !references && !m_workspace.isEmpty();
    bool complete = true;
    const auto files = workspace ? QList<ProjectSource>{} : currentEditor()->projectSources(&complete);
    const QDir base = workspace ? QDir(m_workspace) : QFileInfo(files.first().path).absoluteDir();
    auto scan = [this, base, references, query](const QString &path, const QString &text)
    {
        const QString name = path.isEmpty() ? "Untitled" : base.relativeFilePath(path);
        int line = 1, start = 0, end = text.indexOf('\n');
        auto append = [&](int pos)
        {
            if (m_results->topLevelItemCount() >= 5000) return false;
            while (end >= 0 && end < pos)
            {
                ++line;
                start = end + 1;
                end = text.indexOf('\n', start);
            }
            if (end < 0) end = text.size();
            int left = std::max(start, pos - 60);
            auto *item = new QTreeWidgetItem(m_results);
            item->setText(0, QString("%1:%2:%3    %4").arg(name).arg(line).arg(pos - start + 1)
                .arg(text.mid(left, std::min(200, end - left)).trimmed()));
            item->setData(0, Qt::UserRole, path);
            item->setData(0, Qt::UserRole + 1, line);
            item->setData(0, Qt::UserRole + 2, pos - start);
            return true;
        };
        if (references)
        {
            for (const auto &hit : Editor::labelHits(text))
                if (!hit.definition && hit.key == query && !append(hit.start)) break;
        }
        else
        {
            int pos = 0;
            while ((pos = text.indexOf(query, pos, Qt::CaseInsensitive)) >= 0 && append(pos)) pos += query.size();
        }
    };
    m_panel->setCurrentWidget(m_results);
    m_panel->show();
    if (m_panelCollapsed) setPanelCollapsed(false);
    auto finish = [this, query, references](bool complete)
    {
        const int count = m_results->topLevelItemCount();
        const QString noun = references ? (count == 1 ? "reference" : "references") : (count == 1 ? "match" : "matches");
        m_results->setHeaderLabel(QString("%1 %2 for “%3”%4").arg(count)
            .arg(noun, query, complete && count < 5000 ? "" : " (partial results)"));
    };
    if (!workspace)
    {
        for (const auto &file : files) scan(file.path, file.text);
        finish(complete);
        return;
    }

    QHash<QString, QString> open;
    for (auto *editor : findChildren<Editor *>()) open.insert(editor->property("path").toString(), editor->toPlainText());
    auto it = std::make_shared<QDirIterator>(m_workspace,
        QStringList{"*.tex", "*.typ", "*.bib", "*.sty", "*.cls", "*.ltx", "*.tikz", "*.md", "*.txt"},
        QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
    m_results->setHeaderLabel("Searching…");
    m_searchTimer = new QTimer(this);
    connect(m_searchTimer, &QTimer::timeout, this, [this, it, open, scan, finish, complete]() mutable
    {
        QElapsedTimer batch;
        batch.start();
        while (it->hasNext() && m_results->topLevelItemCount() < 5000)
        {
            if (batch.elapsed() >= 8) return;
            const QString path = it->next();
            if (open.contains(path)) { scan(path, open.value(path)); continue; }
            QFile file(path);
            QString text;
            if (!file.open(QIODevice::ReadOnly) || !decodeSource(file.readAll(), text).isEmpty() || file.error() != QFile::NoError)
            { complete = false; continue; }
            scan(path, text.replace("\r\n", "\n").replace('\r', '\n'));
        }
        m_searchTimer->stop();
        m_searchTimer->deleteLater();
        finish(complete);
    });
    m_searchTimer->start(0);
}

QString Window::renameLabel(const QString &key, const QString &replacement)
{
    static const QRegularExpression invalid(R"([\s{},\\%#$&^~\x00-\x1f])");
    if (key.isEmpty() || replacement.isEmpty() || replacement.contains(invalid)) return "Invalid label name";
    auto *origin = currentEditor();
    bool complete;
    const auto files = origin->projectSources(&complete);
    if (!complete) return "Cannot rename across an incomplete project";
    int definitions = 0;
    struct Change { ProjectSource file; QList<int> positions; Editor *editor = nullptr; };
    QList<Change> changes;
    for (const auto &file : files)
    {
        QList<int> positions;
        for (const auto &hit : Editor::labelHits(file.text))
        {
            if (hit.key == replacement) return "New label name already in use";
            if (hit.key != key) continue;
            definitions += hit.definition;
            positions << hit.start;
        }
        if (!positions.isEmpty()) changes.append({file, positions});
    }
    if (definitions != 1) return "Rename requires exactly one label definition";
    // Validate every buffer before modifying any of them.
    QSet<Editor *> seen;
    for (auto &change : changes)
    {
        if (!change.file.path.isEmpty() && !openSource(change.file.path))
        {
            m_tabs->setCurrentWidget(origin);
            return "Cannot open " + change.file.path;
        }
        change.editor = currentEditor();
        if (seen.contains(change.editor) || change.editor->isReadOnly() || change.editor->toPlainText() != change.file.text)
        {
            m_tabs->setCurrentWidget(origin);
            return "Source changed or unavailable: " + change.file.path;
        }
        seen.insert(change.editor);
    }
    m_tabs->setCurrentWidget(origin);
    for (const auto &change : changes)
    {
        QTextCursor cursor(change.editor->document());
        cursor.beginEditBlock();
        for (auto it = change.positions.crbegin(); it != change.positions.crend(); ++it)
        {
            cursor.setPosition(*it);
            cursor.setPosition(*it + key.size(), QTextCursor::KeepAnchor);
            cursor.insertText(replacement);
        }
        cursor.endEditBlock();
    }
    m_status->setText(QString("Renamed in %1 file(s) · Review and save each tab").arg(changes.size()));
    return {};
}

void Window::refreshOutline()
{
    m_outlineTimer.stop();
    m_outline->clear();
    auto *editor = currentEditor();
    if (!editor) return;
    const auto files = editor->projectSources();
    const QDir base = QFileInfo(files.first().path).absoluteDir();
    for (const auto &file : files)
    {
        auto *group = m_outline->invisibleRootItem();
        if (files.size() > 1)
        {
            group = new QTreeWidgetItem(group, {base.relativeFilePath(file.path)});
            group->setData(0, Qt::UserRole + 2, file.path);
            group->setData(0, Qt::UserRole, 1);
            group->setData(0, Qt::UserRole + 1, -1);
        }
        QList<QPair<int, QTreeWidgetItem *>> parents;
        for (const auto &entry : Editor::outline(file.text, editor->typst()))
        {
            if (entry.kind == OutlineEntry::Section)
                while (!parents.isEmpty() && parents.last().first >= entry.level) parents.removeLast();
            auto *item = parents.isEmpty() ? new QTreeWidgetItem(group) : new QTreeWidgetItem(parents.last().second);
            static const QStringList prefixes = {"", "label  ", "file  ", "TODO  "};
            static const QStringList colors = {"#BEC9C6", "#79BFD6", "#B294BB", "#CCA700"};
            item->setText(0, prefixes[entry.kind] + (entry.title.isEmpty() ? "…" : entry.title));
            item->setForeground(0, themeColor(colors[entry.kind]));
            item->setData(0, Qt::UserRole, entry.line);
            item->setData(0, Qt::UserRole + 1, entry.kind);
            item->setData(0, Qt::UserRole + 2, file.path);
            item->setToolTip(0, QString("Line %1").arg(entry.line));
            if (entry.kind == OutlineEntry::Section) parents.append({entry.level, item});
        }
    }
    m_outline->expandAll();
    syncOutline();
}

void Window::openWorkspace(const QString &directory)
{
    QFileInfo info(directory);
    if (!info.isDir()) return;
    m_workspace = QDir::cleanPath(info.absoluteFilePath()); // no trailing slash, so the folder has a name
    m_files->setRootIndex(m_fileModel->setRootPath(m_workspace));
    m_expandedFolders.clear();
    m_collapseButton->setEnabled(false);
    if (m_git->isVisible()) m_git->refresh();
    m_rootButton->setText(QFileInfo(m_workspace).fileName());
    m_rootButton->setToolTip(m_workspace);
    showSide(m_files, false);
    if (auto *editor = currentEditor()) setTabTitle(editor);
}

// The side bar toggle (Ctrl+Shift+O) closes the side bar when its view is already showing; the segments only switch views.
void Window::showSide(QWidget *page, bool toggle)
{
    QWidget *shown = page != m_files ? page : m_workspace.isEmpty() ? m_noFolder : m_files->parentWidget();
    bool close = toggle && m_side->isVisible() && m_sideStack->currentWidget() == shown;
    m_side->setVisible(!close);
    m_sideStack->setCurrentWidget(shown);
    m_filesButton->setChecked(!close && page == m_files);
    m_outlineButton->setChecked(!close && page == m_outline);
    if (!close && page == m_outline) refreshOutline();
}

void Window::toggleZen()
{
    if (!m_zenHidden.isEmpty())
    {
        for (auto &widget : m_zenHidden) if (widget) widget->show();
        m_zenHidden.clear();
        m_zenHint->hide();
        m_row->setContentsMargins(0, 0, 0, 0);
        return;
    }
    if (!m_zenHint)
    {
        m_zenHint = new QLabel("Esc to leave Focus", this);
        m_zenHint->setStyleSheet(themed("color:#BEC9C6; font-size:11px;"));
        m_zenHint->adjustSize();
    }
    for (QWidget *widget : {m_side, m_pdfPane, static_cast<QWidget *>(m_panel), m_topBar, static_cast<QWidget *>(statusBar())})
        if (widget && widget->isVisible()) { m_zenHidden << widget; widget->hide(); }
    if (!m_zenHidden.isEmpty())
    {
        placeZen();
        m_zenHint->move(width() - m_zenHint->width() - 18, height() - m_zenHint->height() - 8); // bottom right: the status bar is hidden
        m_zenHint->show();
        m_zenHint->raise();
    }
    if (auto *editor = currentEditor()) editor->setFocus();
}

void Window::setPanelCollapsed(bool on)
{
    m_panelCollapsed = on;
    const int strip = m_panel->tabBar()->sizeHint().height() + 12;
    m_panel->setMaximumHeight(on ? strip : QWIDGETSIZE_MAX);
    // The splitter keeps the old height for a capped widget and leaves it empty; hand it to the editor.
    if (on) { m_vertical->setSizes({10000, strip}); return; }
    const QList<int> sizes = m_vertical->sizes();
    const int total = sizes.value(0) + sizes.value(1);
    if (sizes.value(1) < 120 && total > 400) m_vertical->setSizes({total - 170, 170});
}

void Window::setPdfLoaded(bool loaded)
{
    // Without a document the bar says so and nothing else: no page, zoom or toggles to press.
    for (auto *child : m_pdfBar->findChildren<QWidget *>(Qt::FindDirectChildrenOnly)) child->setVisible(loaded || child == m_pageCount);
    if (!loaded)
    {
        m_pdfPages = 0;
        m_pdfStale = false;
        updatePageCountLabel();
    }
}

void Window::updatePageCountLabel()
{
    if (m_pdfPages <= 0)
    {
        m_pageCount->setTextFormat(Qt::PlainText);
        m_pageCount->setText("No PDF");
        m_pageCount->setToolTip({});
        return;
    }
    if (m_pdfStale)
    {
        m_pageCount->setTextFormat(Qt::RichText);
        m_pageCount->setText(QString("/ %1<span style=\"color:%2;\"> · last good build</span>")
            .arg(m_pdfPages).arg(themeColor("#BEC9C6").name()));
        m_pageCount->setToolTip("The last build failed; showing the PDF from the last good build.");
    }
    else
    {
        m_pageCount->setTextFormat(Qt::PlainText);
        m_pageCount->setText("/ " + QString::number(m_pdfPages));
        m_pageCount->setToolTip({});
    }
}

void Window::openRecent(const QString &path)
{
    if (QFileInfo(path).isDir()) { openWorkspace(path); addRecent(path); QSettings().setValue("workspace", m_workspace); }
    else if (QFileInfo(path).suffix().compare("pdf", Qt::CaseInsensitive) == 0) openPdf(path);
    else openSource(path);
}

// First run and new windows: an empty Untitled tab offers the ways in, each with its key.
void Window::updateWelcome()
{
    auto *editor = currentEditor();
    const bool show = editor && editor->property("path").toString().isEmpty() && editor->document()->isEmpty();
    if (!show) { if (m_welcome) m_welcome->hide(); return; }
    if (!m_welcome || m_welcome->parentWidget() != editor->viewport())
    {
        delete m_welcome;
        m_welcome = new QFrame(editor->viewport());
        m_welcome->setObjectName("welcome");
        auto *layout = new QVBoxLayout(m_welcome);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(2);
        auto *title = new QLabel("Start a document");
        title->setObjectName("welcomeTitle");
        auto *hint = new QLabel("Type here, or open your work.");
        hint->setObjectName("welcomeHint");
        layout->addWidget(title);
        layout->addWidget(hint);
        layout->addSpacing(10);
        auto row = [&](const QString &text, const QString &keys, auto handler, const QString &tip = {})
        {
            auto *button = new QPushButton;
            button->setObjectName("welcomeAction");
            button->setToolTip(tip);
            button->setCursor(Qt::PointingHandCursor);
            auto *rowLayout = new QHBoxLayout(button);
            rowLayout->setContentsMargins(8, 0, 8, 0);
            auto *name = new QLabel(text);
            name->setObjectName("welcomeName");
            auto *key = new QLabel(keys);
            key->setObjectName("welcomeKey");
            for (auto *label : {name, key}) label->setAttribute(Qt::WA_TransparentForMouseEvents);
            rowLayout->addWidget(name);
            rowLayout->addStretch();
            rowLayout->addWidget(key);
            button->setMinimumSize(320, 28);
            connect(button, &QPushButton::clicked, this, handler);
            layout->addWidget(button);
            return button;
        };
        auto trigger = [this](const QString &name) { for (QAction *action : actions()) if (action->text() == name) { action->trigger(); return; } };
        row("Open folder…", "Ctrl+Alt+O", [trigger] { trigger("Open folder…"); });
        row("Open file…", "Ctrl+O", [trigger] { trigger("Open file…"); });
        QPushButton *fromTemplate = row("New from template…", "", [] {}); // opens the template menu below it
        connect(fromTemplate, &QPushButton::clicked, this, [this, fromTemplate] { m_templatesMenu->popup(fromTemplate->mapToGlobal(QPoint(0, fromTemplate->height()))); });
        row("Command palette", "Ctrl+K", [this] { showPalette(false); });
        if (!m_recent.isEmpty())
        {
            layout->addSpacing(12);
            auto *recentTitle = new QLabel("Recent");
            recentTitle->setObjectName("welcomeHint");
            layout->addWidget(recentTitle);
            for (const QString &path : m_recent.mid(0, 5))
            {
                QString parent = QDir::toNativeSeparators(QFileInfo(path).absolutePath()).replace(QDir::homePath(), "~");
                // The folder is a hint; keep the row one line wide, eliding the middle of long paths.
                parent = fontMetrics().elidedText(parent, Qt::ElideMiddle, 280 - fontMetrics().horizontalAdvance(QFileInfo(path).fileName()));
                row(QFileInfo(path).fileName(), parent, [this, path] { openRecent(path); }, QDir::toNativeSeparators(path));
            }
        }
        m_welcome->adjustSize();
    }
    placeWelcome();
    m_welcome->show();
    m_welcome->raise();
}

void Window::placeWelcome()
{
    if (!m_welcome) return;
    QWidget *area = m_welcome->parentWidget();
    m_welcome->move(std::max(16, (area->width() - m_welcome->width()) / 2), std::max(24, (area->height() - m_welcome->height()) / 3));
}

// Focus mode: the editor as a centred column of readable width, not a full-width sheet.
void Window::placeZen()
{
    int side = std::max(0, (width() - 1000) / 2);
    m_row->setContentsMargins(side, 0, side, 0);
}

void Window::noteLocation()
{
    auto *editor = currentEditor();
    if (!editor) return;
    Place here{editor, editor->lineNumber()};
    if (!m_navigating && m_here.editor && (m_here.editor != editor || qAbs(m_here.line - here.line) > 10))
    {
        m_back.append(m_here);
        if (m_back.size() > 50) m_back.removeFirst();
        m_forward.clear();
    }
    m_here = here;
    m_backButton->setEnabled(!m_back.isEmpty());
    m_forwardButton->setEnabled(!m_forward.isEmpty());
}

void Window::navigate(bool forward)
{
    auto &from = forward ? m_forward : m_back;
    auto &to = forward ? m_back : m_forward;
    while (!from.isEmpty())
    {
        Place place = from.takeLast();
        if (!place.editor || m_tabs->indexOf(place.editor) < 0) continue; // its tab was closed
        to.append(m_here);
        m_navigating = true;
        m_tabs->setCurrentWidget(place.editor);
        place.editor->goToLine(place.line);
        noteLocation();
        m_navigating = false;
        return;
    }
}

void Window::showPalette(bool files)
{
    QList<PaletteItem> items;
    if (!files)
    {
        for (QAction *top : m_menuBar->actions())
        {
            QMenu *menu = top->menu();
            if (!menu) continue;
            const QString group = QString(menu->title()).remove('&');
            for (QAction *action : menu->actions())
                if (!action->isSeparator() && !action->menu() && action->isEnabled() && !action->text().isEmpty())
                    items.append({QString(action->text()).remove('&'), group, action->shortcut().toString(QKeySequence::NativeText),
                                  [action] { action->trigger(); }});
        }
        m_palette->open("Type a command…", "Commands  ·  Ctrl+P for files", items);
        return;
    }
    auto *editor = currentEditor();
    if (editor)
        for (const auto &entry : Editor::outline(editor->toPlainText(), editor->typst()))
            if (entry.kind == OutlineEntry::Section && !entry.title.isEmpty())
                items.append({entry.title, "Section", QString("line %1").arg(entry.line),
                              [editor, line = entry.line] { if (editor) editor->goToLine(line); }});
    QSet<QString> seen;
    auto addFile = [&](const QString &path, const QString &label, const QString &group)
    {
        if (seen.contains(path)) return;
        seen.insert(path);
        items.append({label, group, QString(), [this, path]
        {
            if (path.endsWith(".pdf", Qt::CaseInsensitive)) openPdf(path); else openSource(path);
        }});
    };
    for (int i = 0; i < m_tabs->count(); ++i)
        if (QString path = m_tabs->widget(i)->property("path").toString(); !path.isEmpty())
            addFile(path, QFileInfo(path).fileName(), "Open");
    if (!m_workspace.isEmpty())
    {
        static const QStringList suffixes = {"tex", "ltx", "typ", "bib", "sty", "cls", "bst", "dtx", "md", "txt", "pdf"};
        const QDir base(m_workspace);
        int count = 0;
        for (QDirIterator it(m_workspace, QDir::Files, QDirIterator::Subdirectories); it.hasNext() && count < 5000;)
        {
            QString path = it.next();
            if (!suffixes.contains(QFileInfo(path).suffix().toLower())) continue;
            addFile(path, base.relativeFilePath(path), "File");
            ++count;
        }
    }
    m_palette->open("Open a file or jump to a section…", "Files and outline  ·  Ctrl+K for commands", items);
}

void Window::updatePosition()
{
    auto *editor = currentEditor();
    if (!editor) { m_position->clear(); return; }
    const QString ending = editor->property("lineEnding").toString();
    m_position->setText(QString("Ln %1, Col %2  ·  %3").arg(editor->lineNumber()).arg(editor->textCursor().positionInBlock() + 1)
        .arg(ending == "\r\n" ? "CRLF" : ending == "\r" ? "CR" : "LF"));
}

void Window::syncOutline()
{
    auto *editor = currentEditor();
    if (!editor) return;
    int line = editor->lineNumber();
    QTreeWidgetItem *best = nullptr;
    // The last section starting at or above the cursor line is where the cursor is, as in TeXstudio's structure view.
    for (QTreeWidgetItemIterator it(m_outline); *it; ++it)
        if ((*it)->data(0, Qt::UserRole + 2).toString() == editor->property("path").toString()
            && (*it)->data(0, Qt::UserRole + 1) == OutlineEntry::Section && (*it)->data(0, Qt::UserRole).toInt() <= line) best = *it;
    if (best && best != m_outline->currentItem()) m_outline->setCurrentItem(best);
}

Editor *Window::newDocument(const QString &text)
{
    auto *editor = new Editor;
    editor->addAction(m_renameLabel);
    editor->setPlainText(text);
    editor->document()->setModified(false);
    int index = m_tabs->addTab(editor, "Untitled");
    // × and the file icon share one 16 px slot: the icon, or × under the pointer, or • when modified.
    auto *lead = new QWidget;
    auto *leadLayout = new QHBoxLayout(lead);
    leadLayout->setContentsMargins(6, 0, 0, 0);
    leadLayout->setSpacing(4);
    auto *close = new QToolButton;
    close->setObjectName("tabClose");
    close->setIconSize(QSize(12, 12));
    close->setAutoRaise(true);
    close->setToolTip("Close · Ctrl+W");
    close->setAccessibleName("Close tab");
    connect(close, &QToolButton::clicked, this, [this, editor] { closeTab(m_tabs->indexOf(editor)); });
    auto *icon = new QLabel;
    icon->setAttribute(Qt::WA_TransparentForMouseEvents); // clicks select the tab
    leadLayout->addWidget(close);
    leadLayout->addWidget(icon);
    icon->setFixedSize(16, 16);
    close->setFixedSize(16, 16);
    close->hide();
    lead->setFixedSize(lead->sizeHint()); // QTabBar would squeeze it otherwise
    m_tabs->tabBar()->setTabButton(index, QTabBar::LeftSide, lead); // left, as tabActionLocation: left
    m_tabs->setCurrentWidget(editor);
    setTabTitle(editor); // icon and × now that the left widget exists
    connect(editor->document(), &QTextDocument::modificationChanged, this, [this, editor] { setTabTitle(editor); });
    editor->setWordWrap(m_wordWrap);
    if (m_editorFont != QFont()) editor->setEditorFont(m_editorFont);
    connect(editor, &Editor::wordWrapToggled, this, &Window::setWordWrap);
    connect(editor, &Editor::agentRequested, this, &Window::askAboutSelection);
    connect(editor, &Editor::fontZoomRequested, this, [this, editor](int steps)
    {
        QFont font = editor->font();
        font.setPointSizeF(std::clamp(font.pointSizeF() + steps, 6.0, 40.0));
        setEditorFont(font);
    });
    connect(editor, &QTextEdit::textChanged, this, [this, editor] { if (editor == currentEditor()) { m_outlineTimer.start(); updateWelcome(); } });
    connect(editor, &QTextEdit::cursorPositionChanged, this, [this, editor]
    {
        if (editor == currentEditor()) syncOutline();
        if (editor != currentEditor()) return;
        updatePosition();
        noteLocation();
        if (!m_runner.running() && m_status->text() != m_statusKeep)
        {
            m_status->setStyleSheet({});
            m_status->clear(); // the right side already shows where the cursor is
        }
    });
    editor->setFocus();
    return editor;
}

void Window::keepStatus(const QString &text)
{
    m_statusKeep = text;
    m_status->setText(text);
}

void Window::setTabTitle(Editor *editor)
{
    QString path = editor->property("path").toString();
    if (!path.isEmpty()) editor->setTypst(isTypst(path));
    QString name = path.isEmpty() ? (editor->typst() ? "Untitled.typ" : "Untitled") : QFileInfo(path).fileName();
    if (m_live->editor() == editor) name += " · Live";
    int index = m_tabs->indexOf(editor);
    if (index >= 0)
    {
        // A newer file on disk that was not loaded stays marked until a save or reload settles it.
        m_tabs->setTabText(index, editor->property("conflict").toBool() ? name + " · changed on disk" : name);
        // addTab() reports the new tab as current before its left widget exists.
        if (QWidget *lead = m_tabs->tabBar()->tabButton(index, QTabBar::LeftSide))
            lead->findChild<QLabel *>()->setPixmap(fileIcon(path.isEmpty() ? "Untitled.tex" : name).pixmap(16, 16));
        m_tabs->setTabToolTip(index, path);
    }
    updateTabButtons();
    updateTabHints();
    if (editor != currentEditor()) return;
    m_engine->setVisible(!editor->typst());
    m_typstLabel->setVisible(editor->typst());
    setWindowTitle((editor->document()->isModified() ? "● " : "") + name + (m_workspace.isEmpty() ? "" : " — " + QFileInfo(m_workspace).fileName()) + " — FoliTeX");
    if (!m_workspace.isEmpty() && !path.isEmpty()) m_files->setCurrentIndex(m_fileModel->index(path));
}

bool Window::openSource(const QString &path)
{
    if (m_panelMaximized) toggleMaximizePanel();
    QFileInfo info(path);
    QString absolute = info.absoluteFilePath();
    const QString canonical = info.canonicalFilePath();
    for (int i = 0; i < m_tabs->count(); ++i)
        if (QString open = m_tabs->widget(i)->property("path").toString(); open == absolute
            || (!canonical.isEmpty() && QFileInfo(open).canonicalFilePath() == canonical))
        { m_tabs->setCurrentIndex(i); syncPdfToTab(currentEditor()); addRecent(absolute); return true; }
    QFile file(absolute);
    if (!file.open(QIODevice::ReadOnly)) { m_status->setText("Cannot open file: " + file.errorString()); return false; }
    QByteArray bytes = file.readAll();
    QString text, error = decodeSource(bytes, text);
    if (!error.isEmpty()) { m_status->setText(error); return false; }
    auto *editor = currentEditor();
    if (!editor || editor == m_live->editor() || !editor->toPlainText().isEmpty() || !editor->property("path").toString().isEmpty() || editor->document()->isModified())
        editor = newDocument();
    editor->setTypst(isTypst(absolute));
    editor->setPlainText(text);
    editor->setProperty("bom", bytes.startsWith("\xef\xbb\xbf"));
    editor->setProperty("lineEnding", lineEndingOf(bytes));
    editor->setProperty("path", absolute);
    editor->setProperty("mtime", info.lastModified());
    editor->setProperty("diskHash", sourceHash(bytes));
    editor->document()->setModified(false);
    setTabTitle(editor);
    applyProblems(editor);
    watchSource(absolute);
    addRecent(absolute);
    // Follow this tab's built PDF when one exists and differs from the shown PDF.
    syncPdfToTab(editor);
    return true;
}

void Window::syncPdfToTab(Editor *editor)
{
    if (!editor) return;
    const QString path = editor->property("path").toString();
    if (path.isEmpty()) return;
    const QString root = BuildRunner::rootFile(path);
    if (root.isEmpty()) return;
    const QString built = BuildRunner::pdfPath(root);
    if (QFileInfo::exists(built) && (m_pdf->path().isEmpty() || QFileInfo(built) != QFileInfo(m_pdf->path())))
        openPdf(built);
}

void Window::setEditorFont(const QFont &font)
{
    m_editorFont = font;
    for (int i = 0; i < m_tabs->count(); ++i)
        if (auto *editor = qobject_cast<Editor *>(m_tabs->widget(i))) editor->setEditorFont(font);
}

QString Window::templatesFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/templates";
}

QList<QPair<QString, QString>> Window::builtinTemplates()
{
    return {
        {"Article", "\\documentclass[11pt,a4paper]{article}\n\\usepackage[T1]{fontenc}\n\\usepackage{amsmath,amssymb}\n"
            "\\usepackage{graphicx}\n\\usepackage{hyperref}\n\n\\title{\u2022}\n\\author{\u2022}\n\\date{\\today}\n\n"
            "\\begin{document}\n\\maketitle\n\n\\section{\u2022}\n\u2022\n\n\\end{document}\n"},
        {"Article (Vietnamese)", "\\documentclass[12pt,a4paper]{article}\n\\usepackage[T5]{fontenc}\n\\usepackage[vietnamese]{babel}\n"
            "\\usepackage{amsmath,amssymb}\n\\usepackage{graphicx}\n\\usepackage{hyperref}\n\n\\title{\u2022}\n\\author{\u2022}\n"
            "\\date{\\today}\n\n\\begin{document}\n\\maketitle\n\n\\section{\u2022}\n\u2022\n\n\\end{document}\n"},
        {"Report", "\\documentclass[12pt,a4paper]{report}\n\\usepackage[T1]{fontenc}\n\\usepackage{amsmath,amssymb}\n"
            "\\usepackage{graphicx}\n\\usepackage{hyperref}\n\n\\title{\u2022}\n\\author{\u2022}\n\\date{\\today}\n\n"
            "\\begin{document}\n\\maketitle\n\\tableofcontents\n\n\\chapter{\u2022}\n\u2022\n\n\\end{document}\n"},
        {"Beamer presentation", "\\documentclass{beamer}\n\\usetheme{Madrid}\n\\usepackage{amsmath,amssymb}\n\\usepackage{graphicx}\n\n"
            "\\title{\u2022}\n\\author{\u2022}\n\\date{\\today}\n\n\\begin{document}\n\n\\begin{frame}\n    \\titlepage\n\\end{frame}\n\n"
            "\\begin{frame}{\u2022}\n    \\begin{itemize}\n        \\item \u2022\n    \\end{itemize}\n\\end{frame}\n\n\\end{document}\n"},
        {"Letter", "\\documentclass[11pt,a4paper]{letter}\n\\usepackage[T1]{fontenc}\n\n\\signature{\u2022}\n\\address{\u2022}\n\n"
            "\\begin{document}\n\\begin{letter}{\u2022}\n\\opening{Dear \u2022,}\n\n\u2022\n\n\\closing{Sincerely,}\n\\end{letter}\n\\end{document}\n"},
    };
}

Editor *Window::newFromTemplate(const QString &text)
{
    auto *editor = newDocument();
    editor->insertTemplate(text); // the first placeholder is selected, Tab goes to the next
    editor->setFocus();
    return editor;
}

void Window::showSettings()
{
    QDialog dialog(this);
    dialog.setWindowTitle("Settings");
    auto *form = new QFormLayout(&dialog);
    form->setContentsMargins(16, 16, 16, 12);
    form->setVerticalSpacing(10);
    auto *family = new QFontComboBox;
    family->setFontFilters(QFontComboBox::MonospacedFonts);
    family->setCurrentFont(currentEditor() ? currentEditor()->font() : font());
    auto *size = new QSpinBox;
    size->setRange(6, 40);
    size->setSuffix(" pt");
    size->setValue(qRound(currentEditor() ? currentEditor()->font().pointSizeF() : 11));
    auto *fontRow = new QHBoxLayout;
    fontRow->addWidget(family, 1);
    fontRow->addWidget(size);
    form->addRow("Editor font", fontRow);
    auto *theme = new QComboBox;
    theme->addItems({"Dark", "Light"});
    theme->setCurrentIndex(lightTheme() ? 1 : 0);
    auto *restart = new QLabel("Restart FoliTeX to apply the theme.");
    restart->setVisible(false);
    connect(theme, &QComboBox::currentIndexChanged, restart, [restart, theme] { restart->setVisible((theme->currentIndex() == 1) != lightTheme()); });
    form->addRow("Theme", theme);
    form->addRow("", restart);
    auto *engine = new QComboBox;
    for (int i = 0; i < m_engine->count(); ++i) engine->addItem(m_engine->itemText(i));
    engine->setCurrentText(m_engine->currentText());
    form->addRow("Engine", engine);
    auto *buildOnSave = new QCheckBox("Build after each Ctrl+S");
    buildOnSave->setChecked(m_buildOnSaveAction->isChecked());
    form->addRow("On save", buildOnSave);
    auto *wrap = new QCheckBox("Wrap long lines (Alt+Z)");
    wrap->setChecked(m_wordWrap);
    form->addRow("Editor", wrap);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    form->addRow(buttons);
    if (dialog.exec() != QDialog::Accepted) return;
    QFont chosen = family->currentFont();
    chosen.setStyleHint(QFont::Monospace);
    chosen.setPointSizeF(size->value());
    setEditorFont(chosen);
    m_engine->setCurrentText(engine->currentText());
    m_buildOnSaveAction->setChecked(buildOnSave->isChecked());
    setWordWrap(wrap->isChecked());
    // Read at start-up, before any widget exists; the other settings are saved on quit (main.cpp).
    QSettings().setValue("theme", theme->currentIndex() == 1 ? "light" : "dark");
}

QString Window::newEntry(const QString &directory, bool folder)
{
    if (directory.isEmpty() || !QFileInfo(directory).isDir()) return {};
    QDir parent(directory);
    QString name = folder ? "New Folder" : "untitled.tex";
    for (int i = 2; QFileInfo::exists(parent.filePath(name)); ++i)
        name = folder ? QString("New Folder %1").arg(i) : QString("untitled-%1.tex").arg(i);
    QString path = parent.filePath(name);
    QFile file(path);
    if (folder ? !parent.mkdir(name) : !file.open(QIODevice::WriteOnly | QIODevice::NewOnly))
    {
        m_status->setText("Cannot create " + name + (folder ? QString() : ": " + file.errorString()));
        return {};
    }
    file.close();
    if (!folder) m_newFile = path;
    // Asking the model for the new entry now would add it twice: its watcher removes and re-adds
    // it moments later, which closes the inline editor. Rename once the model lists it itself.
    m_pendingRename = path;
    if (directory != m_workspace) m_files->expand(m_fileModel->index(directory));
    QTimer::singleShot(1000, this, [this, path] { if (m_pendingRename == path) startRename(path); });
    return path;
}

void Window::startRename(const QString &path)
{
    m_pendingRename.clear();
    QModelIndex index = m_fileModel->index(path);
    if (!index.isValid()) return;
    m_files->setCurrentIndex(index);
    m_files->scrollTo(index);
    m_files->setFocus();
    m_files->edit(index); // the name is selected without its extension
}

bool Window::deleteEntry(const QString &path, bool ask)
{
    QFileInfo info(path);
    if (!info.exists() || QDir::cleanPath(path) == m_workspace) return false;
    if (ask && QMessageBox::question(this, "Delete", QString("Move \u2018%1\u2019%2 to the trash?")
            .arg(info.fileName(), info.isDir() ? " and its contents" : ""), QMessageBox::Yes | QMessageBox::Cancel) != QMessageBox::Yes)
        return false;
    if (!QFile::moveToTrash(path)) { m_status->setText("Cannot move " + info.fileName() + " to the trash."); return false; }
    // Tabs of deleted files close unless they hold unsaved edits, which a save writes back.
    const QString prefix = QDir::cleanPath(info.absoluteFilePath());
    for (int i = m_tabs->count() - 1; i >= 0; --i)
    {
        auto *editor = qobject_cast<Editor *>(m_tabs->widget(i));
        QString open = editor ? editor->property("path").toString() : QString();
        if (!open.isEmpty() && (open == prefix || open.startsWith(prefix + '/')) && !editor->document()->isModified()) closeTab(i);
    }
    return true;
}

void Window::entryRenamed(const QString &from, const QString &to)
{
    // Open tabs follow a renamed file, or files inside a renamed folder.
    if (m_newFile == from) m_newFile = to;
    for (int i = 0; i < m_tabs->count(); ++i)
    {
        auto *editor = qobject_cast<Editor *>(m_tabs->widget(i));
        QString open = editor ? editor->property("path").toString() : QString();
        if (open.isEmpty() || (open != from && !open.startsWith(from + '/'))) continue;
        QString moved = to + open.mid(from.size());
        m_sourceWatcher.removePath(open);
        editor->setProperty("path", moved);
        editor->setProperty("mtime", QFileInfo(moved).lastModified());
        watchSource(moved);
        setTabTitle(editor);
    }
    for (auto &path : m_recent)
        if (path == from || path.startsWith(from + '/')) path = to + path.mid(from.size());
}

void Window::explorerMenu(const QPoint &position)
{
    QModelIndex index = m_files->indexAt(position);
    if (index.isValid()) m_files->setCurrentIndex(index);
    QString path = index.isValid() ? m_fileModel->filePath(index) : m_workspace;
    if (path.isEmpty()) return;
    bool folder = QFileInfo(path).isDir();
    QString directory = folder ? path : QFileInfo(path).absolutePath();
    QMenu menu(this);
    menu.addAction("New file…", this, [this, directory] { newEntry(directory, false); });
    menu.addAction("New folder…", this, [this, directory] { newEntry(directory, true); });
    menu.addSeparator();
    menu.addAction("Reveal in file manager", this, [directory] { QDesktopServices::openUrl(QUrl::fromLocalFile(directory)); });
    menu.addAction("Copy path", this, [path] { QGuiApplication::clipboard()->setText(QDir::toNativeSeparators(path)); });
    menu.addAction("Copy relative path", this, [this, path] { QGuiApplication::clipboard()->setText(QDir(m_workspace).relativeFilePath(path)); });
    if (index.isValid())
    {
        menu.addSeparator();
        menu.addAction("Rename\tF2", this, [this, index] { m_files->edit(index); });
        menu.addAction("Delete\tDel", this, [this, path] { deleteEntry(path); });
    }
    menu.exec(m_files->viewport()->mapToGlobal(position));
}

void Window::addRecent(const QString &path)
{
    m_recent.removeAll(path);
    m_recent.prepend(path);
    while (m_recent.size() > 12) m_recent.removeLast();
}

QVariantMap Window::session() const
{
    QStringList files;
    QVariantList positions;
    int current = -1;
    for (int i = 0; i < m_tabs->count(); ++i)
    {
        auto *editor = qobject_cast<Editor *>(m_tabs->widget(i));
        if (!editor || editor->property("path").toString().isEmpty()) continue;
        if (i == m_tabs->currentIndex()) current = files.size();
        files << editor->property("path").toString();
        positions << editor->textCursor().position();
    }
    return {{"files", files}, {"positions", positions}, {"current", current}, {"pdf", m_pdf->path()}};
}

void Window::restoreSession(const QVariantMap &session)
{
    QStringList files = session.value("files").toStringList();
    QVariantList positions = session.value("positions").toList();
    QList<int> positionsByTab;
    Editor *current = nullptr;
    for (int i = 0; i < files.size(); ++i)
    {
        if (!QFileInfo(files[i]).isFile() || !openSource(files[i])) continue;
        auto *editor = currentEditor();
        QTextCursor cursor(editor->document());
        cursor.setPosition(std::clamp(positions.value(i).toInt(), 0, editor->document()->characterCount() - 1));
        editor->setTextCursor(cursor);
        if (i == session.value("current").toInt()) current = editor;
    }
    if (current) m_tabs->setCurrentWidget(current);
    if (auto *editor = currentEditor()) editor->ensureCursorVisible();
    QString pdf = session.value("pdf").toString();
    if (QFileInfo(pdf).isFile()) openPdf(pdf);
}

PdfView *Window::present()
{
    if (m_pdf->path().isEmpty() || !m_pdf->pageCount()) { m_status->setText("Open or build a PDF to present it."); return nullptr; }
    // A second view with its own renderer, so the editor's PDF keeps its position and cache.
    // A child window, so it closes with the main window instead of keeping the app running.
    auto *show = new PdfView(this);
    show->setWindowFlag(Qt::Window);
    show->setAttribute(Qt::WA_DeleteOnClose);
    show->setWindowTitle(QFileInfo(m_pdf->path()).fileName());
    show->setPresentation(true);
    show->goToPage(m_pdf->currentPage());
    show->open(m_pdf->path());
    show->showFullScreen();
    return show;
}

void Window::countWords()
{
    auto *editor = currentEditor();
    QString path = editor ? editor->property("path").toString() : QString();
    if (path.isEmpty()) { m_status->setText("Save the document to count its words."); return; }
    if (isTypst(path)) { keepStatus("TeX word count is unavailable for Typst"); return; }
    QString root = BuildRunner::rootFile(path);
    auto *process = new QProcess(this);
    process->setWorkingDirectory(QFileInfo(root).absolutePath());
    connect(process, &QProcess::finished, this, [this, process, root](int code)
    {
        QString report = QString::fromUtf8(process->readAllStandardOutput()).trimmed();
        process->deleteLater();
        if (code != 0 || report.isEmpty()) { m_status->setText("texcount failed; is it installed?"); return; }
        QMessageBox::information(this, "Word count — " + QFileInfo(root).fileName(), report);
    });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error)
    {
        if (error == QProcess::FailedToStart) { m_status->setText("Cannot start texcount; install it with TeX Live."); process->deleteLater(); }
    });
    // -inc follows \input/\include from the root, like the build.
    process->start(findProgram("texcount"), {"-inc", "-utf8", "-total", QFileInfo(root).fileName()});
}

void Window::cleanAuxFiles()
{
    if (m_runner.running()) { m_status->setText("Stop the running build before cleaning auxiliary files."); return; }
    auto *editor = currentEditor();
    const QString path = editor ? editor->property("path").toString() : QString();
    QString root = path.isEmpty() ? m_lastRoot : BuildRunner::rootFile(path);
    if (!root.isEmpty() && !QStringList{"tex", "ltx", "typ"}.contains(QFileInfo(root).suffix().toLower()))
        root = m_lastRoot;
    if (isTypst(root)) { keepStatus("Typst produces no auxiliary files"); return; }
    if (root.isEmpty()) { m_status->setText("Open or save a document to clean its auxiliary files."); return; }
    auto *process = new QProcess(this);
    process->setWorkingDirectory(QFileInfo(root).absolutePath());
    process->setProcessChannelMode(QProcess::MergedChannels);
    connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
        [this, process](int code, QProcess::ExitStatus status)
        {
            const QString out = QString::fromLocal8Bit(process->readAll()).trimmed();
            process->deleteLater();
            if (status == QProcess::NormalExit && code == 0) keepStatus("Cleaned auxiliary files");
            else m_status->setText(out.isEmpty() ? "Failed to clean auxiliary files." : "Clean failed: " + out.section('\n', -1));
        });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error)
    {
        if (error == QProcess::FailedToStart) { m_status->setText("Cannot start latexmk: " + process->errorString()); process->deleteLater(); }
    });
    process->start(findProgram("latexmk"), {"-c", "-outdir=.folitex-build", "./" + QFileInfo(root).fileName()});
}

bool Window::save(Editor *editor, bool saveAs)
{
    if (!editor) return false;
    QString current = editor->property("path").toString();
    QString path = current;
    if (saveAs || path.isEmpty())
    {
        QString filter = editor->typst() ? "Typst (*.typ)" : "TeX (*.tex)";
        path = QFileDialog::getSaveFileName(this, "Save document", current.isEmpty() ? m_workspace : current,
            "TeX (*.tex);;Typst (*.typ);;All files (*)", &filter);
        if (!path.isEmpty() && QFileInfo(path).suffix().isEmpty() && filter == "Typst (*.typ)") path += ".typ";
    }
    if (path.isEmpty()) return false;
    const QString absolute = QFileInfo(path).absoluteFilePath();
    const QString canonical = QFileInfo(path).canonicalFilePath();
    for (int i = 0; i < m_tabs->count(); ++i)
        if (QString open = m_tabs->widget(i)->property("path").toString(); m_tabs->widget(i) != editor
            && (open == absolute || (!canonical.isEmpty() && QFileInfo(open).canonicalFilePath() == canonical)))
        {
            QMessageBox::warning(this, "Cannot save", "This file is already open in another tab. Choose another name or close that tab first.");
            return false;
        }
    if (absolute == current && QFileInfo::exists(path) && (editor->property("conflict").toBool()
            || QFileInfo(path).lastModified() != editor->property("mtime").toDateTime()))
        if (QMessageBox::question(this, "File changed", "The file was modified on disk. Overwrite it with the open contents?") != QMessageBox::Yes) return false;
    QString text = editor->document()->toRawText();
    text.replace(QChar::ParagraphSeparator, QChar::LineFeed);
    text.replace(QChar::LineSeparator, QChar::LineFeed);
    QString ending = editor->property("lineEnding").toString();
    if (!ending.isEmpty() && ending != "\n") text.replace("\n", ending);
    QByteArray bytes = text.toUtf8();
    if (editor->property("bom").toBool()) bytes.prepend("\xef\xbb\xbf");
    QFile previous(path);
    if (previous.open(QIODevice::ReadOnly))
    {
        const QByteArray old = previous.readAll();
        QString before;
        if (previous.error() == QFile::NoError && old != bytes && decodeSource(old, before).isEmpty())
            checkpoint(absolute, before.replace("\r\n", "\n").replace('\r', '\n'), "Save");
        previous.close();
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
    { QMessageBox::warning(this, "Cannot save", QString("%1 could not be saved: %2").arg(QDir::toNativeSeparators(path), file.errorString())); return false; }
    const QString savedPath = QFileInfo(path).absoluteFilePath();
    editor->setProperty("path", savedPath);
    editor->setProperty("mtime", QFileInfo(path).lastModified());
    editor->setProperty("diskHash", sourceHash(bytes));
    editor->document()->setModified(false);
    editor->setProperty("conflict", false);
    m_changedSources.remove(savedPath);
    if (!current.isEmpty() && current != savedPath)
    {
        m_changedSources.remove(current);
        m_sourceWatcher.removePath(current);
    }
    setTabTitle(editor);
    watchSource(savedPath);
    if (m_git->isVisible()) m_git->refresh();
    addRecent(savedPath);
    return true;
}

bool Window::mayClose(Editor *editor)
{
    if (!editor || !editor->document()->isModified()) return true;
    m_tabs->setCurrentWidget(editor); // show what is being asked about
    const QString path = editor->property("path").toString();
    auto answer = QMessageBox::question(this, "Unsaved changes",
        QString("Save changes to %1 before closing?").arg(path.isEmpty() ? "Untitled" : QFileInfo(path).fileName()),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    // Only an explicit Save writes: a dialog dismissed without a button reports NoButton, not Cancel.
    if (answer == QMessageBox::Discard) return true;
    return answer == QMessageBox::Save && save(editor);
}

void Window::closeTab(int index)
{
    auto *editor = qobject_cast<Editor *>(m_tabs->widget(index));
    if (!editor || !mayClose(editor)) return;
    if (editor == m_live->editor()) m_live->stop();
    m_tabs->removeTab(index); editor->deleteLater();
    QString path = editor->property("path").toString();
    if (!path.isEmpty())
    {
        m_sourceWatcher.removePath(path);
        QString dir = QFileInfo(path).absolutePath();
        bool dirUsed = false;
        for (int i = 0; i < m_tabs->count(); ++i)
            if (auto *tab = qobject_cast<Editor *>(m_tabs->widget(i)))
                if (QFileInfo(tab->property("path").toString()).absolutePath() == dir) { dirUsed = true; break; }
        if (!dirUsed) m_sourceWatcher.removePath(dir);
    }
    if (!m_tabs->count()) newDocument();
    updateTabHints();
}

void Window::closeEvent(QCloseEvent *event)
{
    if (m_runner.running())
    {
        if (QMessageBox::question(this, "Build running", "A build is running. Stop it and close?",
                QMessageBox::Yes | QMessageBox::Cancel) != QMessageBox::Yes) { event->ignore(); return; }
        m_runner.stop(); // ~BuildRunner kills whatever is left of the process group
    }
    for (int i = 0; i < m_tabs->count(); ++i)
        if (!mayClose(qobject_cast<Editor *>(m_tabs->widget(i)))) { event->ignore(); return; }
    event->accept();
}

void Window::build()
{
    if (m_runner.running()) { m_buildTimer.stop(); m_runner.stop(); return; }
    auto *editor = currentEditor();
    if (!editor) return;
    if ((editor->property("path").toString().isEmpty() || editor->document()->isModified()) && !save(editor)) return;
    QString source = editor->property("path").toString();
    QString root = BuildRunner::rootFile(source);
    // A .bib, .sty or other non-TeX file builds the document built last, never itself.
    if (!root.isEmpty() && !QStringList{"tex", "ltx", "typ"}.contains(QFileInfo(root).suffix().toLower()))
    {
        if (m_lastRoot.isEmpty()) { m_status->setText("Open the main .tex file and press F5 to build."); return; }
        source = root = m_lastRoot;
    }
    // Only save other documents explicitly associated with the same TeX root.
    for (int i = 0; i < m_tabs->count(); ++i)
    {
        auto *other = qobject_cast<Editor *>(m_tabs->widget(i));
        if (!other || other == editor || !other->document()->isModified()) continue;
        QString path = other->property("path").toString();
        if (!path.isEmpty() && !root.isEmpty() && BuildRunner::rootFile(path) == root && !save(other)) return;
    }
    m_log->clear();
    m_pendingSyncAfterBuild = false;
    m_buildStarted = QDateTime::currentDateTime();
    const QString expectedPdf = root.isEmpty() ? QString() : BuildRunner::pdfPath(root);
    const QFileInfo pdfInfo(expectedPdf);
    m_buildPdfExisted = !expectedPdf.isEmpty() && pdfInfo.exists();
    m_buildPdfMtime = m_buildPdfExisted ? pdfInfo.lastModified() : QDateTime();
    m_buildPdfSize = m_buildPdfExisted ? pdfInfo.size() : -1;
    const QString magic = root.isEmpty() ? QString() : BuildRunner::magicProgram(root);
    m_buildLabel = isTypst(root) ? QString("Building with Typst…") : magic.isEmpty() ? QString("Building…") : QString("Building with %1 (magic comment)…").arg(magic);
    m_buildElapsed.start();
    m_status->setStyleSheet({});
    m_status->setText(m_buildLabel); m_build->setIcon(m_stopIcon); m_build->setText("Stop"); m_build->setToolTip("Stop build · F5");
    m_lastRoot = root;
    if (m_runner.start(source, m_engine->currentText())) m_buildTimer.start();
}

void Window::openPdf(const QString &path)
{
    m_pdfStale = false;
    if (m_pdfPages > 0) updatePageCountLabel();
    if (!m_watcher.files().isEmpty()) m_watcher.removePaths(m_watcher.files());
    m_watcher.addPath(path);
    if (m_zenHidden.isEmpty()) m_pdfPane->show();
    m_pdf->show(); m_pdf->open(path);
}

void Window::syncProcess(QStringList arguments, std::function<void(QString)> complete)
{
    if (QProcess *old = m_syncProcess)
    {
        m_syncProcess = nullptr;
        old->disconnect(this);
        if (old->state() != QProcess::NotRunning)
        {
            connect(old, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), old, &QObject::deleteLater);
            old->kill();
        }
        else old->deleteLater();
    }
    auto *process = new QProcess(this);
    m_syncProcess = process;
    connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
        [this, process, complete](int code, QProcess::ExitStatus status)
        {
            if (m_syncProcess == process)
            {
                m_syncProcess = nullptr;
                QString output = QString::fromUtf8(process->readAllStandardOutput());
                if (code == 0 && status == QProcess::NormalExit) complete(output);
                else m_status->setText("SyncTeX found no position; rebuild with synctex=1.");
            }
            process->deleteLater();
        });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error)
    {
        if (error == QProcess::FailedToStart)
        {
            if (m_syncProcess == process)
            {
                m_syncProcess = nullptr;
                m_status->setText("Cannot start synctex.");
            }
            process->deleteLater();
        }
    });
    process->start(findProgram("synctex"), arguments);
}

void Window::forwardSync()
{
    auto *editor = currentEditor();
    if (!editor || editor->property("path").toString().isEmpty() || m_pdf->path().isEmpty()) return;
    const QString root = BuildRunner::rootFile(editor->property("path").toString());
    if (isTypst(root)) { keepStatus("SyncTeX is unavailable for Typst"); return; }
    const QString expected = root.isEmpty() ? QString() : BuildRunner::pdfPath(root);
    if (expected.isEmpty() || QFileInfo(m_pdf->path()) != QFileInfo(expected))
    {
        m_status->setText("Build this document first: the PDF shown belongs to another document.");
        return;
    }
    if (editor->document()->isModified()) { m_status->setText("Build first to sync new edits with the PDF."); return; }
    QString input = QString::number(editor->lineNumber()) + ":0:" + editor->property("path").toString();
    syncProcess({"view", "-i", input, "-o", m_pdf->path()}, [this](const QString &text)
    {
        auto page = QRegularExpression(R"(Page:(\d+))").match(text);
        auto x = QRegularExpression(R"(^x:([\d.eE+\-]+))", QRegularExpression::MultilineOption).match(text);
        auto y = QRegularExpression(R"(y:([\d.eE+\-]+))").match(text);
        if (page.hasMatch())
            m_pdf->syncTo(page.captured(1).toInt(), y.captured(1).toDouble(), x.hasMatch() ? x.captured(1).toDouble() : -1);
    });
}

void Window::inverseSync(int page, double x, double y, const QStringList &words, int clicked)
{
    if (m_pdf->path().endsWith(".typ.pdf", Qt::CaseInsensitive)) { keepStatus("SyncTeX is unavailable for Typst"); return; }
    QString position = QString::number(page) + ':' + QString::number(x) + ':' + QString::number(y) + ':' + m_pdf->path();
    syncProcess({"edit", "-o", position}, [this, words, clicked](const QString &text)
    {
        auto input = QRegularExpression(R"(^Input:(.+)$)", QRegularExpression::MultilineOption).match(text);
        auto line = QRegularExpression(R"(^Line:(\d+))", QRegularExpression::MultilineOption).match(text);
        if (!input.hasMatch() || !line.hasMatch()) return;
        QString path = input.captured(1).trimmed();
        if (QFileInfo(path).isRelative())
        {
            QDir pdfDir(QFileInfo(m_pdf->path()).absolutePath());
            QString candidate = QDir::cleanPath(pdfDir.absoluteFilePath(path));
            if (!QFileInfo::exists(candidate) && pdfDir.dirName() == ".folitex-build" && pdfDir.cdUp())
                candidate = QDir::cleanPath(pdfDir.absoluteFilePath(path));
            path = candidate;
        }
        path = QDir::cleanPath(path);
        if (!leavesServer(path, m_pdf->path()) && openSource(path)) currentEditor()->goToWord(line.captured(1).toInt(), words, clicked);
    });
}

QTextDocument::FindFlags Window::findFlags() const
{
    QTextDocument::FindFlags flags;
    if (m_findCase->isChecked()) flags |= QTextDocument::FindCaseSensitively;
    if (m_findWord->isChecked()) flags |= QTextDocument::FindWholeWords;
    return flags;
}

void Window::findInPdf(bool backwards)
{
    Poppler::Page::SearchFlags flags;
    if (!m_pdfCase->isChecked()) flags |= Poppler::Page::IgnoreCase;
    if (m_pdfWord->isChecked()) flags |= Poppler::Page::WholeWords;
    m_pdf->find(m_pdfFind->text(), backwards, flags);
}

void Window::findInEditor(bool backwards)
{
    auto *editor = currentEditor();
    if (!editor) return;
    editor->findText(m_find->text(), findFlags() | (backwards ? QTextDocument::FindBackward : QTextDocument::FindFlags{}));
    updateFindCount();
}

void Window::updateFindCount()
{
    auto *editor = currentEditor();
    int current = -1;
    int count = editor ? editor->countMatches(m_find->text(), findFlags(), &current) : 0;
    m_findCount->setText(m_find->text().isEmpty() ? QString() : count == 0 ? "No results"
        : current < 0 ? QString("%1 result%2").arg(count).arg(count == 1 ? "" : "s") : QString("%1 of %2").arg(current + 1).arg(count));
}

void Window::placeFind()
{
    if (!m_findBar->isVisible()) return;
    // About 480 px like VS Code, narrower when the editor is; the find field absorbs the difference.
    int width = std::min(std::max(m_findBar->sizeHint().width(), 480), m_tabs->width() - 22);
    m_findBar->resize(std::max(width, m_findBar->minimumSizeHint().width()), m_findBar->sizeHint().height());
    // Left of the editor's vertical scroll bar, just below the tabs.
    m_findBar->move(std::max(0, m_tabs->width() - m_findBar->width() - 18), m_tabs->tabBar()->height());
    m_findBar->raise();
}

// VS Code: × on the active or hovered tab, ● for unsaved changes (× when the dot is hovered),
// and an invisible button elsewhere so tab widths never jump.
void Window::updateTabButtons()
{
    static const char *closeSvg = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16"><path d="M4.5 4.5l7 7m0-7l-7 7" stroke="currentColor" stroke-width="1.2" stroke-linecap="round" fill="none"/></svg>)";
    static const char *dotSvg = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16"><circle cx="8" cy="8" r="3.5" fill="currentColor"/></svg>)";
    static const QPixmap closePixmap = svgPixmap(closeSvg, "#BEC9C6", 16), dotPixmap = svgPixmap(dotSvg, "#BEC9C6", 16);
    for (int i = 0; i < m_tabs->count(); ++i)
    {
        QWidget *lead = m_tabs->tabBar()->tabButton(i, QTabBar::LeftSide);
        auto *button = lead ? lead->findChild<QToolButton *>() : nullptr;
        auto *editor = qobject_cast<Editor *>(m_tabs->widget(i));
        if (!button || !editor) continue;
        bool modified = editor->document()->isModified();
        bool hover = i == m_hoverTab;
        QIcon icon(hover ? closePixmap : dotPixmap);
        icon.addPixmap(closePixmap, QIcon::Active);
        button->setIcon(icon);
        button->setVisible(hover || modified);
        if (auto *file = lead->findChild<QLabel *>()) file->setVisible(!hover && !modified);
    }
}

// Tabs whose file names collide get their nearest distinguishing folders, dimmed, after the
// name (VS Code). QTabBar draws one text colour, so the hint is a label in the tab's right slot.
void Window::updateTabHints()
{
    QHash<QString, QList<int>> byName;
    for (int i = 0; i < m_tabs->count(); ++i)
        if (QString path = m_tabs->widget(i)->property("path").toString(); !path.isEmpty())
            byName[QFileInfo(path).fileName()].append(i);
    for (int i = 0; i < m_tabs->count(); ++i)
    {
        QString path = m_tabs->widget(i)->property("path").toString();
        QString hint;
        const QList<int> same = path.isEmpty() ? QList<int>() : byName.value(QFileInfo(path).fileName());
        // Fewest trailing folders that no other tab with this name shares.
        QStringList folders = QFileInfo(path).absolutePath().split('/', Qt::SkipEmptyParts);
        for (int depth = 1; same.size() > 1 && depth <= folders.size() && hint.isEmpty(); ++depth)
        {
            QString candidate = folders.mid(folders.size() - depth).join('/');
            bool unique = std::none_of(same.cbegin(), same.cend(), [&](int other)
            {
                return other != i && QFileInfo(m_tabs->widget(other)->property("path").toString()).absolutePath().endsWith("/" + candidate);
            });
            if (unique || depth == folders.size()) hint = candidate;
        }
        auto *label = qobject_cast<QLabel *>(m_tabs->tabBar()->tabButton(i, QTabBar::RightSide));
        if (label && label->text() == hint) continue;
        if (label) { m_tabs->tabBar()->setTabButton(i, QTabBar::RightSide, nullptr); label->deleteLater(); }
        if (hint.isEmpty()) continue;
        label = new QLabel(hint);
        label->setObjectName("tabHint");
        label->setAttribute(Qt::WA_TransparentForMouseEvents); // clicks still select the tab
        m_tabs->tabBar()->setTabButton(i, QTabBar::RightSide, label);
    }
}

// The application-wide filter must go before child widgets are destroyed: their events would
// otherwise reach eventFilter, which uses those children.
Window::~Window()
{
    m_live->disconnect(this);
    m_live->stop();
    qApp->removeEventFilter(this);
    if (m_syncProcess)
    {
        m_syncProcess->disconnect(this);
        if (m_syncProcess->state() != QProcess::NotRunning)
        {
            m_syncProcess->kill();
            m_syncProcess->waitForFinished(500);
        }
    }
    // An inline rename still open commits while the tree is destroyed; tabs must not react.
    m_files->itemDelegate()->disconnect(this);
    m_fileModel->disconnect(this);
}

// Problems panel, grouped by file like VS Code's; editors get squiggles for their file.
void Window::setProblems(const QList<Problem> &problems, const QString &directory, bool success)
{
    const QByteArray errorHex = themeColor("#FFB4AB").name().toUtf8();
    const QByteArray warningHex = themeColor("#CCA700").name().toUtf8();
    const QIcon errorIcon(svgPixmap(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.3"><circle cx="8" cy="8" r="6"/><path d="M5.8 5.8l4.4 4.4m0-4.4l-4.4 4.4"/></svg>)", errorHex.constData(), 16));
    const QIcon warningIcon(svgPixmap(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.3" stroke-linejoin="round"><path d="M8 2.2l6.2 11H1.8z"/><path d="M8 6.5v3.2m0 1.6v.1"/></svg>)", warningHex.constData(), 16));
    // Empty: the centred message instead of a list; the filter and list actions only once there is a list.
    m_problemsEmpty->setVisible(problems.isEmpty());
    // Before any build there is nothing to vouch for: say so instead of reporting a clean result.
    const bool built = !directory.isEmpty();
    if (!success && problems.isEmpty())
    {
        m_problemsEmpty->findChild<QLabel *>("emptyTitle")->setText("Build failed");
        m_problemsEmpty->findChild<QLabel *>("emptyText")->setText("The build failed without reporting specific file errors. Check the Output tab for details.");
    }
    else
    {
        m_problemsEmpty->findChild<QLabel *>("emptyTitle")->setText(built ? "No problems" : "No problems yet");
        m_problemsEmpty->findChild<QLabel *>("emptyText")->setText(built
            ? QString("The build at %1 reported no errors or warnings.").arg(QTime::currentTime().toString("HH:mm"))
            : "Build the document to check it. Warnings and errors appear here, and F8 steps through them.");
    }
    if (problems.isEmpty() && success && m_vertical) setPanelCollapsed(true);
    updatePanelActions();
    m_problems = problems;
    m_problemsTime = QDateTime::currentDateTime();
    m_problemIndex = -1;
    m_problemsView->clear();
    QHash<QString, QTreeWidgetItem *> groups;
    for (int i = 0; i < problems.size(); ++i)
    {
        const Problem &problem = problems[i];
        auto *&group = groups[problem.file];
        if (!group)
        {
            group = new QTreeWidgetItem(m_problemsView);
            group->setFirstColumnSpanned(true);
            group->setIcon(0, fileIcon(problem.file));
            group->setToolTip(0, problem.file);
            group->setData(0, Qt::UserRole + 1, 0);
        }
        group->setData(0, Qt::UserRole + 1, group->data(0, Qt::UserRole + 1).toInt() + 1);
        QString folder = QDir(directory).relativeFilePath(QFileInfo(problem.file).absolutePath());
        group->setText(0, QFileInfo(problem.file).fileName() + (folder == "." ? "" : "  " + folder)
            + QString("  (%1)").arg(group->data(0, Qt::UserRole + 1).toInt()));
        auto *item = new QTreeWidgetItem(group);
        item->setIcon(0, problem.error ? errorIcon : warningIcon);
        item->setText(0, problem.message);
        if (problem.line > 0)
        {
            item->setText(1, QString("Ln %1").arg(problem.line));
            item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
            item->setForeground(1, themeColor("#BEC9C6"));
        }
        item->setToolTip(0, problem.message);
        item->setData(0, Qt::UserRole, i);
    }
    m_problemsView->expandAll();
    m_problemsView->resizeColumnToContents(1);
    int errors = int(std::count_if(problems.cbegin(), problems.cend(), [](const Problem &p) { return p.error; }));
    m_errorCount->setText(QString::number(errors));
    m_warningCount->setText(QString::number(problems.size() - errors));
    styleProblemCounters(m_errorCount, m_warningCount, built);
    for (int i = 0; i < m_tabs->count(); ++i)
        if (auto *editor = qobject_cast<Editor *>(m_tabs->widget(i))) applyProblems(editor);
}

void Window::applyProblems(Editor *editor)
{
    QString path = editor->property("path").toString();
    QList<std::tuple<int, bool, QString>> marks;
    // A file changed since the build would get squiggles on the wrong lines.
    bool current = !path.isEmpty() && QFileInfo(path).lastModified() <= m_problemsTime;
    for (const auto &problem : m_problems)
        if (current && problem.line > 0 && QFileInfo(problem.file) == QFileInfo(path))
            marks.append({problem.line, problem.error, problem.message});
    editor->setProblems(marks);
}

void Window::askAgent(const QString &prompt)
{
    // The agent reads files from disk, and a file with unsaved edits would not reload its changes.
    for (int i = 0; i < m_tabs->count(); ++i)
        if (auto *editor = qobject_cast<Editor *>(m_tabs->widget(i)); editor && editor->document()->isModified()
            && !editor->property("path").toString().isEmpty() && !save(editor))
            return;
    if (m_panelMaximized) toggleMaximizePanel();
    m_panel->show();
    if (m_panelCollapsed) setPanelCollapsed(false);
    m_panel->setCurrentWidget(m_agent);
    m_agent->send(QString(prompt).replace(QRegularExpression("\\s*\\n\\s*"), " ")); // Enter would submit early
}

void Window::askAboutSelection()
{
    auto *editor = currentEditor();
    if (!editor) return;
    const QString path = editor->property("path").toString();
    if (path.isEmpty() && !save(editor)) return;
    QTextCursor cursor = editor->textCursor();
    const QTextDocument *document = editor->document();
    const int first = document->findBlock(cursor.selectionStart()).blockNumber() + 1;
    int last = document->findBlock(cursor.selectionEnd()).blockNumber() + 1;
    // A selection ending at a line start does not include that line.
    if (last > first && document->findBlock(cursor.selectionEnd()).position() == cursor.selectionEnd()) --last;
    const QString file = QDir(m_agent->directory()).relativeFilePath(editor->property("path").toString());
    const QString where = first == last ? QString("%1 line %2").arg(file).arg(first) : QString("%1 lines %2-%3").arg(file).arg(first).arg(last);
    bool ok = false;
    const QString question = QInputDialog::getText(this, "Ask agent", "About " + where + ":", QLineEdit::Normal, {}, &ok);
    if (ok && !question.trimmed().isEmpty()) askAgent("In " + where + ": " + question.trimmed());
}

void Window::fixWithAgent(int index)
{
    if (index < 0 || index >= m_problems.size()) return;
    const Problem &problem = m_problems[index];
    const QString file = QDir(m_agent->directory()).relativeFilePath(problem.file);
    const QString root = m_lastRoot.isEmpty() ? problem.file : m_lastRoot;
    if (isTypst(root))
    {
        askAgent(QString("Fix this Typst issue at %1:%2: %3").arg(file).arg(problem.line).arg(problem.message));
        return;
    }
    QString flag = m_engine->currentText() == "LuaLaTeX" ? "-lualatex" : m_engine->currentText() == "XeLaTeX" ? "-xelatex" : "-pdf";
    // -cd: the output folder is the one FoliTeX builds into and watches, next to the root file.
    askAgent(QString("Fix this LaTeX %1 at %2%3: '%4'. To check, compile with: latexmk -cd %5 -synctex=1 -interaction=nonstopmode -outdir=.folitex-build %6")
                 .arg(problem.error ? "error" : "warning", file, problem.line > 0 ? ":" + QString::number(problem.line) : QString(),
                      problem.message.trimmed(), flag, QDir(m_agent->directory()).relativeFilePath(root)));
}

void Window::goToProblem(int index)
{
    if (index < 0 || index >= m_problems.size()) return;
    m_problemIndex = index;
    const Problem &problem = m_problems[index];
    if (!openSource(problem.file)) return;
    auto *editor = currentEditor();
    if (problem.line > 0)
    {
        const int tracked = editor->markLine(problem.line);
        editor->goToLine(tracked > 0 ? tracked : problem.line);
    }
    editor->setFocus();
    for (QTreeWidgetItemIterator it(m_problemsView); *it; ++it)
        if ((*it)->data(0, Qt::UserRole).isValid() && (*it)->data(0, Qt::UserRole).toInt() == index) m_problemsView->setCurrentItem(*it);
    m_status->setText(QString("%1 %2 of %3: %4").arg(problem.error ? "Error" : "Warning").arg(index + 1).arg(m_problems.size()).arg(problem.message));
}

void Window::setMenuBarShown(bool on)
{
    m_menuBarShown = on;
    m_topBar->setVisible(on);
    m_menuBarAction->setChecked(on);
}

void Window::updatePanelActions()
{
    if (!m_panel) return;
    const bool onProblems = m_panel->currentIndex() == 0;
    const bool hasProblems = !m_problems.isEmpty();
    if (m_collapseProblems) m_collapseProblems->setVisible(onProblems && hasProblems);
    auto *actions = m_panel->cornerWidget(Qt::TopRightCorner);
    if (m_problemFilter)
    {
        const bool want = onProblems && (hasProblems || !m_problemFilter->text().isEmpty());
        int needed = m_panel->tabBar()->sizeHint().width() + m_problemFilter->sizeHint().width() + 12;
        if (actions)
            for (auto *button : actions->findChildren<QToolButton *>(Qt::FindDirectChildrenOnly))
                if (button->isVisibleTo(actions)) needed += button->sizeHint().width() + 2;
        m_problemFilter->setVisible(want && m_panel->width() >= needed);
    }
    if (actions)
    {
        actions->show();
        actions->adjustSize();
        actions->updateGeometry();
    }
}

void Window::toggleMaximizePanel()
{
    m_panelMaximized = !m_panelMaximized;
    if (m_panelMaximized)
    {
        if (m_panelCollapsed) setPanelCollapsed(false);
        m_verticalPreMaximizedSizes = m_vertical ? m_vertical->sizes() : QList<int>{};
        m_tabs->hide();
        if (m_vertical) m_vertical->setSizes({0, m_vertical->height()});
        if (m_panelMaximize)
        {
            m_panelMaximize->setIcon(QIcon(svgPixmap(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.2" stroke-linecap="round"><path d="M4 6l4 4 4-4"/></svg>)", "#BEC9C6", 16)));
            m_panelMaximize->setToolTip("Restore panel");
            m_panelMaximize->setAccessibleName("Restore panel");
        }
    }
    else
    {
        m_tabs->show();
        if (m_vertical)
        {
            if (m_verticalPreMaximizedSizes.size() == 2 && m_verticalPreMaximizedSizes[0] > 50)
                m_vertical->setSizes(m_verticalPreMaximizedSizes);
            else
            {
                int total = m_vertical->height();
                m_vertical->setSizes({std::max(100, total - 200), 200});
            }
        }
        if (m_panelMaximize)
        {
            m_panelMaximize->setIcon(QIcon(svgPixmap(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.2" stroke-linecap="round"><path d="M4 10l4-4 4 4"/></svg>)", "#BEC9C6", 16)));
            m_panelMaximize->setToolTip("Maximize panel");
            m_panelMaximize->setAccessibleName("Maximize panel");
        }
    }
}

bool Window::isInAgentTerminal(QWidget *widget) const
{
    if (!m_agent || !widget || !m_agent->isAncestorOf(widget)) return false;
    for (QWidget *w = widget; w && w != m_agent; w = w->parentWidget())
        if (w->inherits("QTermWidget")) return true;
    return false;
}

bool Window::eventFilter(QObject *object, QEvent *event)
{
    // A lone Alt (pressed and released with no other key) shows or hides a hidden menu bar.
    // The application filter may see one key event per receiver, hence the flag reset.
    // Keys bound to shortcuts (Alt+Z) arrive only as ShortcutOverride, never as KeyPress.
    if (object == m_panel && (event->type() == QEvent::Resize || event->type() == QEvent::Show)) updatePanelActions();
    if (event->type() == QEvent::KeyPress || event->type() == QEvent::ShortcutOverride)
        m_altAlone = static_cast<QKeyEvent *>(event)->key() == Qt::Key_Alt;
    else if (event->type() == QEvent::KeyRelease && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Alt && m_altAlone)
    {
        m_altAlone = false;
        if (!m_menuBarShown) m_topBar->setVisible(!m_topBar->isVisible());
    }
    // Let the embedded Agent terminal receive Ctrl/Alt control chords instead of window shortcuts.
    if (event->type() == QEvent::ShortcutOverride && object->isWidgetType())
    {
        auto *key = static_cast<QKeyEvent *>(event);
        const int k = key->key();
        const bool modifierOnly = k == Qt::Key_Control || k == Qt::Key_Shift || k == Qt::Key_Alt || k == Qt::Key_Meta;
        if (!modifierOnly && (key->modifiers() & (Qt::ControlModifier | Qt::AltModifier))
            && isInAgentTerminal(static_cast<QWidget *>(object)))
        {
            event->accept();
            return true;
        }
    }
    // "Name · Ctrl+K" tooltips show the key as a small chip, like the command palette does.
    if (event->type() == QEvent::ToolTip && object->isWidgetType())
    {
        auto *widget = static_cast<QWidget *>(object);
        static const QRegularExpression keyed(R"(^(.+) · ((?:(?:Ctrl|Alt|Shift|Meta)\+)*\S{1,8})$)");
        if (auto match = keyed.match(widget->toolTip()); match.hasMatch())
        {
            QToolTip::showText(static_cast<QHelpEvent *>(event)->globalPos(),
                themed(match.captured(1).toHtmlEscaped() + "&nbsp;&nbsp;<span style=\"background-color:#1F2624; color:#DDE4E2; font-size:small;\">&nbsp;"
                    + match.captured(2).toHtmlEscaped() + "&nbsp;</span>"), widget);
            return true;
        }
    }
    if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape && !m_zenHidden.isEmpty()
        && !QApplication::activePopupWidget() && !m_findBar->isVisible() && QApplication::focusWidget() == currentEditor())
    {
        toggleZen();
        return true;
    }
    if (event->type() == QEvent::KeyPress && object->isWidgetType())
    {
        auto *key = static_cast<QKeyEvent *>(event);
        auto *target = static_cast<QWidget *>(object);
        if (key->key() == Qt::Key_Escape && key->modifiers() == Qt::NoModifier && !QApplication::activePopupWidget()
            && !isInAgentTerminal(target)
            && (m_problemsView->isAncestorOf(target) || m_log->isAncestorOf(target)
                || (m_pdf->isAncestorOf(target) && !m_pdf->presenting())))
        {
            if (auto *editor = currentEditor())
            {
                editor->setFocus();
                return true;
            }
        }
    }
    if (object == this && event->type() == QEvent::Resize && !m_zenHidden.isEmpty()) placeZen();
    if (m_welcome && object == m_welcome->parentWidget() && event->type() == QEvent::Resize) placeWelcome();
    if (object == this && event->type() == QEvent::Resize && m_zenHint && m_zenHint->isVisible())
        m_zenHint->move(width() - m_zenHint->width() - 18, height() - m_zenHint->height() - 8); // bottom right: the status bar is hidden
    if (event->type() == QEvent::Shortcut && qobject_cast<QAction *>(object))
    {
        m_viaShortcut = true; // the action triggers synchronously inside this event
        QTimer::singleShot(0, this, [this] { m_viaShortcut = false; });
    }
    // Any wheel or touchpad movement over the tabs scrolls them; Qt would switch tabs instead.
    if (object == m_tabs->tabBar() && event->type() == QEvent::Wheel)
    {
        auto *wheel = static_cast<QWheelEvent *>(event);
        QPoint pixels = wheel->pixelDelta(), angle = wheel->angleDelta();
        int delta = wheel->phase() == Qt::NoScrollPhase || pixels.isNull()
            ? (angle.x() ? angle.x() : angle.y()) * 40 / 120 : (pixels.x() ? pixels.x() : pixels.y());
        m_tabScroll += delta;
        // Each hidden-arrow click scrolls by one tab; about 40 px of travel per click.
        auto *bar = m_tabs->tabBar();
        for (; m_tabScroll <= -40; m_tabScroll += 40)
            if (auto *right = bar->findChild<QToolButton *>("ScrollRightButton"); right && right->isEnabled()) right->click();
        for (; m_tabScroll >= 40; m_tabScroll -= 40)
            if (auto *left = bar->findChild<QToolButton *>("ScrollLeftButton"); left && left->isEnabled()) left->click();
        return true;
    }
    if (object == m_tabs->tabBar() && (event->type() == QEvent::MouseMove || event->type() == QEvent::Leave))
    {
        int hover = event->type() == QEvent::Leave ? -1 : m_tabs->tabBar()->tabAt(static_cast<QMouseEvent *>(event)->position().toPoint());
        if (hover != m_hoverTab) { m_hoverTab = hover; updateTabButtons(); }
    }
    if (object == m_tabs && event->type() == QEvent::Resize) placeFind();
    return QMainWindow::eventFilter(object, event);
}
