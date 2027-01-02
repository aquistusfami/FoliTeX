#include "editor.h"
#include "markdown.h"
#include <QWheelEvent>
#include <QScrollBar>
#include <QTextBlock>
#include <QRegularExpression>
#include <QKeyEvent>
#include <QAbstractItemView>
#include <QListView>
#include <QFontDatabase>
#include <QApplication>
#include <QStringListModel>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QHash>
#include <QProcess>
#include <QStandardPaths>
#include <QPainter>
#include <future>
#include <QCryptographicHash>
#include <QLabel>
#include <QScreen>
#include <QImageReader>
#include <QTemporaryDir>
#include <QHBoxLayout>
#include <QToolButton>
#include <QToolTip>
#include "window.h"
#include "completiondata.h"
#include <QClipboard>
#include <QMenu>
#include <QHelpEvent>
#include <QAbstractTextDocumentLayout>
#include <QScopeGuard>
#include <algorithm>
#include <cmath>

// U+2022 marks a placeholder in completion templates; it is never inserted into the source.
static const QChar placeholderMark(0x2022);

bool escaped(const QTextDocument *document, int position)
{
    int backslashes = 0;
    while (position > 0 && document->characterAt(--position) == '\\') ++backslashes;
    return backslashes % 2 != 0;
}

QString codeOf(const QString &line)
{
    for (int i = 0; i < line.size(); ++i)
        if (line[i] == '\\') ++i;
        else if (line[i] == '%') return line.left(i);
    return line;
}

static bool bracketsBalanced(const QString &line, QChar open)
{
    const QString code = codeOf(line);
    QString waiting;
    for (int i = 0; i < code.size(); ++i)
    {
        if (code[i] == '\\') ++i;
        else if (QString("([{").contains(code[i])) waiting += code[i];
        // Round and square ones may close each other: [0,1).
        else if (code[i] == '}' ? waiting.endsWith('{') : QString(")]").contains(code[i]) && !waiting.isEmpty() && !waiting.endsWith('{')) waiting.chop(1);
    }
    return !waiting.contains(open);
}

static const QStringList builtinCommands = {
    "\\documentclass{•}", "\\documentclass[•]{•}", "\\usepackage{•}", "\\usepackage[•]{•}", "\\begin{•}", "\\end{•}",
    "\\part{•}", "\\chapter{•}", "\\chapter*{•}", "\\section{•}", "\\section*{•}", "\\subsection{•}",
    "\\subsection*{•}", "\\subsubsection{•}", "\\subsubsection*{•}", "\\paragraph{•}", "\\subparagraph{•}",
    "\\title{•}", "\\author{•}", "\\date{•}", "\\today", "\\maketitle", "\\tableofcontents", "\\listoffigures",
    "\\listoftables", "\\appendix", "\\frontmatter", "\\mainmatter", "\\backmatter", "\\input{•}", "\\include{•}",
    "\\includeonly{•}", "\\bibliography{•}", "\\bibliographystyle{•}", "\\addbibresource{•}", "\\printbibliography",
    "\\cite{•}", "\\citep{•}", "\\citet{•}", "\\parencite{•}", "\\textcite{•}", "\\autocite{•}", "\\nocite{•}",
    "\\label{•}", "\\ref{•}", "\\eqref{•}", "\\pageref{•}", "\\autoref{•}", "\\cref{•}", "\\Cref{•}",
    "\\footnote{•}", "\\footnotemark", "\\footnotetext{•}", "\\caption{•}", "\\caption[•]{•}", "\\centering",
    "\\raggedright", "\\raggedleft", "\\includegraphics{•}", "\\includegraphics[width=•]{•}", "\\newcommand{•}{•}",
    "\\newcommand{•}[•]{•}", "\\renewcommand{•}{•}", "\\newenvironment{•}{•}{•}", "\\DeclareMathOperator{•}{•}",
    "\\newtheorem{•}{•}", "\\setlength{•}{•}", "\\addtolength{•}{•}", "\\setcounter{•}{•}", "\\addtocounter{•}{•}",
    "\\newpage", "\\clearpage", "\\cleardoublepage", "\\newline", "\\linebreak", "\\pagebreak", "\\noindent",
    "\\indent", "\\par", "\\hspace{•}", "\\hspace*{•}", "\\vspace{•}", "\\vspace*{•}", "\\hfill", "\\vfill",
    "\\smallskip", "\\medskip", "\\bigskip", "\\quad", "\\qquad", "\\item", "\\item[•]", "\\hline", "\\cline{•}",
    "\\multicolumn{•}{•}{•}", "\\multirow{•}{•}{•}", "\\toprule", "\\midrule", "\\bottomrule", "\\url{•}",
    "\\href{•}{•}", "\\textbf{•}", "\\textit{•}", "\\textsl{•}", "\\textsc{•}", "\\texttt{•}", "\\textsf{•}",
    "\\textrm{•}", "\\textmd{•}", "\\textup{•}", "\\textnormal{•}", "\\emph{•}", "\\underline{•}",
    "\\textcolor{•}{•}", "\\color{•}", "\\colorbox{•}{•}", "\\tiny", "\\scriptsize", "\\footnotesize", "\\small",
    "\\normalsize", "\\large", "\\Large", "\\LARGE", "\\huge", "\\Huge", "\\bfseries", "\\itshape", "\\ttfamily",
    "\\mbox{•}", "\\fbox{•}", "\\makebox[•]{•}", "\\parbox{•}{•}", "\\raisebox{•}{•}", "\\rule{•}{•}", "\\LaTeX",
    "\\TeX", "\\ldots", "\\dots", "\\textbackslash", "\\pagestyle{•}", "\\thispagestyle{•}", "\\pagenumbering{•}",
    "\\linewidth", "\\textwidth", "\\columnwidth", "\\baselineskip", "\\parindent", "\\parskip",
    "\\frac{•}{•}", "\\dfrac{•}{•}", "\\tfrac{•}{•}", "\\sqrt{•}", "\\sqrt[•]{•}", "\\binom{•}{•}", "\\sum",
    "\\sum_{•}^{•}", "\\prod", "\\prod_{•}^{•}", "\\int", "\\int_{•}^{•}", "\\iint", "\\iiint", "\\oint",
    "\\lim_{•}", "\\limsup", "\\liminf", "\\sup", "\\inf", "\\max", "\\min", "\\arg", "\\det", "\\exp",
    "\\log", "\\ln", "\\sin", "\\cos", "\\tan", "\\cot", "\\sec", "\\csc", "\\arcsin", "\\arccos",
    "\\arctan", "\\sinh", "\\cosh", "\\tanh", "\\infty", "\\partial", "\\nabla", "\\cdot", "\\cdots",
    "\\vdots", "\\ddots", "\\times", "\\div", "\\pm", "\\mp", "\\leq", "\\geq", "\\neq", "\\approx",
    "\\equiv", "\\sim", "\\simeq", "\\propto", "\\ll", "\\gg", "\\subset", "\\subseteq", "\\supset",
    "\\supseteq", "\\in", "\\notin", "\\ni", "\\cup", "\\cap", "\\setminus", "\\emptyset", "\\varnothing",
    "\\forall", "\\exists", "\\neg", "\\land", "\\lor", "\\implies", "\\iff", "\\to", "\\mapsto",
    "\\rightarrow", "\\leftarrow", "\\Rightarrow", "\\Leftarrow", "\\Leftrightarrow", "\\leftrightarrow",
    "\\uparrow", "\\downarrow", "\\left(•\\right)", "\\right)", "\\left[•\\right]", "\\right]", "\\left\\{•\\right\\}", "\\right\\}",
    "\\left|•\\right|", "\\right|", "\\langle", "\\rangle", "\\lfloor", "\\rfloor", "\\lceil", "\\rceil",
    "\\mathrm{•}", "\\mathbf{•}", "\\mathit{•}", "\\mathsf{•}", "\\mathtt{•}", "\\mathcal{•}", "\\mathbb{•}",
    "\\mathfrak{•}", "\\boldsymbol{•}", "\\operatorname{•}", "\\text{•}", "\\hat{•}", "\\widehat{•}", "\\bar{•}",
    "\\overline{•}", "\\tilde{•}", "\\widetilde{•}", "\\vec{•}", "\\dot{•}", "\\ddot{•}", "\\overbrace{•}^{•}",
    "\\underbrace{•}_{•}", "\\overset{•}{•}", "\\underset{•}{•}", "\\stackrel{•}{•}", "\\pmod{•}", "\\bmod",
    "\\mid", "\\parallel", "\\perp", "\\angle", "\\circ", "\\bullet", "\\star", "\\ast", "\\oplus",
    "\\otimes", "\\dagger", "\\ell", "\\hbar", "\\Re", "\\Im", "\\aleph", "\\prime", "\\displaystyle",
    "\\limits", "\\nonumber", "\\notag", "\\tag{•}", "\\intertext{•}", "\\substack{•}",
    "\\alpha", "\\beta", "\\gamma", "\\delta", "\\epsilon", "\\varepsilon", "\\zeta", "\\eta", "\\theta",
    "\\vartheta", "\\iota", "\\kappa", "\\lambda", "\\mu", "\\nu", "\\xi", "\\pi", "\\varpi", "\\rho",
    "\\varrho", "\\sigma", "\\tau", "\\upsilon", "\\phi", "\\varphi", "\\chi", "\\psi", "\\omega",
    "\\Gamma", "\\Delta", "\\Theta", "\\Lambda", "\\Xi", "\\Pi", "\\Sigma", "\\Upsilon", "\\Phi", "\\Psi",
    "\\Omega"
};

const QStringList builtinEnvironments = {
    "document", "abstract", "itemize", "enumerate", "description", "figure", "figure*", "table", "table*",
    "tabular{•}", "tabular*{•}{•}", "tabularx{•}{•}", "longtable{•}", "array{•}", "center", "flushleft", "flushright",
    "quote", "quotation", "verse", "verbatim", "minipage{•}", "equation", "equation*", "align", "align*", "gather",
    "gather*", "multline", "multline*", "split", "aligned", "cases", "matrix", "pmatrix", "bmatrix", "Bmatrix",
    "vmatrix", "Vmatrix", "smallmatrix", "theorem", "lemma", "proof", "definition", "corollary", "proposition",
    "remark", "example", "frame", "frame{•}", "columns", "column{•}", "block{•}", "thebibliography{•}", "tikzpicture",
    "subfigure{•}", "lstlisting", "minted{•}", "titlepage"
};

QString findProgram(const QString &name)
{
#ifdef Q_OS_WIN
    // Windows' own order without the current folder: beside the app, then PATH. A missing tool gives
    // a path that does not exist, so starting it fails instead of searching again.
    const QString folder = QCoreApplication::applicationDirPath();
    QString path = QStandardPaths::findExecutable(name, {folder});
    if (path.isEmpty()) path = QStandardPaths::findExecutable(name);
    return path.isEmpty() ? folder + '/' + name : path;
#else
    return name;
#endif
}

bool leavesServer(const QString &path, const QString &fromFile)
{
    auto server = [](QString p)
    {
        p.replace('\\', '/');
        return p.startsWith("//") ? p.section('/', 2, 2).toLower() : QString();
    };
    const QString target = server(path);
    // "?" and "." start device paths, which can name any server further on.
    return !target.isEmpty() && (target == "?" || target == "." || target != server(fromFile));
}

// Package and class names (and where each .sty lives) from the TeX Live ls-R databases.
struct TexTree
{
    QStringList styles, classes;
    QHash<QString, QString> styleDirectories; // package name -> directory; directory strings are shared
};

static TexTree loadTexTree()
{
    TexTree tree;
    QProcess kpsewhich;
    kpsewhich.start(findProgram("kpsewhich"), {"--all", "ls-R"});
    if (!kpsewhich.waitForFinished(3000)) return tree;
    for (const auto &path : QString::fromLocal8Bit(kpsewhich.readAllStandardOutput()).split('\n', Qt::SkipEmptyParts))
    {
        QFile file(path.trimmed());
        if (!file.open(QIODevice::ReadOnly)) continue;
        QString root = QFileInfo(file.fileName()).absolutePath(), directory = root;
        // ls-R lists "path:" lines followed by the names in that directory.
        while (!file.atEnd())
        {
            QString name = QString::fromUtf8(file.readLine()).trimmed();
            if (name.endsWith(':')) directory = QDir::cleanPath(root + '/' + name.chopped(1));
            else if (name.endsWith(".sty") && !tree.styleDirectories.contains(name.chopped(4)))
            {
                tree.styles << name.chopped(4);
                tree.styleDirectories.insert(name.chopped(4), directory);
            }
            else if (name.endsWith(".cls")) tree.classes << name.chopped(4);
        }
    }
    return tree;
}

// Started in the background by the first editor, so the first \usepackage{ does not wait for it.
static std::shared_future<TexTree> &texTreeLoad()
{
    static std::shared_future<TexTree> load = std::async(std::launch::async, loadTexTree).share();
    return load;
}

static const TexTree &texTree() { return texTreeLoad().get(); }

// Public commands and environments of a package without curated data: \newcommand-style
// definitions in its .sty and in the packages it requires (one level). \def and @-names are skipped.
static PackageWords scannedPackage(const QString &name, int depth = 0)
{
    static QHash<QString, PackageWords> cache;
    if (auto found = cache.constFind(name); found != cache.cend()) return *found;
    PackageWords words;
    QString directory = texTree().styleDirectories.value(name);
    QFile file(directory + '/' + name + ".sty");
    if (!directory.isEmpty() && file.open(QIODevice::ReadOnly))
    {
        static const QRegularExpression definition(
            R"(\\(newcommand|providecommand|DeclareRobustCommand|DeclareMathOperator|NewDocumentCommand|DeclareDocumentCommand|NewExpandableDocumentCommand)\*?\s*\{?\s*\\([A-Za-z]+)(?![A-Za-z@])\s*\}?\s*(?:\[(\d)\]|\{([^{}]*)\})?)"
            R"(|\\(?:newenvironment|NewDocumentEnvironment)\*?\s*\{([A-Za-z*]+)\})"
            R"(|\\RequirePackage(?:\[[^\]]*\])?\{([^{}]+)\})");
        QString text = QString::fromLatin1(file.readAll());
        for (auto it = definition.globalMatch(text); it.hasNext();)
        {
            auto match = it.next();
            if (match.hasCaptured(2))
            {
                // [n] counts arguments; an xparse spec counts its mandatory "m" arguments.
                int arguments = match.captured(3).toInt();
                if (match.captured(1).contains("DocumentCommand")) arguments = match.captured(4).count('m');
                words.commands << "\\" + match.captured(2) + QString("{•}").repeated(arguments);
            }
            else if (match.hasCaptured(5)) words.environments << match.captured(5);
            else if (depth == 0)
                for (const auto &required : match.captured(6).split(',', Qt::SkipEmptyParts))
                {
                    PackageWords inner = scannedPackage(required.trimmed(), 1);
                    words.commands += inner.commands;
                    words.environments += inner.environments;
                }
        }
        words.commands.removeDuplicates();
        words.environments.removeDuplicates();
    }
    cache.insert(name, words);
    return words;
}

// Source text: the open tab's (unsaved edits included), else the file on disk.
static QString sourceText(const QString &path, const QList<Editor *> &editors, bool *complete = nullptr)
{
    const QString clean = QDir::cleanPath(path);
    for (const auto *editor : editors)
    {
        const QString open = editor->property("path").toString();
        if (!open.isEmpty() && QDir::cleanPath(QFileInfo(open).absoluteFilePath()) == clean) return editor->toPlainText();
    }
    static QHash<QString, QPair<QDateTime, QString>> cache;
    QFileInfo info(clean);
    if (!info.isFile()) { if (complete) *complete = false; return {}; }
    auto &cached = cache[clean];
    if (cached.first != info.lastModified())
    {
        QFile file(clean);
        if (!file.open(QIODevice::ReadOnly)) { if (complete) *complete = false; return {}; }
        const QByteArray bytes = file.readAll();
        if (file.error() != QFile::NoError || !bytes.isValidUtf8())
        {
            if (complete) *complete = false;
            return {};
        }
        cached = {info.lastModified(), QString::fromUtf8(bytes)};
    }
    return cached.second;
}

const QStringList verbatimEnvironments = {"verbatim", "verbatim*", "Verbatim", "lstlisting", "minted", "comment", "filecontents"};

// Keep UTF-16 positions and line numbers aligned with QTextCursor.
QString maskedSource(const QString &text, bool keepComments)
{
    static const QRegularExpression raw(
        R"((?<!\\)(?:\\\\)*\K(%[^\n]*|\\verb\*?([^a-zA-Z\s])[^\n]*?\2|\\begin\s*\{(verbatim\*?|Verbatim|lstlisting|minted|comment|filecontents)\}[\s\S]*?(?:\\end\s*\{\3\}|\z)))");
    QString out = text;
    for (auto it = raw.globalMatch(text); it.hasNext();)
    {
        const auto m = it.next();
        if (keepComments && text.at(m.capturedStart()) == '%') continue;
        for (int i = m.capturedStart(); i < m.capturedEnd(); ++i)
            if (text.at(i) != '\n') out[i] = ' ';
    }
    return out;
}

QString Editor::spellingText(const QString &text, bool typst)
{
    if (typst)
    {
        QStringList lines = text.split('\n');
        int state = 0;
        static const QRegularExpression code(R"(#[-\w.]+|@[-\w:]+|<[-\w:]+>)");
        for (QString &line : lines)
        {
            const auto blank = [&line](int from, int to) { line.replace(from, to - from, QString(to - from, ' ')); };
            QList<std::pair<int, int>> parts;
            state = typstLine(line, state, [&](int from, int to, int) { parts << std::pair{from, to}; });
            for (const auto &[from, to] : parts) blank(from, to);
            for (auto m = code.match(line); m.hasMatch(); m = code.match(line)) blank(int(m.capturedStart()), int(m.capturedEnd()));
        }
        return lines.join('\n');
    }
    QString source = maskedSource(text);
    static const QRegularExpression skip(
        R"(\\begin\{(equation\*?|align\*?|gather\*?|math|displaymath)\}[\s\S]*?\\end\{\1\}|\\(?:label|[a-zA-Z]*[rR]ef|[a-zA-Z]*[cC]ite[a-zA-Z]*|includegraphics|url|input|include|begin|end|usepackage|documentclass|bibliography|addbibresource)\*?\s*(?:\[[^\]]*\]\s*)*\{[^{}]*\}|\\\[[\s\S]*?\\\]|\\\([\s\S]*?\\\)|\\\$|(\${1,2})(?:\\.|[^$\\])*?\2|\\[a-zA-Z@]+)");
    const QString original = source;
    for (auto it = skip.globalMatch(original); it.hasNext();)
    {
        auto m = it.next();
        for (int i = m.capturedStart(); i < m.capturedEnd(); ++i)
            if (original[i] != '\n') source[i] = ' ';
    }
    return source;
}

struct RefLocation { QString path; int line; };
struct ProjectRefs
{
    QList<ProjectSource> sources;
    bool complete = true;
    QStringList labels;
    QHash<QString, RefLocation> labelLocations;
    QStringList bibFiles;
};

// Follows \input/\include/\subfile from the root as the build does, collecting labels and bibliographies.
static ProjectRefs projectRefs(const QString &root, const QList<Editor *> &editors)
{
    static const QRegularExpression command(
        R"((?<!\\)(?:\\\\)*\K\\(input|include|subfile|bibliography|addbibresource|label)\s*(?:\[[^\]]*\])?\{([^{}]+)\})");
    const QString cleanRoot = QDir::cleanPath(QFileInfo(root).absoluteFilePath());
    QDir base = QFileInfo(cleanRoot).absoluteDir();
    ProjectRefs refs;
    QStringList queue{cleanRoot};
    QSet<QString> seen;
    while (!queue.isEmpty() && seen.size() < 300)
    {
        QString path = queue.takeFirst();
        if (seen.contains(path)) continue;
        seen.insert(path);
        QString text = sourceText(path, editors, &refs.complete);
        text.replace("\r\n", "\n").replace('\r', '\n').replace(QChar::Nbsp, ' ');
        refs.sources.append({path, text});
        text = maskedSource(text);
        int pos = 0, line = 1;
        for (auto it = command.globalMatch(text); it.hasNext();)
        {
            auto match = it.next();
            line += int(std::count(text.cbegin() + pos, text.cbegin() + match.capturedStart(), QChar('\n')));
            pos = match.capturedStart();
            QString kind = match.captured(1);
            if (kind == "label")
            {
                QString name = match.captured(2).trimmed();
                refs.labels << name;
                if (!refs.labelLocations.contains(name)) refs.labelLocations.insert(name, {path, line});
                continue;
            }
            bool bib = kind == "bibliography" || kind == "addbibresource";
            QString suffix = bib ? ".bib" : ".tex";
            for (const auto &name : match.captured(2).split(',', Qt::SkipEmptyParts))
            {
                QString file = QDir::cleanPath(base.absoluteFilePath(name.trimmed()));
                if (leavesServer(file, cleanRoot))
                {
                    refs.complete &= bib;
                    continue;
                }
                if (!file.endsWith(suffix) && QFileInfo(file + suffix).isFile()) file += suffix; // TeX tries name.tex first
                (bib ? refs.bibFiles : queue) << file;
            }
        }
    }
    refs.complete &= queue.isEmpty();
    return refs;
}

QList<ProjectSource> Editor::projectSources(bool *complete) const
{
    const QString path = property("path").toString();
    if (!latex())
    {
        if (complete) *complete = true;
        return {{path, toPlainText()}};
    }
    const QString root = path.isEmpty() ? QString() : BuildRunner::rootFile(path);
    auto refs = root.isEmpty() ? ProjectRefs{} : projectRefs(root, window()->findChildren<Editor *>());
    if (complete) *complete = refs.complete && (path.isEmpty() || !root.isEmpty());
    for (const auto &file : refs.sources)
        if (file.path == path) return refs.sources;
    refs.sources.append({path, toPlainText()});
    return refs.sources;
}

QList<LabelHit> Editor::labelHits(const QString &text)
{
    static const QRegularExpression command(
        R"((?<!\\)(?:\\\\)*\K\\(label|ref|eqref|autoref|cref|Cref|pageref|nameref|vref|subref)\*?\s*\{([^{}]*)\})");
    const QString source = maskedSource(text);
    QList<LabelHit> hits;
    for (auto it = command.globalMatch(source); it.hasNext();)
    {
        const auto m = it.next();
        if (m.captured(1) == "label" && m.capturedView(2).contains(',')) continue;
        int start = m.capturedStart(2);
        for (const auto part : m.capturedView(2).split(','))
        {
            auto key = part.trimmed();
            const int offset = start + int(key.data() - part.data());
            if (!key.isEmpty() && QStringView(text).mid(offset, key.size()) == key)
                hits.append({key.toString(), offset, m.captured(1) == "label"});
            start += part.size() + 1;
        }
    }
    return hits;
}

QString Editor::labelAtCursor() const
{
    const int pos = textCursor().position();
    for (const auto &hit : labelHits(toPlainText()))
        if (pos >= hit.start && pos <= hit.start + hit.key.size()) return hit.key;
    return {};
}

QStringList Editor::bibliographies() const
{
    const QString root = BuildRunner::rootFile(property("path").toString());
    if (root.isEmpty()) return {};
    auto files = projectRefs(root, window()->findChildren<Editor *>()).bibFiles;
    for (auto &file : files)
        if (!file.endsWith(".bib", Qt::CaseInsensitive)) file += ".bib";
    files.removeDuplicates();
    return files;
}

struct BibEntry { QString key; QString path; int line; };

static QList<BibEntry> bibEntries(const QStringList &files, const QList<Editor *> &editors = {})
{
    static QHash<QString, QPair<QDateTime, QList<QPair<QString, int>>>> cache;
    static const QRegularExpression entry(R"(@(?!string|comment|preamble)[A-Za-z]+\s*[{(]\s*([^,\s{}()]+)\s*,)",
        QRegularExpression::CaseInsensitiveOption);
    auto parse = [](const QString &text)
    {
        QList<QPair<QString, int>> out;
        int pos = 0, line = 1;
        for (auto it = entry.globalMatch(text); it.hasNext();)
        {
            auto match = it.next();
            line += int(std::count(text.cbegin() + pos, text.cbegin() + match.capturedStart(), QChar('\n')));
            pos = match.capturedStart();
            out << QPair{match.captured(1), line};
        }
        return out;
    };
    QList<BibEntry> entries;
    for (const auto &path : files)
    {
        QFileInfo info(path);
        const QString abs = QDir::cleanPath(info.absoluteFilePath());
        const Editor *open = nullptr;
        for (const auto *editor : editors)
        {
            const QString p = editor->property("path").toString();
            if (!p.isEmpty() && QDir::cleanPath(QFileInfo(p).absoluteFilePath()) == abs) { open = editor; break; }
        }
        if (open)
        {
            for (const auto &[key, line] : parse(open->toPlainText())) entries << BibEntry{key, abs, line};
            continue;
        }
        if (!info.isFile()) continue;
        auto &cached = cache[abs];
        if (cached.first != info.lastModified())
        {
            QFile file(abs);
            if (!file.open(QIODevice::ReadOnly)) continue;
            cached = {info.lastModified(), parse(QString::fromUtf8(file.readAll()))};
        }
        for (const auto &[key, line] : cached.second) entries << BibEntry{key, abs, line};
    }
    return entries;
}

static bool &lightFlag()
{
    static bool light = false;
    return light;
}

void setLightTheme(bool on) { lightFlag() = on; }
bool lightTheme() { return lightFlag(); }

// Colour tokens. Call sites name a role by a fixed hex key (mostly the historical Material 3 teal
// dark values); this table resolves it for each theme. Neutral greys after the clean macOS editors
// (CotEditor, MarkEdit): white text area between two tinted panes, one blue accent, three syntax hues.
struct Ink { const char *dark, *light; };
QFont monoFont(double points)
{
    QFont mono;
    mono.setFamilies({"JetBrains Mono", "JetBrainsMono Nerd Font Mono", "Input Mono", "monospace"});
    mono.setStyleHint(QFont::Monospace);
    mono.setPointSizeF(points);
    return mono;
}

static const QHash<QString, Ink> &inkColors()
{
    static const QHash<QString, Ink> colors = {
        // UI roles
        {"#0E1514", {"#1C1C1E", "#FFFFFF"}}, // base: editor and its header
        {"#161D1C", {"#262629", "#F5F5F7"}}, // surface: inputs, PDF backdrop
        {"#121A19", {"#262629", "#F5F5F7"}}, // side bar
        {"#1A2120", {"#1C1C1E", "#FFFFFF"}}, // window, menu row
        {"#1F2624", {"#323236", "#EBEBEE"}}, // hover, capsules, tab track
        {"#252B2A", {"#2A2A2D", "#FFFFFF"}}, // menus, popups
        {"#324B48", {"#3E3E43", "#E2E2E6"}}, // selected item
        {"#CCE8E4", {"#FFFFFF", "#1D1D1F"}}, // text on a selected item
        {"#3C625E", {"#2F4F7F", "#C7DEFC"}}, // text selection, selected row with the keyboard
        {"#3F4947", {"#343438", "#E8E8EB"}}, // hairlines, tracks on a tinted pane
        {"#5D6462", {"#5C5C62", "#BDBDC2"}}, // disabled glyphs
        {"#899391", {"#8E8E95", "#6C6C72"}}, // quiet text: line numbers, headings of lists
        {"#BEC9C6", {"#AEAEB5", "#5C5C62"}}, // secondary text, icons
        {"#DDE4E2", {"#EBEBEE", "#1D1D1F"}}, // primary text
        {"#5B5B60", {"#5B5B60", "#FFFFFF"}}, // the raised half of a switch: selected tab, Files | Outline
        {"#38383C", {"#38383C", "#FFFFFF"}}, // capsules on a tinted pane
        {"#81D5CC", {"#2F8FFF", "#007AFF"}}, // accent: primary action, focus ring, SyncTeX band
        {"#77C8C0", {"#4C9EFF", "#0068DB"}}, // accent hover
        {"#003733", {"#FFFFFF", "#FFFFFF"}}, // text on the accent
        {"#00504B", {"#2F8FFF", "#007AFF"}}, // checked box
        // Callouts in Markdown: note, tip, important, warning, caution
        {"#0A84FF", {"#0A84FF", "#007AFF"}},
        {"#30D158", {"#30D158", "#248A3D"}},
        {"#BF5AF2", {"#BF5AF2", "#8944AB"}},
        {"#FF9F0A", {"#FF9F0A", "#C93400"}},
        {"#FF453A", {"#FF453A", "#D70015"}},
        {"#FFB4AB", {"#FF6961", "#D70015"}}, // error
        {"#CCA700", {"#F5B83D", "#C27400"}}, // warning
        {"#555555", {"#555555", "#555555"}},
        // Mermaid diagrams: the themes "dark" and "default" of Mermaid
        {"#ECECFF", {"#1F2020", "#ECECFF"}}, // box
        {"#9370DB", {"#CCCCCC", "#9370DB"}}, // its border
        {"#333333", {"#D3D3D3", "#333333"}}, // arrow
        {"#E8E8E8", {"#585858", "#E8E8E8"}}, // behind the words on an arrow
        // Syntax: commands, names and math each have one hue
        {"#7FA8C9", {"#D79AC0", "#8A3A6B"}}, // command
        {"#B294BB", {"#D79AC0", "#8A3A6B"}}, // \begin, \end
        {"#DCDCAA", {"#D79AC0", "#8A3A6B"}}, // heading argument (bold)
        {"#7DC4B4", {"#86B6E3", "#2B5F91"}}, // environment name
        {"#C9A28A", {"#E0A87E", "#8F4A1B"}}, // label and citation keys
        {"#A8C98A", {"#E0A87E", "#8F4A1B"}}, // math
        {"#79BFD6", {"#E0A87E", "#8F4A1B"}}, // math command
        {"#CDB483", {"#AEAEB5", "#5C5C62"}}, // & ~
        {"#6F9080", {"#8E8E95", "#6C6C72"}}, // comment (italic)
        {"#C8B466", {"#8E8E95", "#6C6C72"}}, {"#B084B0", {"#8E8E95", "#6C6C72"}}, {"#6B9DB8", {"#8E8E95", "#6C6C72"}}}; // braces
    return colors;
}

QColor themeColor(const QString &token)
{
    const auto it = inkColors().constFind(token.toUpper());
    return QColor(it == inkColors().cend() ? token : QString(lightFlag() ? it->light : it->dark));
}

QString themed(QString text)
{
    // One pass, so a colour is resolved exactly once even if its result is also a token.
    static const QRegularExpression hex("#[0-9A-Fa-f]{6}");
    QString result;
    qsizetype last = 0;
    for (auto it = hex.globalMatch(text); it.hasNext();)
    {
        const auto match = it.next();
        result += QStringView(text).mid(last, match.capturedStart() - last);
        result += themeColor(match.captured()).name().toUpper();
        last = match.capturedEnd();
    }
    result += QStringView(text).mid(last);
    return result;
}

SmoothScroll::SmoothScroll(QAbstractScrollArea *area, int wheelStep, double touchpadFactor)
    : QObject(area), m_area(area), m_animation(area->verticalScrollBar(), "value", this), m_wheelStep(wheelStep),
      m_touchpadFactor(touchpadFactor)
{
    m_animation.setEasingCurve(QEasingCurve::OutCubic);
    area->viewport()->installEventFilter(this);
    auto *bar = area->verticalScrollBar();
    connect(bar, &QScrollBar::sliderPressed, &m_animation, &QPropertyAnimation::stop);
}

void SmoothScroll::stop()
{
    m_animation.stop();
    m_samples.clear();
}

bool SmoothScroll::eventFilter(QObject *, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress) { m_animation.stop(); return false; }
    if (event->type() != QEvent::Wheel) return false;
    auto *wheel = static_cast<QWheelEvent *>(event);
    if (wheel->modifiers().testFlag(Qt::ControlModifier)) return false;
    auto *bar = m_area->verticalScrollBar();
    qint64 time = qint64(wheel->timestamp());
    switch (wheel->phase())
    {
    case Qt::ScrollBegin:
        m_animation.stop();
        m_samples.clear();
        m_systemMomentum = false;
        break;
    case Qt::ScrollMomentum:
        m_systemMomentum = true; // the platform animates inertia itself (macOS)
        break;
    case Qt::ScrollEnd:
    {
        // Wayland/libinput stop when the fingers lift; continue with the finger's velocity.
        qint64 first = m_samples.isEmpty() ? time : m_samples.first().first;
        bool moving = !m_samples.isEmpty() && time - m_samples.last().first < 60;
        double pixels = 0;
        for (const auto &sample : m_samples) pixels += sample.second;
        double velocity = pixels / std::max<qint64>(16, time - first); // px per ms
        m_samples.clear();
        if (!m_systemMomentum && moving && std::abs(velocity) > 0.3)
        {
            constexpr int duration = 800;
            // OutCubic starts at 3 × distance / duration, so this distance matches the finger speed.
            int target = std::clamp(bar->value() - qRound(velocity * duration / 3), bar->minimum(), bar->maximum());
            m_animation.stop();
            m_animation.setDuration(duration);
            m_animation.setStartValue(bar->value());
            m_animation.setEndValue(target);
            m_animation.start();
        }
        wheel->accept();
        return true;
    }
    default:
        break;
    }
    // Qt on Wayland gives mouse wheel notches a small pixelDelta (15) as well as angleDelta (120);
    // only phased events come from touchpads, so unphased notches use the wheel step.
    bool notch = wheel->phase() == Qt::NoScrollPhase && wheel->angleDelta().y() != 0;
    if (!wheel->pixelDelta().isNull() && !notch)
    {
        m_animation.stop();
        if (wheel->pixelDelta().y() != 0)
        {
            int pixels = qRound(wheel->pixelDelta().y() * m_touchpadFactor);
            bar->setValue(bar->value() - pixels);
            m_samples.append({time, pixels});
            while (m_samples.size() > 1 && time - m_samples.first().first > 100) m_samples.removeFirst();
        }
        if (wheel->pixelDelta().x() != 0)
        {
            auto *horizontal = m_area->horizontalScrollBar();
            horizontal->setValue(horizontal->value() - wheel->pixelDelta().x());
        }
        wheel->accept();
        return true;
    }
    if (wheel->angleDelta().y() == 0) return false;
    int previousTarget = m_animation.state() == QAbstractAnimation::Running
        ? m_animation.endValue().toInt() : bar->value();
    int distance = qRound(wheel->angleDelta().y() / 120.0 * m_wheelStep);
    int target = std::clamp(previousTarget - distance, bar->minimum(), bar->maximum());
    m_animation.stop();
    m_animation.setDuration(140);
    m_animation.setStartValue(bar->value());
    m_animation.setEndValue(target);
    m_animation.start();
    wheel->accept();
    return true;
}

LatexHighlighter::LatexHighlighter(QTextDocument *document) : QSyntaxHighlighter(document) {}

namespace
{
// Block state: brace depth (bits 0-7), mode (bits 8-11), environment index (bits 12-19).
enum Mode { Text, InlineMath, DisplayMath, MathEnvironment, Verbatim };
int modeBefore(const QTextBlock &block) { return (std::max(0, block.previous().userState()) >> 8) & 0xF; }
const QStringList mathEnvironments = {"equation", "equation*", "align", "align*", "gather", "gather*", "multline", "multline*",
    "flalign", "flalign*", "alignat", "alignat*", "eqnarray", "eqnarray*", "displaymath", "math"};
const QStringList keywordCommands = {"begin", "end", "item", "part", "chapter", "section", "subsection", "subsubsection",
    "paragraph", "subparagraph", "frametitle", "framesubtitle", "documentclass", "usepackage", "input", "include",
    "maketitle", "tableofcontents", "newcommand", "renewcommand", "def", "usetheme", "title", "author", "date", "label",
    "ref", "eqref", "cite"};
const QStringList headingCommands = {"part", "chapter", "section", "subsection", "subsubsection", "paragraph",
    "subparagraph", "frametitle", "framesubtitle", "title", "caption"};
const QStringList keyCommands = {"label", "ref", "eqref", "pageref", "autoref", "cref", "Cref", "nameref", "cite", "citep",
    "citet", "parencite", "textcite", "autocite", "footcite", "nocite", "includegraphics", "input", "include",
    "usepackage", "documentclass", "bibliography", "addbibresource", "usetheme", "url", "href"};
const QStringList textInMath = {"text", "textrm", "textbf", "textit", "mbox", "intertext", "operatorname"};

struct Formats
{
    QTextCharFormat command, keyword, heading, environment, key, math, mathCommand, special, comment, plain;
    QTextCharFormat braces[3];
};

const Formats &formats()
{
    static const Formats formats = []
    {
        // LaTeX Workshop roles; themeColor() resolves them to soft hues for each theme.
        Formats f;
        auto color = [](QTextCharFormat &format, const char *hex) { format.setForeground(themeColor(hex)); };
        color(f.command, "#7FA8C9");
        color(f.keyword, "#B294BB");
        color(f.heading, "#DCDCAA");
        f.heading.setFontWeight(QFont::Bold);
        color(f.environment, "#7DC4B4");
        color(f.key, "#C9A28A");
        color(f.math, "#A8C98A");
        color(f.mathCommand, "#79BFD6");
        color(f.special, "#CDB483");
        color(f.comment, "#6F9080");
        f.comment.setFontItalic(true);
        color(f.braces[0], "#C8B466");
        color(f.braces[1], "#B084B0");
        color(f.braces[2], "#6B9DB8");
        return f;
    }();
    return formats;
}
}

void Editor::setTypst(bool on)
{
    if (on == typst()) return;
    document()->setProperty("typst", on);
    document()->findChild<QSyntaxHighlighter *>()->rehighlight();
}

void Editor::setMarkdown(bool on)
{
    if (on == markdown()) return;
    document()->setProperty("markdown", on);
    document()->findChild<QSyntaxHighlighter *>()->rehighlight();
    if (!on) { setReading(false); setBeside(false); }
}

bool Editor::reading() const { return m_reader && !m_beside && !m_reader->isHidden(); }

QRect Editor::pageRect() const
{
    return m_beside ? QRect(width() / 2, 0, width() - width() / 2, height()) : rect();
}

void Editor::setBeside(bool on)
{
    if (on == m_beside || (on && !markdown())) return;
    setReading(false);
    m_beside = on;
    if (on)
    {
        if (!m_reader) m_reader = new MarkdownView(this);
        m_reader->open(cursorForPosition(QPoint(0, 0)).blockNumber() + 1);
    }
    else m_reader->hide();
    for (auto set : {&QAbstractScrollArea::setHorizontalScrollBarPolicy, &QAbstractScrollArea::setVerticalScrollBarPolicy}) (this->*set)(on ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);
    keepPlace([this] { updateGutterGeometry(); });
    emit readingChanged();
}

void Editor::setReading(bool on)
{
    if (on == reading() || (on && !markdown())) return;
    if (on)
    {
        setBeside(false);
        if (!m_reader) m_reader = new MarkdownView(this);
        m_completion->popup()->hide();
        const bool focus = hasFocus();
        m_reader->open(cursorForPosition(QPoint(0, 0)).blockNumber() + 1);
        setFocusProxy(m_reader); // the keys scroll the page; the source stays as it is
        if (focus) m_reader->setFocus();
        for (auto set : {&QAbstractScrollArea::setHorizontalScrollBarPolicy, &QAbstractScrollArea::setVerticalScrollBarPolicy}) (this->*set)(Qt::ScrollBarAlwaysOff); // they would lie on the page
    }
    else
    {
        const bool focus = m_reader->hasFocus();
        const int line = m_reader->line();
        setFocusProxy(nullptr);
        m_reader->hide();
        for (auto set : {&QAbstractScrollArea::setHorizontalScrollBarPolicy, &QAbstractScrollArea::setVerticalScrollBarPolicy}) (this->*set)(Qt::ScrollBarAsNeeded);
        if (focus) setFocus();
        if (const auto block = document()->findBlockByNumber(line - 1); line && block.isValid())
        {
            setTextCursor(QTextCursor(block));
            verticalScrollBar()->setValue(verticalScrollBar()->value() + cursorRect().top());
        }
    }
    emit readingChanged();
}

// Block states of a Markdown file, clear of the bits LaTeX uses: an open code fence with its character and length, or front matter.
constexpr int MarkdownFence = 1 << 20, MarkdownTilde = 1 << 21, MarkdownLength = 22, MarkdownFront = 1 << 29;

bool rawText(const QTextBlock &block) { return modeBefore(block) == Verbatim; }

// One line of Typst: part(from, to, kind) gets its comments, raw text, strings and formulas; the result is the
// state at the end, which the next line starts with. The kinds that are open there also go to *open.
int typstLine(const QString &text, int state, const std::function<void(int, int, int)> &part, int *open)
{
    const int n = int(text.size());
    int math = 0, from = 0, i = 0;
    const auto found = [&](int start, int end, int kind) { if (part && end > start) part(start, end, kind); };
    while (i < n)
    {
        if (state & (TypstComment | TypstRaw))
        {
            const QString close = state & TypstComment ? "*/" : "```";
            const int end = int(text.indexOf(close, i));
            if (end < 0) break;
            i = end + int(close.size());
            found(from, i, state & (TypstComment | TypstRaw));
            state &= ~(TypstComment | TypstRaw);
            math = i;
            continue;
        }
        const QChar c = text[i];
        const auto rest = QStringView(text).mid(i, 3);
        int kind = 0, end = n;
        if (rest.startsWith(u"/*") || rest == u"```")
        {
            if (state & TypstMath) found(math, i, TypstMath);
            from = i;
            state |= c == '/' ? TypstComment : TypstRaw;
            i += c == '/' ? 2 : 3;
            continue;
        }
        if (rest.startsWith(u"//") && (i == 0 || text[i - 1] != ':')) kind = TypstComment;
        else if (c == '`') { kind = TypstRaw; end = int(text.indexOf('`', i + 1)); }
        else if (c == '"' && ((state & TypstMath) || text.left(i).contains('#')))
        {
            kind = TypstString;
            for (end = i + 1; end < n && text[end] != '"'; ++end) if (text[end] == '\\') ++end;
            if (end >= n) end = -1;
        }
        if (kind)
        {
            const bool cut = end < 0 || kind == TypstComment;
            if (state & TypstMath) found(math, i, TypstMath);
            math = cut ? n : end + 1;
            found(i, math, kind);
            if (cut && open) *open = kind | state;
            if (cut) return state;
            i = math;
            continue;
        }
        if (c == '\\') ++i;
        else if (c == '$' && (state & TypstMath)) { found(math, i + 1, TypstMath); state &= ~TypstMath; }
        else if (c == '$') { math = i; state |= TypstMath; }
        ++i;
    }
    if (state & (TypstComment | TypstRaw)) found(from, n, state & (TypstComment | TypstRaw));
    else if (state & TypstMath) found(math, n, TypstMath);
    if (open) *open = state;
    return state;
}

int typstAt(const QTextBlock &block, int column)
{
    int open = 0;
    typstLine(block.text().left(column), std::max(0, block.previous().userState()) & 7, {}, &open);
    return open;
}

// Text that is not read as markup: verbatim, \\verb|…| and comments.
bool Editor::rawAt(int position) const
{
    const auto block = document()->findBlock(position);
    QString before = block.text().left(position - block.position());
    if (typst()) return typstAt(block, int(before.size())) & (TypstComment | TypstRaw | TypstString);
    if (markdown()) return (std::max(0, block.previous().userState()) & MarkdownFence) || before.count('`') % 2;
    if (rawText(block)) return true;
    static const QRegularExpression verb(R"(\\(?:verb|lstinline(?:\[[^\]]*\])?)\*?([^A-Za-z\s*{\[]).*?(\1|$))"), begin(R"(\\begin\s*\{([^{}]+)\})");
    for (auto it = verb.globalMatch(before); it.hasNext();)
    {
        const auto m = it.next();
        if (!m.capturedLength(2)) return true;
        before.replace(m.capturedStart(), m.capturedLength(), QString(m.capturedLength(), ' '));
    }
    if (codeOf(before).size() < before.size()) return true;
    const auto m = begin.match(before);
    return m.hasMatch() && verbatimEnvironments.contains(m.captured(1)) && !before.contains("\\end{" + m.captured(1));
}
bool dollarMathOpen(const QTextBlock &block) { return modeBefore(block) == InlineMath && !block.text().trimmed().isEmpty(); }

void LatexHighlighter::highlightMarkdown(const QString &text)
{
    const Formats &f = formats();
    const int n = int(text.size()), before = std::max(0, previousBlockState());
    setCurrentBlockState(0);
    static const QRegularExpression fence(R"(^[ >\t]*(`{3,}|~{3,})(.*)$)"), opening(R"(^[ >\t]*(?:(?:[-+*]|\d{1,9}[.)])[ \t]+)?(`{3,}|~{3,})(.*)$)"), front(R"(^(?:---|\.\.\.)\s*$)");
    if ((before & MarkdownFront) || (currentBlock().blockNumber() == 0 && text.trimmed() == "---"))
    {
        setFormat(0, n, f.comment);
        if (!(before & MarkdownFront) || !front.match(text).hasMatch()) setCurrentBlockState(MarkdownFront);
        return;
    }
    const auto m = (before & MarkdownFence ? fence : opening).match(text);
    if (before & MarkdownFence)
    {
        setFormat(0, n, f.key);
        const bool closed = m.hasMatch() && m.captured(2).trimmed().isEmpty() && (m.captured(1)[0] == '~') == bool(before & MarkdownTilde)
            && m.capturedLength(1) >= (before >> MarkdownLength & 0x3F);
        if (!closed) setCurrentBlockState(before);
        return;
    }
    if (m.hasMatch() && !m.captured(2).contains('`'))
    {
        setFormat(0, n, f.key);
        setCurrentBlockState(MarkdownFence | (m.captured(1)[0] == '~' ? MarkdownTilde : 0) | std::min(int(m.capturedLength(1)), 0x3F) << MarkdownLength);
        return;
    }
    static const QRegularExpression heading(R"(^ {0,3}#{1,6}(?:\s.*)?$)"), marker(R"(^[ \t]*(?:>[ \t]*)*(?:(?:[-+*]|\d+[.)])[ \t]+(?:\[[ xX]\](?=\s))?)?)");
    if (heading.match(text).hasMatch()) { setFormat(0, n, f.heading); return; }
    // The marks of a list in three colours by their level, as in Inkdrop.
    const int mark = int(marker.match(text).capturedLength());
    int indent = 0;
    while (indent < n && text[indent] == ' ') ++indent;
    setFormat(0, mark, indent < 2 ? f.command : indent < 4 ? f.key : f.environment);
    static const QRegularExpression alert(R"(^[ \t]*(?:>[ \t]*)+\[!([A-Za-z]+)\]\s*$)"), done(R"(\[[xX]\]$)");
    if (const auto m = alert.match(text); m.hasMatch())
        if (const QColor colour = calloutColor(m.captured(1)); colour.isValid())
        {
            QTextCharFormat title;
            title.setForeground(colour);
            title.setFontWeight(QFont::Bold);
            setFormat(0, n, title);
            return;
        }
    static const QRegularExpression token(
        R"((?<code>(`+)(?!`).+?(?<!`)\2(?!`))|(?<escape>\\[^\w\s])|(?<comment><!--.*?-->)|(?<math>\$\$.+?\$\$|(?<![\w$])\$[^\s$](?:[^$]*[^\s$])?\$(?![\d$])))"
        R"(|!?\[(?<text>[^\]]*)\](?<url>\([^)]*\)|\[[^\]]*\])|(?<link><?https?://[^\s<>)]+>?)|(?<bold>(\*\*|__)(?=\S).+?(?<=\S)\g{10})|(?<italic>(?<![\w*])([*_])(?=[^\s*_]).*?(?<=[^\s*_])\g{12}(?![\w*])))");
    for (auto it = token.globalMatch(text); it.hasNext();)
    {
        const auto part = it.next();
        const auto paint = [&](const char *name, QTextCharFormat format) { if (part.hasCaptured(name)) setFormat(int(part.capturedStart(name)), int(part.capturedLength(name)), format); };
        QTextCharFormat bold, italic;
        bold.setFontWeight(QFont::Bold);
        italic.setFontItalic(true);
        QTextCharFormat code = f.key;
        code.setBackground(themeColor("#1F2624"));
        paint("code", code);
        paint("comment", f.comment);
        paint("math", f.math);
        paint("text", f.environment);
        paint("url", f.special);
        paint("link", f.environment);
        paint("bold", bold);
        paint("italic", italic);
    }
    if (done.match(text.left(mark).trimmed()).hasMatch())
    {
        QTextCharFormat finished;
        finished.setForeground(f.comment.foreground());
        finished.setFontStrikeOut(true);
        int from = mark;
        while (from < n && text[from].isSpace()) ++from;
        setFormat(from, n - from, finished);
    }
}

bool Editor::fenceOpen(const QTextBlock &block) const { return std::max(0, block.userState()) & MarkdownFence; }

void LatexHighlighter::highlightBlock(const QString &text)
{
    const Formats &f = formats();
    if (document()->property("typst").toBool())
    {
        static const QRegularExpression token(
            R"((^=+\s+.*$)|(#[-\w]+)|(@[-\w:]+|<[-\w:]+>?))");
        for (auto it = token.globalMatch(text); it.hasNext();)
        {
            auto m = it.next();
            setFormat(m.capturedStart(), m.capturedLength(), m.hasCaptured(1) ? f.heading : m.hasCaptured(2) ? f.command : f.key);
        }
        setCurrentBlockState(typstLine(text, std::max(0, previousBlockState()) & 7, [&](int from, int to, int kind)
        {
            setFormat(from, to - from, kind == TypstComment ? f.comment : kind == TypstMath ? f.math : f.key);
        }));
        return;
    }
    if (document()->property("markdown").toBool()) { highlightMarkdown(text); return; }
    int state = std::max(0, previousBlockState());
    int depth = state & 0xFF, mode = (state >> 8) & 0xF, environment = (state >> 12) & 0xFF;
    // A blank line ends inline math (as in TeX) and resets bracket depth, so one stray $ or { only
    // recolours its paragraph, not every later line of a long file.
    if (text.trimmed().isEmpty())
    {
        depth = 0;
        if (mode == InlineMath) mode = Text;
    }
    bool math = mode == InlineMath || mode == DisplayMath || mode == MathEnvironment;
    // Arguments coloured after the scan: headings and keys over plain text, \text{} back to plain in math.
    enum Argument { None, Heading, Key, EnvironmentName, PlainText };
    struct Range { int start, end; Argument kind; };
    QList<Range> ranges;
    Argument pending = None;
    int pendingDepth = 0; // brace depth where the command stood; text inside its [options] keeps it pending
    int argumentStart = -1, argumentDepth = -1;
    Argument argumentKind = None;
    const int n = int(text.size());
    auto isSpecial = [](QChar c) { return c == '\\' || c == '%' || c == '$' || c == '{' || c == '}' || c == '[' || c == ']' || c == '&' || c == '~'; };
    for (int i = 0; i < n;)
    {
        if (mode == Verbatim)
        {
            // Raw until \end{name}; that line continues normally from the \end.
            int close = int(text.indexOf("\\end{" + verbatimEnvironments.value(environment) + "}", i));
            if (close < 0) break;
            mode = Text;
            i = close;
            continue;
        }
        const QChar c = text[i];
        if (c == '%')
        {
            setFormat(i, n - i, f.comment);
            break;
        }
        if (c == '\\' && i + 1 < n && text[i + 1].isLetter())
        {
            int end = i + 1;
            while (end < n && (text[end].isLetter() || text[end] == '@')) ++end;
            const QString name = text.mid(i + 1, end - i - 1);
            if (end < n && text[end] == '*') ++end;
            setFormat(i, end - i, keywordCommands.contains(name) ? f.keyword : math ? f.mathCommand : f.command);
            pendingDepth = depth;
            if (name == "begin" || name == "end") pending = EnvironmentName;
            else if (headingCommands.contains(name) && !math) pending = Heading;
            else if (keyCommands.contains(name)) pending = Key;
            else if (math && textInMath.contains(name)) pending = PlainText;
            else if (name == "verb" && end < n)
            {
                // \verb|…|: the delimiter is the next character.
                int close = int(text.indexOf(text[end], end + 1));
                end = close < 0 ? n : close + 1;
                pending = None;
            }
            else pending = None;
            if (headingCommands.contains(name) && !math && name != "title" && name != "caption")
                setFormat(i, end - i, f.heading); // \section and friends: bold, in the heading colour
            i = end;
            continue;
        }
        if (c == '\\' && i + 1 < n)
        {
            // Control symbols: \\ \[ \] \( \) and escapes such as \{ \$ \%.
            const QChar next = text[i + 1];
            if (!math && (next == '[' || next == '(')) { mode = next == '[' ? DisplayMath : InlineMath; math = true; setFormat(i, 2, f.math); }
            else if (math && (next == ']' || next == ')') && mode != MathEnvironment) { setFormat(i, 2, f.math); mode = Text; math = false; }
            else setFormat(i, 2, next == '\\' ? f.special : math ? f.mathCommand : f.command);
            i += 2;
            pending = None;
            continue;
        }
        if (c == '$')
        {
            bool twice = i + 1 < n && text[i + 1] == '$';
            if (!math) { mode = twice ? DisplayMath : InlineMath; math = true; }
            else if (mode != MathEnvironment) { mode = Text; math = false; }
            setFormat(i, twice ? 2 : 1, f.math);
            i += twice ? 2 : 1;
            pending = None;
            continue;
        }
        if (c == '{' || c == '[')
        {
            setFormat(i, 1, f.braces[depth % 3]);
            ++depth;
            if (c == '{' && pending != None && argumentStart < 0)
            {
                argumentStart = i + 1;
                argumentDepth = depth;
                argumentKind = pending;
                pending = None;
            }
            ++i;
            continue;
        }
        if (c == '}' || c == ']')
        {
            if (c == '}' && argumentStart >= 0 && depth == argumentDepth)
            {
                ranges.append({argumentStart, i, argumentKind});
                if (argumentKind == EnvironmentName)
                {
                    // \begin{equation} starts math, \begin{verbatim} raw text; the matching \end ends them.
                    const QString name = text.mid(argumentStart, i - argumentStart);
                    const bool opening = text.lastIndexOf("\\begin", argumentStart) > text.lastIndexOf("\\end", argumentStart);
                    if (opening && !math && mathEnvironments.contains(name)) { mode = MathEnvironment; environment = int(mathEnvironments.indexOf(name)); math = true; }
                    else if (opening && !math && verbatimEnvironments.contains(name)) { mode = Verbatim; environment = int(verbatimEnvironments.indexOf(name)); }
                    else if (!opening && mode == MathEnvironment && mathEnvironments.value(environment) == name) { mode = Text; math = false; }
                }
                argumentStart = -1;
            }
            depth = std::max(0, depth - 1);
            setFormat(i, 1, f.braces[depth % 3]);
            ++i;
            continue;
        }
        if (c == '&' || c == '~')
        {
            setFormat(i, 1, f.special);
            ++i;
            continue;
        }
        // A run of ordinary characters; at least one, so a lone \ at the end of a line moves on.
        int end = i + 1;
        while (end < n && !isSpecial(text[end])) ++end;
        if (math) setFormat(i, end - i, f.math);
        if (pending != None && depth == pendingDepth && !text.mid(i, end - i).trimmed().isEmpty()) pending = None;
        i = end;
    }
    if (argumentStart >= 0) ranges.append({argumentStart, n, argumentKind}); // continues on the next line
    for (const auto &range : ranges)
        for (int j = range.start; j < range.end; ++j)
        {
            const QTextCharFormat current = format(j);
            if (range.kind == PlainText) { if (current == f.math) setFormat(j, 1, f.plain); }
            else if (range.kind == EnvironmentName && (current == QTextCharFormat() || current == f.math))
                setFormat(j, 1, f.environment); // heading and key arguments stay plain text
        }
    setCurrentBlockState(std::min(depth, 0xFF) | mode << 8 | environment << 12);
}

Editor::Editor(QWidget *parent) : QTextEdit(parent)
{
    setAcceptRichText(false);
    setLineWrapMode(QTextEdit::NoWrap);
    // A preview that finished rendering shows if the pointer still rests on its formula or figure.
    m_previewPopup = new QLabel(this, Qt::ToolTip | Qt::FramelessWindowHint);
    m_previewPopup->setObjectName("preview");
    m_previewPopup->setAttribute(Qt::WA_TranslucentBackground); // nothing behind the round corners
    m_previewPopup->setStyleSheet(themed("QLabel#preview { background:white; border:1px solid #3F4947; border-radius:4px; padding:8px; }"));
    viewport()->setMouseTracking(true);
    connect(this, &Editor::previewReady, this, [this]
    {
        if (m_hoverPoint.isNull() || !isActiveWindow()) return;
        QPixmap pixmap = preview(cursorForPosition(viewport()->mapFromGlobal(m_hoverPoint)).position());
        if (!pixmap.isNull()) showPreview(pixmap, m_hoverPoint);
    });
    setFrameShape(QFrame::NoFrame);
    document()->setDocumentMargin(8);
    const QFont mono = monoFont(10.5);
    setFont(mono);
    setTabStopDistance(QFontMetricsF(mono).horizontalAdvance(' ') * 4);
    new LatexHighlighter(document());
    m_smooth = new SmoothScroll(this);
    m_gutter = new QWidget(this);
    m_gutter->installEventFilter(this);
    auto refreshGutter = [this] { updateGutterGeometry(); m_gutter->update(); };
    connect(document(), &QTextDocument::blockCountChanged, this, refreshGutter);
    connect(verticalScrollBar(), &QScrollBar::valueChanged, m_gutter, qOverload<>(&QWidget::update));
    connect(this, &QTextEdit::textChanged, m_gutter, qOverload<>(&QWidget::update));
    connect(this, &QTextEdit::cursorPositionChanged, this, [this]
    {
        // Moving into folded lines (find, go to line, arrows) opens the folds around them.
        for (QTextBlock block = textCursor().block(); !block.isVisible() && block.isValid(); block = textCursor().block())
        {
            QTextBlock owner = block;
            while (owner.isValid() && !owner.isVisible()) owner = owner.previous();
            if (!owner.isValid() || !toggleFold(owner.blockNumber())) break;
        }
        m_gutter->update();
        if (!m_atAll) m_cursors.clear();
        updateHighlights();
    });
    // Wrapped lines continue under the first non-blank character; applied after the edit settles.
    connect(document(), &QTextDocument::contentsChange, this, [this](int position, int, int added)
    {
        if (m_inUndoRedo || m_inApplyWrapIndent) return;
        int steps = document()->availableUndoSteps();
        if (!document()->isRedoAvailable())
        {
            int cutoff = std::min(steps, m_undoSteps);
            m_formatUndoSteps.removeIf([cutoff](int step) { return step > cutoff; });
        }
        m_undoSteps = steps;
        if (document()->isRedoAvailable()) return;
        int from = m_wrapIndentStale ? 0 : document()->findBlock(position).blockNumber();
        int to = m_wrapIndentStale ? document()->blockCount() - 1 : document()->findBlock(position + added).blockNumber();
        m_wrapIndentStale = false;
        if (to < 0) to = document()->blockCount() - 1;
        if (m_indentFrom < 0) QTimer::singleShot(0, this, &Editor::applyWrapIndent);
        m_indentFrom = m_indentFrom < 0 ? from : std::min(m_indentFrom, from);
        m_indentTo = std::max(m_indentTo, to);
    });
    m_settle.setSingleShot(true);
    connect(&m_settle, &QTimer::timeout, this, [this]
    {
        settle();
        // Suggestions for text that is no longer in front of the cursor.
        if (m_completion->popup()->isVisible() && !textCursor().block().text().left(textCursor().positionInBlock()).endsWith(m_completion->completionPrefix())) m_completion->popup()->hide();
    });
    connect(document(), &QTextDocument::modificationChanged, this, [this](bool on) { if (!on) m_savedText = qHash(toPlainText()); });
    connect(this, &QTextEdit::cursorPositionChanged, this, [this] { m_settle.start(0); });
    connect(this, &QTextEdit::selectionChanged, this, [this] { m_settle.start(0); });
    connect(document(), &QTextDocument::contentsChanged, this, [this] { if (!m_inUndoRedo && !m_inApplyWrapIndent) m_edited = true; m_settle.start(0); });
    m_selectionBar = new QFrame(viewport());
    m_selectionBar->setObjectName("selectionBar");
    auto *barLayout = new QHBoxLayout(m_selectionBar);
    barLayout->setContentsMargins(3, 3, 3, 3);
    barLayout->setSpacing(1);
    // Same templates as the Insert menu, so selected text is wrapped exactly as Ctrl+B and friends do.
    for (const auto &[label, tip, text] : {std::tuple{"B", "Bold · Ctrl+B", "\\textbf{\u2022}"}, {"I", "Italic · Ctrl+I", "\\textit{\u2022}"},
             {"e", "Emphasis · Ctrl+Shift+E", "\\emph{\u2022}"}, {"T", "Typewriter · Ctrl+Shift+T", "\\texttt{\u2022}"},
             {"$", "Inline math · Ctrl+Shift+M", "$\u2022$"}, {"%", "Toggle comment · Ctrl+/", ""}})
    {
        if (QString(label) == "$")
        {
            // Marks for Markdown only.
            for (const auto &[icon, name, mark] : {std::tuple{"strikethrough", "Strikethrough", "~~\u2022~~"}, {"link", "Link", "[\u2022](\u2022)"}, {"", "Heading: # to ###", "#"},
                     {"text_quote", "Quote", ">"}, {"list_bullet", "List", "-"}, {"checkmark_square", "Task list", "- [ ]"}})
            {
                auto *button = new QToolButton;
                button->setProperty("only", "markdown");
                if (*icon) button->setIcon(QIcon(iconPixmap(icon)));
                else button->setText("H");
                button->setToolTip(name);
                button->setAccessibleName(name);
                button->setFocusPolicy(Qt::NoFocus);
                connect(button, &QToolButton::clicked, this, [this, mark = QString::fromUtf8(mark)]
                {
                    m_selectionBar->hide();
                    m_barUsed.start();
                    if (mark.contains(QChar(0x2022))) insertTemplate(mark); else markLines(mark);
                    setFocus();
                });
                barLayout->addWidget(button);
            }
            auto *divider = new QFrame;
            divider->setFixedWidth(1);
            divider->setStyleSheet(themed("background:#3F4947;"));
            barLayout->addWidget(divider);
        }
        auto *button = new QToolButton;
        if (QString(label) == "e") button->setProperty("only", "source"); // Markdown has one slanted style
        button->setText(label);
        button->setToolTip(tip);
        button->setAccessibleName(tip);
        if (QString(label) == "e" || QString(label) == "I")
        {
            QFont italic = button->font();
            italic.setItalic(true);
            button->setFont(italic);
            button->setStyleSheet("QToolButton { font-style:italic; }"); // not its tooltip
        }
        else if (QString(label) == "T")
        {
            QFont fixed = button->font();
            fixed.setFamilies(mono.families());
            fixed.setStyleHint(QFont::Monospace);
            fixed.setFixedPitch(true);
            button->setFont(fixed);
            button->setStyleSheet("QToolButton { font-family:monospace; }");
        }
        else if (QString(label) == "B") button->setStyleSheet("QToolButton { font-weight:bold; }");
        button->setFocusPolicy(Qt::NoFocus); // the selection and focus stay in the editor
        connect(button, &QToolButton::clicked, this, [this, text = QString::fromUtf8(text)]
        {
            m_selectionBar->hide();
            m_barUsed.start();
            if (text.isEmpty()) toggleComment(); else insertTemplate(text);
            setFocus();
        });
        barLayout->addWidget(button);
    }
    auto *ask = new QToolButton;
    ask->setText("Ask");
    ask->setStyleSheet("QToolButton { min-width:40px; max-width:40px; }"); // a word, not a letter
    ask->setToolTip("Ask the coding agent about the selection · Ctrl+L");
    ask->setFocusPolicy(Qt::NoFocus);
    connect(ask, &QToolButton::clicked, this, [this] { m_selectionBar->hide(); emit agentRequested(); });
    barLayout->addWidget(ask);
    m_selectionBar->hide();
    connect(this, &QTextEdit::selectionChanged, this, [this] { if (!textCursor().hasSelection()) m_selectionBar->hide(); });
    connect(verticalScrollBar(), &QScrollBar::valueChanged, m_selectionBar, &QWidget::hide);
    auto *follow = new QTimer(this); // the page beside the source scrolls with it
    follow->setSingleShot(true);
    follow->setInterval(40);
    connect(follow, &QTimer::timeout, this, [this] { if (m_beside) m_reader->showLine(cursorForPosition(QPoint(0, 0)).blockNumber() + 1); });
    connect(verticalScrollBar(), &QScrollBar::valueChanged, follow, [this, follow] { if (m_beside && !follow->isActive()) follow->start(); });
    refreshGutter();
    updateHighlights();
    texTreeLoad(); // starts reading TeX Live's file lists in the background
    m_scanTimer.setSingleShot(true);
    m_scanTimer.setInterval(400);
    connect(&m_scanTimer, &QTimer::timeout, this, &Editor::scan);
    connect(document(), &QTextDocument::contentsChanged, this, [this] { if (document()->blockCount() >= 5000) m_scanTimer.start(); });
    m_completion = new QCompleter(new QStringListModel(this), this);
    m_completion->setWidget(this);
    if (auto *list = qobject_cast<QListView *>(m_completion->popup())) list->setUniformItemSizes(true); // no per-row measuring
    m_completion->popup()->setObjectName("completion");
    m_completion->popup()->setItemDelegate(new QStyledItemDelegate(m_completion)); // the default one ignores the style sheet's row height
    m_completion->setCaseSensitivity(Qt::CaseSensitive);
    m_completion->setModelSorting(QCompleter::UnsortedModel);
    m_completion->setCompletionMode(QCompleter::PopupCompletion);
    m_completion->setMaxVisibleItems(12);
    connect(m_completion, qOverload<const QString &>(&QCompleter::activated), this, &Editor::complete);
}

void Editor::complete(const QString &text)
{
    auto cursor = textCursor();
    const QString prefix = m_completion->completionPrefix();
    m_completion->popup()->hide();
    if (cursor.hasSelection() || !cursor.block().text().left(cursor.positionInBlock()).endsWith(prefix)) return; // the text changed under the list
    cursor.beginEditBlock(); // one undo gives back what was typed
    auto step = qScopeGuard([this, cursor, top = verticalScrollBar()->value()]() mutable { cursor.endEditBlock(); keepView(top); });
    cursor.setPosition(cursor.position() - int(prefix.size()), QTextCursor::KeepAnchor); // not by characters: an emoji is one of two units
    cursor.removeSelectedText();
    if (markdown()) { completeMarkdown(cursor, text); return; }
    if (m_context != Context::Command)
    {
        // Within a name the rest of it is replaced too.
        static const QRegularExpression rest(R"(^[^\s{}\[\],\\%&$~]+(?=[},]))");
        cursor.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, int(rest.match(cursor.block().text().mid(cursor.positionInBlock())).capturedLength()));
        cursor.removeSelectedText();
    }
    bool closed = document()->characterAt(cursor.position()) == '}';
    if (m_context == Context::Command)
    {
        setTextCursor(cursor);
        if (document()->characterAt(cursor.position()) == '{' && text.contains("{\u2022}")) // it has its argument
        {
            cursor.insertText(text.left(text.indexOf('{')));
            cursor.movePosition(QTextCursor::Right);
            setTextCursor(cursor);
            return;
        }
        insertTemplate(text);
        if (!text.contains(placeholderMark)) return;
        // \begin{, \ref{, \cite{, \input{ …: straight on to what goes inside.
        QTimer::singleShot(0, this, [this, text, at = textCursor().position()]
        {
            if (textCursor().position() == at) updateCompletion(text.startsWith("\\begin{"));
        });
        return;
    }
    if (m_context == Context::Environment)
    {
        if (closed) cursor.deleteChar();
        setTextCursor(cursor);
        int arguments = text.indexOf(QRegularExpression(R"([{\[<])"));
        QString name = arguments < 0 ? text : text.left(arguments);
        const QString source = maskedSource(toPlainText());
        if (closed && source.count("\\end{" + name + "}") > source.count("\\begin{" + name + "}")) // the name of an environment that is there
        {
            cursor.insertText(name + "}");
            setTextCursor(cursor);
            return;
        }
        insertTemplate(name + "}" + (arguments < 0 ? QString() : text.mid(arguments)) + "\n" + environmentSkeleton(name) + "\n\\end{" + name + "}");
        if (!name.startsWith("figure")) endSnippetInside();
        // The figure's file.
        QTimer::singleShot(0, this, [this, at = textCursor().position()] { if (textCursor().position() == at) updateCompletion(false); });
        return;
    }
    cursor.insertText(text);
    if (closed) cursor.movePosition(QTextCursor::Right);
    setTextCursor(cursor);
}

void Editor::insertTemplate(QString text)
{
    m_completion->popup()->hide();
    if (markdown())
    {
        // Formulas are LaTeX here too; only the commands for text have marks of their own.
        static const QHash<QString, QString> templates{
            {"\\textbf{•}", "**•**"}, {"\\textit{•}", "*•*"}, {"\\emph{•}", "*•*"}, {"\\underline{•}", "<u>•</u>"}, {"\\texttt{•}", "`•`"},
            {"\\\\\n", "\\\n"}, {"\\[\n    •\n\\]", "$$\n•\n$$"}, {"\\begin{equation}\n    •\n\\end{equation}", "$$\n•\n$$"},
            {"\\begin{figure}[ht]\n" + figure("•") + "\n\\end{figure}", "![•](•)"}, {"\\item ", "- "}};
        text = templates.value(text, text);
        if (text.startsWith("\\text") || text.startsWith("\\begin")) { emit notice("That command is for LaTeX files"); return; }
    }
    if (typst())
    {
        static const QHash<QString, QString> templates{
            {"\\textbf{•}", "*•*"}, {"\\textit{•}", "_•_"}, {"\\emph{•}", "_•_"},
            {"\\underline{•}", "#underline[•]"}, {"\\texttt{•}", "`•`"}, {"\\textsc{•}", "#smallcaps[•]"},
            {"\\\\\n", "\\ \n"}, {"\\[\n    •\n\\]", "$ • $"}, {"\\begin{equation}\n    •\n\\end{equation}", "$ • $"},
            {"\\begin{figure}[ht]\n" + figure("•") + "\n\\end{figure}", "#figure(\n  image(\"•\", width: 80%),\n  caption: [•],\n)"},
            {"_{•}", "_(•)"}, {"^{•}", "^(•)"}, {"\\frac{•}{•}", "frac(•, •)"},
            {"\\dfrac{•}{•}", "frac(•, •)"}, {"\\sqrt{•}", "sqrt(•)"}, {"\\item ", "- "}};
        text = templates.value(text, text);
        if (text.startsWith('\\') && text != "\\ \n") { emit notice("That command is for LaTeX files"); return; }
    }
    auto cursor = textCursor();
    QString selected = cursor.selectedText().replace(QChar::ParagraphSeparator, '\n');
    QString line = document()->findBlock(cursor.selectionStart()).text();
    static const QRegularExpression firstText(R"(\S|$)");
    text.replace('\n', '\n' + line.left(line.indexOf(firstText)));
    bool filled = false;
    QString plain;
    QList<int> offsets;
    for (QChar c : text)
    {
        if (c == placeholderMark)
        {
            if (!selected.isEmpty() && !filled)
            {
                plain += selected;
                filled = true;
            }
            else offsets << plain.size();
        }
        else plain += c;
    }
    // Inside another snippet, Tab goes on to that one's next mark afterwards.
    const bool nested = m_placeholder >= 0 && m_placeholder + 1 < m_placeholders.size()
        && cursor.selectionStart() >= (m_placeholder > 0 ? m_placeholders[m_placeholder - 1].position() : m_placeholders[0].block().position()) && cursor.selectionEnd() <= m_placeholders[m_placeholder + 1].position();
    const int top = verticalScrollBar()->value();
    auto step = qScopeGuard([this, top] { keepView(top); });
    cursor.beginEditBlock(); // not one undo step with the words typed before it
    cursor.insertText(plain);
    cursor.endEditBlock();
    int start = cursor.position() - plain.size();
    setTextCursor(cursor);
    if (!nested)
    {
        m_placeholders.clear();
        m_placeholder = -1;
    }
    if (offsets.isEmpty()) return;
    offsets << plain.size();
    int at = m_placeholder + 1;
    for (int offset : offsets)
    {
        QTextCursor position(document());
        position.setPosition(start + offset);
        m_placeholders.insert(at++, position);
    }
    jumpPlaceholder(1, true);
}

bool Editor::jumpPlaceholder(int step, bool inside)
{
    // Back in an earlier mark, by an arrow key or the mouse: go on from there.
    // The mark that holds a nested snippet ends behind that snippet's own marks, so it does not count.
    while (!inside && m_placeholder > 0 && m_placeholder < m_placeholders.size() && textCursor().position() <= m_placeholders[m_placeholder - 1].position()
        && m_placeholders[m_placeholder - 1].position() < m_placeholders[m_placeholder].position()) --m_placeholder;
    int next = m_placeholder + step;
    if (m_placeholders.isEmpty() || next < 0 || next >= m_placeholders.size()) return false;
    // A mark the text has reached already, as after typing the closing bracket, is passed.
    while (!inside && next > 0 && next < m_placeholders.size() - 1 && m_placeholders[next].position() == textCursor().position()) next += step;
    // Once the cursor has left the snippet, Tab does not fly back to it.
    const auto before = [](const QTextCursor &a, const QTextCursor &b) { return a.position() < b.position(); };
    const int at = textCursor().position(), from = std::min_element(m_placeholders.begin(), m_placeholders.end(), before)->block().position();
    if (!inside && (at < from || at > m_placeholders.last().position() || m_placeholders[next].position() == at)) // or was undone
    {
        m_placeholders.clear();
        m_placeholder = -1;
        return false;
    }
    m_placeholder = next;
    setTextCursor(m_placeholders[next]);
    // The last mark is the end of the snippet; reaching it ends placeholder navigation.
    if (next == m_placeholders.size() - 1) { m_placeholders.clear(); m_placeholder = -1; }
    return true;
}

void Editor::insertEnvironment()
{
    auto cursor = textCursor();
    // shortcut: a selection is not wrapped in the environment, upgrade if wrapping is requested.
    cursor.clearSelection();
    setTextCursor(cursor);
    insertTemplate("\\begin{•}");
    updateCompletion(true);
}

QString Editor::closingFor(const QString &textBefore)
{
    static const QRegularExpression token(R"(%[^\n]*|\\begin\s*\{([^{}]*)\}|\\end\s*\{([^{}]*)\}|\\.|[{}])");
    QStringList open;
    for (auto it = token.globalMatch(textBefore); it.hasNext();)
    {
        auto match = it.next();
        if (match.hasCaptured(1)) open << "\\end{" + match.captured(1) + "}";
        else if (match.hasCaptured(2))
        {
            int index = open.lastIndexOf("\\end{" + match.captured(2) + "}");
            if (index >= 0) open.resize(index);
        }
        else if (match.captured() == "{") open << "}";
        else if (match.captured() == "}" && !open.isEmpty() && open.last() == "}") open.removeLast();
    }
    return open.isEmpty() ? QString() : open.last();
}

void Editor::closeEnvironment()
{
    const QString text = toPlainText();
    auto cursor = textCursor();
    if (!latex()) { emit notice("That command is for LaTeX files"); return; }
    const QString closing = closingFor(text.left(cursor.position()));
    if (closing.isEmpty()) return;
    // Already closed further on: step past that instead of closing it twice.
    if (closing != "}")
    {
        const QRegularExpression token(R"(%[^\n]*|\\(begin|end)\s*\{)" + QRegularExpression::escape(closing.mid(5, closing.size() - 6)) + "\\}");
        int depth = 1;
        for (auto it = token.globalMatch(text, cursor.position()); it.hasNext();)
        {
            const auto match = it.next();
            if (!match.hasCaptured(1)) continue; // a comment
            depth += match.captured(1) == "begin" ? 1 : -1;
            if (depth) continue;
            cursor.setPosition(match.capturedEnd());
            setTextCursor(cursor);
            return;
        }
    }
    cursor.beginEditBlock(); // not one undo step with the words typed before it
    cursor.insertText(closing);
    cursor.endEditBlock();
}

// The commands, environments, labels and packages a source defines or loads.
SourceWords Editor::wordsOf(QString text)
{
    static const QRegularExpression definition(
        R"(\\(?:(?:re)?newcommand|providecommand|DeclareMathOperator)\*?\s*\{?\s*(\\[A-Za-z@]+)\s*\}?\s*(?:\[(\d)\])?)"
        R"(|\\def\s*(\\[A-Za-z@]+)|\\newenvironment\*?\s*\{([A-Za-z*]+)\}\s*(?:\[(\d)\])?|\\label\{([^{}]+)\})"
        R"(|\\(?:usepackage|RequirePackage|documentclass)(?:\[[^\]]*\])?\{([^{}]+)\})"
        R"(|\\(?:newtheorem|declaretheorem)\*?\s*(?:\[[^\]]*\])?\s*\{([A-Za-z*]+)\})"
        R"(|\\(?:New|Renew|Provide|Declare)DocumentCommand\s*\{?\s*(\\[A-Za-z@]+)\s*\}?\s*\{([^{}]*)\})");
    static const QRegularExpression comment(R"((?<!\\)(?:\\\\)*\K%.*$)", QRegularExpression::MultilineOption);
    SourceWords words;
    text.remove(comment);
    for (auto it = definition.globalMatch(text); it.hasNext();)
    {
        auto match = it.next();
        if (match.hasCaptured(1)) words.macros << match.captured(1) + QString("{•}").repeated(match.captured(2).toInt());
        else if (match.hasCaptured(3)) words.macros << match.captured(3);
        else if (match.hasCaptured(4)) words.environments << match.captured(4) + QString("{•}").repeated(match.captured(5).toInt());
        else if (match.hasCaptured(6)) words.labels << match.captured(6);
        else if (match.hasCaptured(8)) words.environments << match.captured(8);
        else if (match.hasCaptured(9)) words.macros << match.captured(9) + QString("{•}").repeated(int(match.captured(10).count('m')));
        else for (const auto &name : match.captured(7).split(',', Qt::SkipEmptyParts)) words.packages << name.trimmed();
    }
    return words;
}

// shortcut: rescans the whole document after each edit when completion needs it, upgrade to incremental scanning for huge files.
void Editor::scan()
{
    if (m_scanRevision == document()->revision()) return;
    m_scanRevision = document()->revision();
    m_words = wordsOf(toPlainText());
}

void Editor::updateCompletion(bool request)
{
    auto cursor = textCursor();
    QString before = cursor.block().text().left(cursor.positionInBlock());
    if (!request && !markdown() && rawAt(cursor.position())) { m_completion->popup()->hide(); return; }
    static const QRegularExpression environment(R"(\\begin\{([A-Za-z*]*)$)");
    static const QRegularExpression reference(R"(\\[A-Za-z]*ref\*?\{(?:[^{}]*,)?\s*([^{},]*)$)");
    static const QRegularExpression citation(R"(\\[A-Za-z]*cite[A-Za-z]*\*?(?:\[[^\]]*\])*\{(?:[^{}]*,)?\s*([^{},\s]*)$)");
    static const QRegularExpression file(R"(\\(includegraphics|input|include|subfile|addbibresource|bibliography)\*?(?:\[[^\]]*\])?\{(?:[^{}]*,)?\s*([^{},]*)$)");
    static const QRegularExpression package(R"(\\(?:usepackage|RequirePackage)(?:\[[^\]]*\])?\{(?:[^{}]*,)?\s*([^{},\s]*)$)");
    static const QRegularExpression documentClass(R"(\\documentclass(?:\[[^\]]*\])?\{([^{},\s]*)$)");
    static const QRegularExpression command(R"(\\[A-Za-z@]*$)");
    // Open tabs form the project: their macros, environments, labels and .bib folders are offered.
    auto editors = markdown() ? QList<Editor *>() : window()->findChildren<Editor *>();
    if (!editors.contains(this)) editors << this;
    // Tabs of another project would offer labels and keys this one does not have.
    if (const QString own = property("path").toString(); !own.isEmpty() && !markdown())
    {
        const QString root = BuildRunner::rootFile(own);
        editors.removeIf([&](Editor *editor)
        {
            const QString path = editor->property("path").toString();
            return editor != this && !path.isEmpty() && BuildRunner::rootFile(path) != root;
        });
    }
    auto roots = [&editors]
    {
        QStringList all;
        for (auto *editor : editors)
            if (!editor->property("path").toString().isEmpty()) all << BuildRunner::rootFile(editor->property("path").toString());
        all.removeDuplicates();
        return all;
    };
    // The files of the project that are not open, looked at again every few seconds.
    auto closed = [&]() -> const SourceWords &
    {
        static QString read;
        static QElapsedTimer age;
        static SourceWords words;
        const QString key = roots().join('\n');
        if (read == key && age.isValid() && age.elapsed() < 3000) return words;
        words = {};
        for (const auto &root : roots())
            for (const auto &source : projectRefs(root, editors).sources)
            {
                if (std::any_of(editors.begin(), editors.end(), [&](Editor *editor) { return editor->property("path").toString() == source.path; })) continue;
                const auto more = wordsOf(source.text);
                words.macros += more.macros;
                words.environments += more.environments;
                words.packages += more.packages;
            }
        read = key;
        age.start();
        return words;
    };
    auto collect = [&](QStringList SourceWords::*list)
    {
        QStringList all = closed().*list;
        for (auto *editor : editors)
        {
            // Small documents are rescanned at once; large ones when typing pauses (m_scanTimer).
            if (editor->m_scanRevision < 0 || editor->document()->blockCount() < 5000) editor->scan();
            all += editor->m_words.*list;
        }
        return all;
    };
    QStringList words;
    QRegularExpressionMatch match;
    // Words of the packages and classes the open documents load: curated, else read from the .sty.
    auto packageWords = [&](QStringList PackageWords::*list)
    {
        QStringList all;
        for (const auto &name : collect(&SourceWords::packages))
            all += curatedPackages().contains(name) ? curatedPackages().value(name).*list : scannedPackage(name).*list;
        return all;
    };
    QString prefix;
    if (markdown())
    {
        words = markdownWords(before, prefix);
        if (words.isEmpty()) { m_completion->popup()->hide(); return; }
    }
    else if (typst())
    {
        static const QRegularExpression code(R"(#[-\w]*$)");
        match = code.match(before);
        if (!match.hasMatch() && !(request && before.isEmpty())) { m_completion->popup()->hide(); return; }
        m_context = Context::Command;
        words = {"#let • = •", "#set text(lang: \"•\")", "#set page(•)", "#show •: •", "#import \"•\": *",
                 "#include \"•\"", "#image(\"•\")", "#figure(•, caption: [•])", "#table(columns: •, •)",
                 "#heading[•]", "#link(\"•\")[•]", "#bibliography(\"•\")", "#align(center)[•]", "#pagebreak()"};
    }
    else if ((match = environment.match(before)).hasMatch())
    {
        m_context = Context::Environment;
        words = builtinEnvironments + collect(&SourceWords::environments) + packageWords(&PackageWords::environments);
    }
    else if ((match = reference.match(before)).hasMatch())
    {
        m_context = Context::Reference;
        words = collect(&SourceWords::labels);
        for (const auto &root : roots()) words += projectRefs(root, editors).labels;
    }
    else if ((match = citation.match(before)).hasMatch())
    {
        m_context = Context::Citation;
        // The bibliographies the project names, plus any .bib next to an open source.
        QStringList files;
        for (const auto &root : roots()) files += projectRefs(root, editors).bibFiles;
        for (auto *editor : editors)
            if (!editor->property("path").toString().isEmpty())
                for (const auto &info : QFileInfo(editor->property("path").toString()).absoluteDir().entryInfoList({"*.bib"}, QDir::Files))
                    files << QDir::cleanPath(info.absoluteFilePath());
        files.removeDuplicates();
        for (const auto &entry : bibEntries(files, editors)) words << entry.key;
        QStringList texts;
        for (const auto &root : roots())
            for (const auto &source : projectRefs(root, editors).sources) texts << source.text;
        if (property("path").toString().isEmpty()) texts << toPlainText();
        static const QRegularExpression item(R"(\\bibitem\s*(?:\[[^\]]*\])?\{([^{},]+)\})");
        for (const auto &text : texts)
            for (auto it = item.globalMatch(maskedSource(text)); it.hasNext();) words << it.next().captured(1).trimmed();
    }
    else if ((match = file.match(before)).hasMatch())
    {
        m_context = Context::Name;
        words = projectFiles(match.captured(1));
    }
    else if ((match = package.match(before)).hasMatch())
    {
        m_context = Context::Name;
        words = texTree().styles;
    }
    else if ((match = documentClass.match(before)).hasMatch())
    {
        m_context = Context::Name;
        words = texTree().classes;
    }
    else if ((match = command.match(before)).hasMatch() && (request || match.capturedLength() >= 3))
    {
        m_context = Context::Command;
        // amsmath says \\text without its argument; the built-in list knows better.
        static const QSet<QString> known = []
        {
            QSet<QString> names;
            for (const auto &word : builtinCommands) if (word.contains("{•}")) names << word.left(word.indexOf('{'));
            return names;
        }();
        words = packageWords(&PackageWords::commands);
        words.removeIf([](const QString &word) { return known.contains(word); });
        words += builtinCommands + collect(&SourceWords::macros);
    }
    else
    {
        m_completion->popup()->hide();
        return;
    }
    // By name: \\tabular before \\tabular* and \\tabularx, whatever marks and arguments follow.
    const auto name = [](const QString &word)
    {
        QString key = word;
        for (QChar &c : key) c = c == '{' ? QChar(1) : c == '*' ? QChar(2) : QString("[(<").contains(c) ? QChar(3) : c; // \\sqrt{} before \\sqrt[]{}
        return key;
    };
    if (!markdown()) std::sort(words.begin(), words.end(), [&name](const QString &a, const QString &b) { return name(a) < name(b); });
    if (m_context == Context::Reference && match.captured().contains("eqref")) // equations first
        std::stable_partition(words.begin(), words.end(), [](const QString &label) { return label.startsWith("eq"); });
    words.removeDuplicates();
    auto *model = static_cast<QStringListModel *>(m_completion->model());
    if (model->stringList() != words) model->setStringList(words);
    m_completion->setCaseSensitivity(markdown() ? Qt::CaseInsensitive : Qt::CaseSensitive);
    m_completion->setFilterMode(markdown() && m_context == Context::Note ? Qt::MatchContains : Qt::MatchStartsWith); // a note by any of its words
    m_completion->setCompletionPrefix(markdown() ? prefix : match.captured(match.lastCapturedIndex()));
    if (!m_completion->completionCount())
    {
        m_completion->popup()->hide();
        return;
    }
    auto *popup = m_completion->popup();
    QRect rect = cursorRect();
    // Width from the first rows only: measuring all ~6,000 package names took ~50 ms.
    int width = 0;
    QFontMetrics metrics(popup->font());
    auto *matches = m_completion->completionModel();
    for (int row = 0; row < std::min(matches->rowCount(), 200); ++row)
        width = std::max(width, metrics.horizontalAdvance(matches->index(row, 0).data().toString()));
    rect.setWidth(width + width / 8 + popup->verticalScrollBar()->sizeHint().width() + 46);
    m_completion->complete(rect);
    popup->resize(popup->width(), popup->height() + 8); // the style sheet's padding, which QCompleter leaves out
    // Behind a bare ``` nothing is chosen yet, so that Enter starts the code.
    popup->setCurrentIndex(m_context == Context::Language && prefix.isEmpty() ? QModelIndex() : m_completion->completionModel()->index(0, 0));
}

void Editor::keyPressEvent(QKeyEvent *event)
{
    if (reading() || (m_reader && m_reader->hasFocus())) { event->ignore(); return; } // what the page does not use is not for the source
    if (event->key() == Qt::Key_Tab && event->modifiers() == Qt::ShiftModifier)
    {
        // Some input methods and virtual keyboards send Shift+Tab as it is, and it would type a tab.
        QKeyEvent back(QEvent::KeyPress, Qt::Key_Backtab, Qt::ShiftModifier);
        return keyPressEvent(&back);
    }
    m_previewPopup->hide();
    m_selectionBar->hide();
    if (keyAtAll(event)) return;
    dropCursors();
    settle();
    if (event->key() != Qt::Key_Control && event->key() != Qt::Key_Shift) m_smooth->stop();
    if (!m_changed.isNull()) { m_changed = QTextCursor(); updateHighlights(); }
    const bool enter = event->key() == Qt::Key_Enter || event->key() == Qt::Key_Return;
    // A command typed to its end has nothing to complete: Enter and Tab mean themselves.
    if (m_completion->popup()->isVisible() && (enter || event->key() == Qt::Key_Tab) && (m_context == Context::Command || (markdown() && m_context != Context::Slash && m_context != Context::Alert))
        && m_completion->popup()->currentIndex().data().toString() == m_completion->completionPrefix())
        m_completion->popup()->hide();
    // Shift+Enter, Shift+Tab, undo and redo are for the text, not for the suggestions.
    if ((enter && event->modifiers() == Qt::ShiftModifier) || event->key() == Qt::Key_Backtab || event->matches(QKeySequence::Undo) || event->matches(QKeySequence::Redo))
        m_completion->popup()->hide();
    if (m_completion->popup()->isVisible() &&
        (event->key() == Qt::Key_Enter || event->key() == Qt::Key_Return || event->key() == Qt::Key_Escape || event->key() == Qt::Key_Tab))
    {
        event->ignore();
        return;
    }
    bool control = event->modifiers() == Qt::ControlModifier;
    if (event->matches(QKeySequence::Undo)) { undoText(); return; }
    if (event->matches(QKeySequence::Redo) || (control && event->key() == Qt::Key_Y)) { redoText(); return; }
    if (event->key() == Qt::Key_Escape) clearPlaceholders();
    auto selection = textCursor();
    const bool lines = selection.hasSelection() && document()->findBlock(selection.selectionStart()) != document()->findBlock(selection.selectionEnd());
    const bool tab = event->key() == Qt::Key_Tab && !event->modifiers();
    // In a snippet Tab and Shift+Tab go between its marks, in a table between the cells, and in a list they
    // move the item one level. What cannot move stays; elsewhere they indent.
    if (lines && (tab || event->key() == Qt::Key_Backtab))
    {
        if (!shiftItems(!tab) && (tab ? !nestItem() : !unnestItem())) shiftLines(!tab);
        return;
    }
    if (event->key() == Qt::Key_Backtab)
    {
        const bool first = m_placeholder == 0 && m_placeholders.first().block() == selection.block();
        if (jumpPlaceholder(-1) || editTable(TableStep::PreviousCell) || shiftItems(true) || jumpCell(-1) || unnestItem() || first || inItem()) return;
        shiftLines(true);
        return;
    }
    if (tab)
    {
        if (jumpPlaceholder(1)) { dropSecondEnd(); return; }
        if (editTable(TableStep::NextCell) || shiftItems(false) || jumpCell(1) || nestItem() || inItem()) return;
        static const QRegularExpression typstItem(R"(^\s*[-+]\s)"), markdownItem(R"(^\s*(?:[-+*]|\d+[.)])\s)");
        if (!latex() && (markdown() ? markdownItem : typstItem).match(selection.block().text()).hasMatch()) { shiftLines(false); return; }
        // Up to the next multiple of four columns, as in VS Code.
        int column = selection.selectionStart() - document()->findBlock(selection.selectionStart()).position();
        selection.beginEditBlock();
        selection.insertText(QString(4 - column % 4, ' '));
        selection.endEditBlock();
        return;
    }
    static const QString opening = "{[(", closing = "}])";
    auto cursor = textCursor();
    QChar next = document()->characterAt(cursor.position()), previous = document()->characterAt(cursor.position() - 1);
    QString typed = event->text();
    const bool raw = rawAt(cursor.selectionStart());
    if (typed.size() == 1 && !raw && !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier)))
    {
        if (surround(typed[0])) return;
        if (typed == "$" && !markdown() && typeDollar()) return;
        if (typed == "\"" && cursor.hasSelection() && latex()) { insertTemplate("``\u2022''"); return; }
        if (typeDelimiter(typed[0])) return;
        // A half-open interval: [0,1) takes the place of the ] written ahead.
        if (mixedInterval(typed[0], next))
        {
            cursor.beginEditBlock();
            cursor.deleteChar();
            cursor.insertText(typed);
            cursor.endEditBlock();
            m_completion->popup()->hide();
            return;
        }
        int open = opening.indexOf(typed[0]);
        int close = closing.indexOf(typed[0]);
        if (close >= 0 && next == typed[0] && !cursor.hasSelection() && !escaped(document(), cursor.position())
            && bracketsBalanced(cursor.block().text(), opening[close]))
        {
            moveCursor(QTextCursor::NextCharacter);
            m_completion->popup()->hide(); // its prefix ends before the bracket
            dropSecondCloser();
            if (typed == "}") dropSecondEnd();
            return;
        }
        // Brackets auto-close unless escaped (\{) or typed directly before a word.
        if (open >= 0 && !escaped(document(), cursor.position()) && (cursor.hasSelection() || !next.isLetterOrNumber()))
        {
            QString selected = cursor.selectedText().replace(QChar::ParagraphSeparator, '\n');
            cursor.insertText(typed + selected + closing[open]);
            if (selected.isEmpty()) cursor.movePosition(QTextCursor::PreviousCharacter);
            setTextCursor(cursor);
            updateCompletion(false);
            return;
        }
    }
    if (event->key() == Qt::Key_Backspace && !event->modifiers() && !raw && !markdown() && !cursor.hasSelection() && previous == '$' && next == '$'
        && mathAtCursor() && !escaped(document(), cursor.position() - 1))
    {
        cursor.beginEditBlock();
        cursor.deletePreviousChar();
        cursor.deleteChar();
        cursor.endEditBlock();
        return;
    }
    if (event->key() == Qt::Key_Backspace && !event->modifiers() && (dropEmptyMark() || dropEmptyItem() || dropEmptyPair())) { m_completion->popup()->hide(); return; }
    if (event->key() == Qt::Key_Backspace && !event->modifiers() && !raw && !cursor.hasSelection()
        && opening.indexOf(previous) >= 0 && closing.indexOf(next) == opening.indexOf(previous) && !escaped(document(), cursor.position() - 1))
    {
        cursor.beginEditBlock();
        cursor.deletePreviousChar();
        cursor.deleteChar();
        cursor.endEditBlock();
        updateCompletion(false);
        return;
    }
    // Enter: the next item of a list. Shift+Enter: a new line in the item, the next row of a table.
    const bool plainEnter = enter && !(event->modifiers() & ~Qt::KeypadModifier), shiftEnter = enter && (event->modifiers() & ~Qt::KeypadModifier) == Qt::ShiftModifier;
    if (plainEnter && (editTable(TableStep::Down) || enterMarkdown() || enterBlock() || breakAfterRow() || nextItem() || nextTypstItem())) { m_completion->popup()->hide(); return; }
    if (shiftEnter && (editTable(TableStep::AddRow) || nextRow() || enterBlock())) return;
    if (static const QRegularExpression label(R"(^\s*\\item\s*\[[^\]]*$)"); shiftEnter && !cursor.hasSelection() && latex())
    {
        // In the label of an item the line breaks behind the label, not inside its brackets.
        const int close = int(cursor.block().text().indexOf(']', cursor.positionInBlock()));
        if (close >= 0 && label.match(cursor.block().text().left(cursor.positionInBlock())).hasMatch())
        {
            cursor.setPosition(cursor.block().position() + close + 1);
            setTextCursor(cursor);
        }
    }
    if (plainEnter || shiftEnter)
    {
        QTextBlock startBlock = document()->findBlock(cursor.selectionStart());
        int posInBlock = cursor.selectionStart() - startBlock.position();
        if (isFolded(startBlock.blockNumber()) && (posInBlock > 0 || cursor.hasSelection()))
            toggleFold(startBlock.blockNumber());
        static const QRegularExpression indentation(R"(^\s*)");
        QString indent = indentation.match(startBlock.text()).captured();
        indent.truncate(posInBlock);
        static const QRegularExpression opens(R"(\\begin\s*\{(?!document)[^{}]+\}[^\\]*$)"), typstItem(R"(^\s*(?:[-+]|\d+\.)\s+)"), markdownItem(R"(^\s*(?:[-+*]|\d+[.)])\s+)");
        if (!latex()) { if (const auto item = (markdown() ? markdownItem : typstItem).match(startBlock.text()); item.hasMatch() && shiftEnter && posInBlock >= item.capturedLength()) indent = QString(item.capturedLength(), ' '); }
        else if (!raw && opens.match(codeOf(startBlock.text().left(posInBlock))).hasMatch()) indent += indentUnit(startBlock);
        cursor.insertText("\n" + indent);
        setTextCursor(cursor);
        m_completion->popup()->hide();
        return;
    }
    bool request = event->key() == Qt::Key_Space && control;
    if (moveAtEdges(event)) return;
    if (!request && !raw && typed.size() == 1 && QString(")]}|.>/").contains(typed) && !cursor.hasSelection())
    {
        // With the closing half ahead that it replaces, if any, in one undo step.
        asOneEdit([&](QTextCursor &edit) { edit.insertText(typed); setTextCursor(edit); dropSecondCloser(); });
    }
    else if (!request) QTextEdit::keyPressEvent(event);
    // All the way up or left, not only until the cursor shows.
    if (cursorRect().top() + verticalScrollBar()->value() <= document()->documentMargin() + 1) verticalScrollBar()->setValue(0);
    if (textCursor().atBlockStart()) horizontalScrollBar()->setValue(0);
    // Suggestions follow typing only, not Shift or the arrows beside a finished command.
    if (request || (typed.size() == 1 && typed[0].isPrint() && !typed[0].isSpace()) || (event->key() == Qt::Key_Backspace && m_completion->popup()->isVisible())) updateCompletion(request);
    else if (event->key() != Qt::Key_Shift && event->key() != Qt::Key_Control && event->key() != Qt::Key_Alt && event->key() != Qt::Key_AltGr)
        m_completion->popup()->hide();
}

// Home, End, and the keys that would go into folded lines or change them unseen.
bool Editor::moveAtEdges(QKeyEvent *event)
{
    auto cursor = textCursor();
    const auto block = cursor.block();
    const int key = event->key(), column = cursor.positionInBlock();
    const auto modifiers = event->modifiers() & ~Qt::KeypadModifier;
    const bool shift = modifiers == Qt::ShiftModifier, plain = !modifiers || shift;
    const auto mode = shift ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor;
    const auto go = [&](int position) { cursor.setPosition(position, mode); setTextCursor(cursor); m_completion->popup()->hide(); return true; };
    if (key == Qt::Key_Home && plain)
    {
        // The start of the line on the screen, then the text of the line, then its very start.
        auto start = cursor;
        start.movePosition(QTextCursor::StartOfLine);
        int text = 0;
        while (text < block.text().size() && block.text()[text].isSpace()) ++text;
        if (start.positionInBlock() > text && start.position() != cursor.position()) return go(start.position());
        go(block.position() + (column == text ? 0 : text));
        if (textCursor().atBlockStart()) horizontalScrollBar()->setValue(0);
        return true;
    }
    if (key == Qt::Key_End && plain)
    {
        auto end = cursor;
        end.movePosition(QTextCursor::EndOfLine);
        return end.position() == cursor.position() && !cursor.atBlockEnd() && go(block.position() + block.length() - 1);
    }
    const bool atFold = cursor.atBlockEnd() && isFolded(block.blockNumber()), afterFold = cursor.atBlockStart() && block.previous().isValid() && !block.previous().isVisible();
    if (cursor.hasSelection() && !shift) return false;
    if (key == Qt::Key_Right && plain && atFold)
    {
        auto next = block.next();
        while (next.isValid() && !next.isVisible()) next = next.next();
        return !next.isValid() || go(next.position());
    }
    auto owner = block.previous();
    while (owner.isValid() && !owner.isVisible()) owner = owner.previous();
    if (key == Qt::Key_Left && plain && afterFold) return go(owner.position() + owner.length() - 1);
    if (!cursor.hasSelection() && ((key == Qt::Key_Delete && atFold) || (key == Qt::Key_Backspace && afterFold))) toggleFold(atFold ? block.blockNumber() : owner.blockNumber());
    return false;
}

// Vietnamese and other input methods write without key presses.
void Editor::inputMethodEvent(QInputMethodEvent *event)
{
    if (reading() || (m_reader && m_reader->hasFocus())) { event->ignore(); return; }
    const bool writes = !event->commitString().isEmpty() || !event->preeditString().isEmpty();
    if (writes)
    {
        settle();
        m_smooth->stop();
        m_selectionBar->hide();
        if (!m_changed.isNull()) { m_changed = QTextCursor(); updateHighlights(); }
    }
    if (!m_cursors.isEmpty() && (writes || event->replacementLength()))
    {
        composeAll(event);
        m_completion->popup()->hide();
        return;
    }
    QTextEdit::inputMethodEvent(event);
    if (!writes) return;
    // Letters written one by one get suggestions as typed ones do; a composed word closes them.
    if (event->preeditString().isEmpty() && !std::exchange(m_composing, false)) updateCompletion(false);
    else m_completion->popup()->hide();
    if (!event->preeditString().isEmpty()) m_composing = true;
}

// What a new layout must not move: the cursor when it can be seen, else the first line on the screen.
Editor::View Editor::view(int height) const
{
    if (height < 0) height = viewport()->height();
    const QRect cursor = cursorRect();
    if (cursor.bottom() > 0 && cursor.top() < height) return {textCursor(), cursor.top(), true};
    const auto top = cursorForPosition(QPoint(0, 0));
    return {top, cursorRect(top).top(), false};
}

void Editor::putView(const View &view)
{
    auto *bar = verticalScrollBar();
    const int y = cursorRect(view.mark).top(); // also lays the text out that far
    if (y != view.y) bar->setValue(bar->value() + y - view.y);
    if (view.seen) ensureCursorVisible();
}

void Editor::keepPlace(const std::function<void()> &change)
{
    const View place = view();
    change();
    putView(place);
}

int Editor::gutterWidth() const
{
    int digits = std::max(3, int(QString::number(document()->blockCount()).size()));
    return fontMetrics().horizontalAdvance(QString(digits, '9')) + 34; // fold column, the numbers, a gap
}

void Editor::updateGutterGeometry()
{
    int width = gutterWidth();
    m_gutter->setAttribute(Qt::WA_Hover); // repaints for the fold arrows, shown while the pointer is over the gutter
    setViewportMargins(width, 0, m_beside ? pageRect().width() : 0, 0);
    auto area = contentsRect();
    m_gutter->setGeometry(area.left(), area.top(), width, area.height());
}

void Editor::resizeEvent(QResizeEvent *event)
{
    // Not event->oldSize(): it is empty for a tab resized while another was shown.
    const bool first = m_shownHeight <= 0;
    const View place = first ? View{} : view(m_shownHeight);
    if (m_beside) setViewportMargins(gutterWidth(), 0, pageRect().width(), 0);
    QTextEdit::resizeEvent(event);
    auto area = contentsRect();
    m_gutter->setGeometry(area.left(), area.top(), gutterWidth(), area.height());
    if (m_reader) m_reader->setGeometry(pageRect());
    if (!first) putView(place);
    m_shownHeight = viewport()->height();
}

bool Editor::eventFilter(QObject *object, QEvent *event)
{
    if (object == m_gutter && event->type() == QEvent::Paint) { paintGutter(); return true; }
    if (object == m_gutter && event->type() == QEvent::MouseButtonPress)
    {
        if (static_cast<QMouseEvent *>(event)->button() != Qt::LeftButton) return true;
        // A click beside a foldable line folds or unfolds it.
        int y = int(static_cast<QMouseEvent *>(event)->position().y());
        toggleFold(cursorForPosition(QPoint(0, y)).blockNumber());
        return true;
    }
    return QTextEdit::eventFilter(object, event);
}

static int headingLevel(const QString &code)
{
    static const QRegularExpression heading(R"(^\s*\\(part|chapter|section|subsection|subsubsection|paragraph)\b\*?\s*[\[{])");
    static const QStringList levels = {"part", "chapter", "section", "subsection", "subsubsection", "paragraph"};
    auto match = heading.match(code);
    return match.hasMatch() ? int(levels.indexOf(match.captured(1))) : -1;
}

// The environment a line opens and does not close on the same line, or empty.
static QString openedEnvironment(const QString &code)
{
    static const QRegularExpression begin(R"(\\begin\{([^{}]+)\})");
    for (auto it = begin.globalMatch(code); it.hasNext();)
    {
        auto match = it.next();
        QString name = match.captured(1);
        if (code.count("\\begin{" + name + "}") > code.count("\\end{" + name + "}")) return name;
    }
    return {};
}

// Cheap test for the gutter, which paints every visible line; foldEnd() finds the real range.
static int typstLevel(const QString &line)
{
    int level = 0;
    while (level < line.size() && line[level] == '=') ++level;
    return level > 0 && level < line.size() && line[level] == ' ' ? level : -1;
}

static bool looksFoldable(const QString &line, bool typst)
{
    if (typst) return typstLevel(line) > 0;
    if (!line.contains('\\')) return false;
    QString code = codeOf(line);
    return headingLevel(code) >= 0 || !openedEnvironment(code).isEmpty();
}

int Editor::foldEnd(const QTextBlock &start) const
{
    QString code = codeOf(start.text());
    int end = -1;
    const auto levelOf = [this](const QString &line) { return typst() ? typstLevel(line) : headingLevel(codeOf(line)); };
    if (QString name = openedEnvironment(code); !name.isEmpty() && !typst())
    {
        // Through the line before the matching \end, which stays visible.
        const QString open = "\\begin{" + name + "}", close = "\\end{" + name + "}";
        int depth = 0;
        for (QTextBlock block = start; block.isValid() && block.blockNumber() - start.blockNumber() < 20000; block = block.next())
        {
            QString line = codeOf(block.text());
            depth += int(line.count(open)) - int(line.count(close));
            if (depth <= 0) { end = block.blockNumber() - 1; break; }
        }
    }
    else if (int level = levelOf(start.text()); level >= 0)
    {
        // Up to the next heading of the same or a higher level, or the end of the document.
        QTextBlock block = start.next();
        for (; block.isValid(); block = block.next())
        {
            QString line = codeOf(block.text());
            int other = levelOf(block.text());
            if ((other >= 0 && other <= level) || line.contains("\\end{document}")) break;
        }
        QTextBlock last = block.isValid() ? block.previous() : document()->lastBlock();
        while (last.blockNumber() > start.blockNumber() && last.text().trimmed().isEmpty()) last = last.previous();
        end = last.blockNumber();
    }
    return end > start.blockNumber() ? end : -1;
}

bool Editor::isFolded(int blockNumber) const
{
    QTextBlock block = document()->findBlockByNumber(blockNumber);
    return block.isValid() && block.isVisible() && block.next().isValid() && !block.next().isVisible();
}

void Editor::refreshFold(const QTextBlock &from, const QTextBlock &to)
{
    // Relayout only; visibility is not part of the text or the undo history.
    document()->markContentsDirty(from.position(), to.position() + to.length() - from.position());
    updateGutterGeometry();
    m_gutter->update();
    viewport()->update();
}

bool Editor::toggleFold(int blockNumber)
{
    QTextBlock start = document()->findBlockByNumber(blockNumber);
    if (!start.isValid() || !start.isVisible()) return false;
    if (isFolded(blockNumber))
    {
        // Everything hidden after the line comes back, except what was folded inside before.
        QTextBlock block = start.next(), last = block;
        for (; block.isValid() && !block.isVisible(); block = block.next()) { block.setVisible(true); last = block; }
        refreshFold(start, last);
        const auto inner = m_innerFolds;
        for (const auto &fold : inner)
            if (fold.blockNumber() > start.blockNumber() && fold.blockNumber() <= last.blockNumber())
            {
                m_innerFolds.removeOne(fold);
                if (fold.block().isVisible() && !isFolded(fold.blockNumber()) && looksFoldable(fold.block().text(), typst())) toggleFold(fold.blockNumber());
            }
        return true;
    }
    int end = foldEnd(start);
    if (end < 0) return false;
    QTextBlock block = start.next(), last = block;
    for (auto inner = block; inner.isValid() && inner.blockNumber() <= end; inner = inner.next())
        if (isFolded(inner.blockNumber())) m_innerFolds << QTextCursor(inner);
    for (; block.isValid() && block.blockNumber() <= end; block = block.next()) { block.setVisible(false); last = block; }
    if (textCursor().blockNumber() > blockNumber && textCursor().blockNumber() <= end)
    {
        QTextCursor cursor(start);
        cursor.movePosition(QTextCursor::EndOfBlock);
        setTextCursor(cursor);
    }
    m_cursors.removeIf([](const QTextCursor &cursor) { return !cursor.block().isVisible(); });
    refreshFold(start, last);
    return true;
}

void Editor::foldAtCursor()
{
    // The innermost fold that contains the cursor line.
    const int line = textCursor().blockNumber();
    for (QTextBlock block = textCursor().block(); block.isValid() && line - block.blockNumber() < 5000; block = block.previous())
        if (block.isVisible() && !isFolded(block.blockNumber()) && looksFoldable(block.text(), typst()))
            if (int end = foldEnd(block); end >= line || block.blockNumber() == line)
                if (end >= 0 && toggleFold(block.blockNumber())) return;
}

void Editor::unfoldAll()
{
    m_innerFolds.clear();
    keepPlace([this]
    {
        bool any = false;
        for (QTextBlock block = document()->firstBlock(); block.isValid(); block = block.next())
            if (!block.isVisible()) { block.setVisible(true); any = true; }
        if (any) refreshFold(document()->firstBlock(), document()->lastBlock());
    });
}

void Editor::paintEvent(QPaintEvent *event)
{
    QTextEdit::paintEvent(event);
    // A ⋯ badge after each folded line, as in VS Code; a click on it unfolds the line.
    m_badges.clear();
    QPainter painter(viewport());
    painter.setRenderHint(QPainter::Antialiasing);
    QPointF scroll(horizontalScrollBar()->value(), verticalScrollBar()->value());
    auto *layout = document()->documentLayout();
    for (auto block = cursorForPosition(QPoint(0, 0)).block(); block.isValid(); block = block.next())
    {
        QRectF rect = layout->blockBoundingRect(block).translated(-scroll);
        if (rect.top() > viewport()->height()) break;
        if (!isFolded(block.blockNumber()) || !block.layout() || block.layout()->lineCount() == 0) continue;
        QTextLine line = block.layout()->lineAt(block.layout()->lineCount() - 1);
        QRectF badge(rect.left() + line.naturalTextRect().right() + 8, rect.top() + line.y() + 2,
                     fontMetrics().horizontalAdvance("⋯") + 10, line.height() - 4);
        m_badges << qMakePair(badge, block.blockNumber());
        painter.setPen(Qt::NoPen);
        painter.setBrush(themeColor("#1F2624"));
        painter.drawRoundedRect(badge, 3, 3);
        painter.setPen(themeColor("#BEC9C6"));
        painter.drawText(badge, Qt::AlignCenter, "⋯");
    }
    for (const auto &cursor : std::as_const(m_cursors))
        if (cursor.block().isVisible()) painter.fillRect(QRect(cursorRect(cursor).topLeft(), QSize(cursorWidth(), cursorRect(cursor).height())), themeColor("#DDE4E2"));
}

void Editor::wheelEvent(QWheelEvent *event)
{
    if (event->modifiers().testFlag(Qt::ControlModifier))
    {
        // Whole notches only, so a touchpad does not zoom on every pixel.
        static int travel = 0;
        travel += event->angleDelta().y();
        if (std::abs(travel) >= 120) { emit fontZoomRequested(travel / 120); travel %= 120; }
        event->accept();
        return;
    }
    QTextEdit::wheelEvent(event);
}

void Editor::setEditorFont(const QFont &font)
{
    const View place = view();
    auto step = qScopeGuard([this, place] { putView(place); });
    setFont(font);
    if (reading()) m_reader->refresh();
    setTabStopDistance(QFontMetricsF(font).horizontalAdvance(' ') * 4);
    updateGutterGeometry();
    if (document()->isRedoAvailable())
        m_wrapIndentStale = true;
    else
    {
        m_wrapIndentStale = false;
        m_indentFrom = 0;
        m_indentTo = document()->blockCount() - 1;
        applyWrapIndent();
    }
    m_gutter->update();
}

void Editor::paintGutter()
{
    QPainter painter(m_gutter);
    painter.fillRect(m_gutter->rect(), palette().base());
    painter.setFont(font());
    int scroll = verticalScrollBar()->value();
    int current = textCursor().blockNumber();
    auto *layout = document()->documentLayout();
    // Only visible blocks are painted, so the cost does not grow with document length.
    for (auto block = cursorForPosition(QPoint(0, 0)).block(); block.isValid(); block = block.next())
    {
        if (!block.isVisible()) continue;
        QRectF rect = layout->blockBoundingRect(block).translated(0, -scroll);
        if (rect.top() > m_gutter->height()) break;
        const bool here = block.blockNumber() == current;
        QFont number = font();
        number.setPointSizeF(font().pointSizeF() * 0.86);
        painter.setFont(number);
        painter.setPen(themeColor(here ? "#DDE4E2" : "#899391"));
        painter.drawText(QRectF(0, rect.top(), m_gutter->width() - 16, fontMetrics().lineSpacing()), Qt::AlignRight | Qt::AlignVCenter,
            QString::number(block.blockNumber() + 1));
        // Fold column, left of the number: › on folded lines, ⌄ on lines that start a fold while the pointer is here.
        bool folded = isFolded(block.blockNumber());
        if (!folded && (!m_gutter->underMouse() || !looksFoldable(block.text(), typst()))) continue;
        double size = 3.5, x = 10, y = rect.top() + fontMetrics().lineSpacing() / 2.0;
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(folded ? themeColor("#DDE4E2") : themeColor("#899391"), 1.3));
        if (folded) painter.drawPolyline(QPolygonF({QPointF(x - size / 2, y - size), QPointF(x + size / 2, y), QPointF(x - size / 2, y + size)}));
        else painter.drawPolyline(QPolygonF({QPointF(x - size, y - size / 2), QPointF(x, y + size / 2), QPointF(x + size, y - size / 2)}));
        painter.restore();
    }
}

// shortcut: scans at most 20000 characters and ignores comments, upgrade with a tokenizer if long-range matching matters.
static int matchingBracket(const QTextDocument *document, int position)
{
    static const QString opening = "{[(", closing = "}])";
    QChar bracket = document->characterAt(position);
    int forward = opening.indexOf(bracket), backward = closing.indexOf(bracket);
    if ((forward < 0 && backward < 0) || escaped(document, position)) return -1;
    QChar other = forward >= 0 ? closing[forward] : opening[backward];
    int step = forward >= 0 ? 1 : -1, depth = 0;
    for (int i = position, n = 0; i >= 0 && i < document->characterCount() && n < 20000; i += step, ++n)
    {
        QChar c = document->characterAt(i);
        if ((c == bracket || c == other) && !escaped(document, i) && !(depth += c == bracket ? 1 : -1)) return i;
    }
    return -1;
}

void Editor::updateHighlights()
{
    QList<QTextEdit::ExtraSelection> selections;
    int position = textCursor().position();
    for (int candidate : {position - 1, position})
    {
        int match = candidate >= 0 ? matchingBracket(document(), candidate) : -1;
        if (match < 0) continue;
        for (int at : {candidate, match})
        {
            QTextEdit::ExtraSelection bracket;
            bracket.format.setBackground(themeColor("#324B48"));
            bracket.cursor = QTextCursor(document());
            bracket.cursor.setPosition(at);
            bracket.cursor.setPosition(at + 1, QTextCursor::KeepAnchor);
            selections << bracket;
        }
        break;
    }
    for (const auto &mark : m_marks)
    {
        QTextBlock block = mark.cursor.block();
        QTextEdit::ExtraSelection squiggle;
        squiggle.format.setUnderlineStyle(QTextCharFormat::WaveUnderline);
        squiggle.format.setUnderlineColor(mark.error ? themeColor("#FFB4AB") : themeColor("#CCA700"));
        squiggle.cursor = QTextCursor(block);
        // From the first non-blank character to the end of the line, as VS Code underlines.
        int indent = 0;
        while (indent < block.text().size() && block.text()[indent].isSpace()) ++indent;
        squiggle.cursor.setPosition(block.position() + indent);
        squiggle.cursor.setPosition(block.position() + block.length() - 1, QTextCursor::KeepAnchor);
        selections << squiggle;
    }
    for (const auto &found : m_matches)
    {
        QTextEdit::ExtraSelection match;
        match.format.setBackground(QColor(245, 184, 61, 70)); // translucent, so it reads on both themes
        match.cursor = found;
        selections << match;
    }
    for (const auto &cursor : std::as_const(m_cursors))
    {
        QTextEdit::ExtraSelection other;
        other.format.setBackground(palette().highlight());
        other.format.setForeground(palette().highlightedText());
        other.cursor = cursor;
        if (cursor.hasSelection()) selections << other;
    }
    if (!m_changed.isNull())
    {
        QTextEdit::ExtraSelection changed;
        changed.format.setBackground(QColor(70, 170, 90, 50)); // translucent, so it reads on both themes
        changed.format.setProperty(QTextFormat::FullWidthSelection, true);
        changed.cursor = m_changed;
        selections << changed;
    }
    setExtraSelections(selections);
}

void Editor::markChanged(int from, int to)
{
    m_changed = QTextCursor(document());
    m_changed.setPosition(from);
    m_changed.setPosition(to, QTextCursor::KeepAnchor);
    updateHighlights();
}

void Editor::setProblems(const QList<std::tuple<int, bool, QString>> &problems)
{
    m_marks.clear();
    for (const auto &[line, error, message] : problems)
    {
        QTextBlock block = document()->findBlockByNumber(line - 1);
        if (block.isValid()) m_marks << Mark{line, QTextCursor(block), error, message};
    }
    updateHighlights();
}

int Editor::markLine(int buildLine) const
{
    for (const auto &mark : m_marks)
        if (mark.buildLine == buildLine && !mark.cursor.isNull() && mark.cursor.block().isValid())
            return mark.cursor.blockNumber() + 1;
    return -1;
}

bool Editor::viewportEvent(QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick)
    {
        auto *mouse = static_cast<QMouseEvent *>(event);
        // The second half of a double-click on the bar's button would select a word behind it.
        if (m_barUsed.isValid() && m_barUsed.elapsed() < QApplication::doubleClickInterval()) return true;
        if (mouse->button() == Qt::LeftButton)
            for (const auto &[badge, line] : std::as_const(m_badges))
                if (badge.contains(mouse->position())) { toggleFold(line); return true; }
    }
    if (event->type() == QEvent::ToolTip)
    {
        auto *help = static_cast<QHelpEvent *>(event);
        int block = cursorForPosition(help->pos()).blockNumber();
        QStringList messages;
        for (const auto &mark : m_marks)
            if (mark.cursor.blockNumber() == block) messages << (mark.error ? "Error: " : "Warning: ") + mark.message;
        m_hoverPoint = help->globalPos();
        QPixmap pixmap = messages.isEmpty() ? preview(cursorForPosition(help->pos()).position()) : QPixmap();
        if (!pixmap.isNull()) { QToolTip::hideText(); showPreview(pixmap, help->globalPos()); return true; }
        m_previewPopup->hide();
        if (messages.isEmpty()) QToolTip::hideText();
        else QToolTip::showText(help->globalPos(), messages.join('\n'), viewport());
        return true;
    }
    if (event->type() == QEvent::MouseMove)
    {
        m_hoverPoint = static_cast<QMouseEvent *>(event)->globalPosition().toPoint();
        if (m_previewPopup->isVisible() && (m_hoverPoint - m_previewPoint).manhattanLength() > 12) m_previewPopup->hide();
    }
    else if (event->type() == QEvent::Leave || event->type() == QEvent::MouseButtonPress || event->type() == QEvent::Wheel)
    {
        m_hoverPoint = {};
        m_previewPopup->hide();
    }
    return QTextEdit::viewportEvent(event);
}

// The popup is a window of its own: it does not hide when its tab is switched away.
void Editor::mouseReleaseEvent(QMouseEvent *event)
{
    QTextEdit::mouseReleaseEvent(event);
    if (event->button() == Qt::LeftButton) showSelectionBar();
}

void Editor::showSelectionBar()
{
    auto cursor = textCursor();
    if (!selectionBarEnabled || !cursor.hasSelection()) { m_selectionBar->hide(); return; }
    QTextCursor start(document());
    start.setPosition(cursor.selectionStart());
    // A double-clicked command name is code, not text to format.
    if (cursor.selectionStart() > 0 && document()->characterAt(cursor.selectionStart() - 1) == '\\' && !cursor.selectedText().contains(' ')) { m_selectionBar->hide(); return; }
    const QRect line = cursorRect(start);
    for (auto *button : m_selectionBar->findChildren<QToolButton *>())
        if (const QString only = button->property("only").toString(); !only.isEmpty()) button->setVisible((only == "markdown") == markdown());
    m_selectionBar->layout()->activate();
    m_selectionBar->adjustSize();
    int x = std::clamp(line.left() - 8, 4, std::max(4, viewport()->width() - m_selectionBar->width() - 4));
    int y = line.top() - m_selectionBar->height() - 6;
    if (y < 2) y = line.bottom() + 6; // no room above the first visible line
    m_selectionBar->move(x, y);
    m_selectionBar->show();
    m_selectionBar->raise();
}

void Editor::hideEvent(QHideEvent *event)
{
    m_previewPopup->hide();
    m_selectionBar->hide();
    QTextEdit::hideEvent(event);
}

void Editor::focusOutEvent(QFocusEvent *event)
{
    m_previewPopup->hide();
    QTextEdit::focusOutEvent(event);
}

void Editor::showPreview(const QPixmap &pixmap, const QPoint &global)
{
    m_previewPopup->setPixmap(pixmap);
    m_previewPopup->adjustSize();
    // Below and right of the pointer, kept on the screen.
    QRect area = screen()->availableGeometry();
    QPoint at = global + QPoint(12, 18);
    if (at.x() + m_previewPopup->width() > area.right()) at.setX(area.right() - m_previewPopup->width());
    if (at.y() + m_previewPopup->height() > area.bottom()) at.setY(global.y() - 8 - m_previewPopup->height());
    m_previewPopup->move(at);
    m_previewPopup->show();
    m_previewPoint = global;
}

QString Editor::mathAt(int position) const
{
    QTextBlock block = document()->findBlock(position);
    if (!block.isValid()) return {};
    // Inline: $…$, $$…$$ and \(…\) on this line, before any comment.
    const QString line = block.text();
    const int at = position - block.position();
    int open = -1;
    QString opener;
    for (int i = 0; i < line.size(); ++i)
    {
        if (line[i] == '%') break;
        if (line[i] == '\\' && i + 1 < line.size())
        {
            if (line[i + 1] == '(' && open < 0) { open = i; opener = "\\("; }
            else if (line[i + 1] == ')' && opener == "\\(")
            {
                if (at >= open && at <= i + 1) return line.mid(open, i + 2 - open);
                open = -1; opener.clear();
            }
            ++i; // \$, \%, \\ and other escapes
            continue;
        }
        if (line[i] != '$') continue;
        QString token = line.mid(i, 2) == "$$" ? "$$" : "$";
        if (open < 0) { open = i; opener = token; }
        else if (opener == token)
        {
            int end = i + token.size();
            if (at >= open && at < end)
                return token == "$" ? line.mid(open, end - open) : "\\[" + line.mid(open + 2, i - open - 2) + "\\]";
            open = -1; opener.clear();
        }
        i += token.size() - 1;
    }
    // Display: \[…\] and math environments, which may span lines; the nearest one enclosing position.
    QTextBlock first = block, last = block;
    for (int i = 0; i < 40 && first.previous().isValid(); ++i) first = first.previous();
    for (int i = 0; i < 40 && last.next().isValid(); ++i) last = last.next();
    QTextCursor range(document());
    range.setPosition(first.position());
    range.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
    const QString text = range.selectedText().replace(QChar::ParagraphSeparator, '\n');
    const int offset = position - first.position();
    static const QRegularExpression display(
        R"(\\begin\{(equation|align|alignat|gather|multline|flalign|eqnarray|displaymath|math)(\*?)\}|(?<!\\)\\\[)");
    QString found;
    for (auto it = display.globalMatch(text); it.hasNext();)
    {
        auto match = it.next();
        if (match.capturedStart() > offset) break;
        QString closer = match.captured(1).isEmpty() ? "\\]" : "\\end{" + match.captured(1) + match.captured(2) + "}";
        int close = int(text.indexOf(closer, match.capturedEnd()));
        if (close >= 0 && close + closer.size() > offset) found = text.mid(match.capturedStart(), close + closer.size() - match.capturedStart());
    }
    return found;
}

QString Editor::imageAt(int position) const
{
    QTextBlock block = document()->findBlock(position);
    static const QRegularExpression graphic(R"(\\includegraphics\*?\s*(?:\[[^\]]*\])?\s*\{([^{}]+)\})");
    const int at = position - block.position();
    QString name;
    for (auto it = graphic.globalMatch(block.text()); it.hasNext();)
    {
        auto match = it.next();
        if (at >= match.capturedStart() && at <= match.capturedEnd()) name = match.captured(1).trimmed();
    }
    QString path = property("path").toString();
    if (name.isEmpty() || path.isEmpty()) return {};
    // Relative to the root, as the build sees it, then each \graphicspath folder.
    QString root = BuildRunner::rootFile(path);
    QDir base = QFileInfo(root).absoluteDir();
    QStringList folders{""};
    static const QRegularExpression graphicsPath(R"(\\graphicspath\s*\{((?:\s*\{[^{}]*\})+)\s*\})");
    static const QRegularExpression folder(R"(\{([^{}]*)\})");
    for (const QString &text : {toPlainText(), sourceText(root, window()->findChildren<Editor *>())})
        if (auto match = graphicsPath.match(text); match.hasMatch())
            for (auto it = folder.globalMatch(match.captured(1)); it.hasNext();) folders << it.next().captured(1);
    for (const auto &directory : folders)
        for (const char *suffix : {"", ".pdf", ".png", ".jpg", ".jpeg"})
        {
            const QString file = QDir::cleanPath(base.absoluteFilePath(directory + name + suffix));
            if (!leavesServer(file, path) && QFileInfo(file).isFile()) return file;
        }
    return {};
}

// At most 360 logical pixels, drawn 1:1 on screen pixels: dpr is the screen's, scale the image's pixels per logical pixel.
static QPixmap previewPixmap(const QString &path, double scale, double dpr)
{
    QImageReader reader(path);
    QSize size = reader.size();
    if (!size.isValid()) return {};
    QSizeF shown = QSizeF(size) / scale;
    if (shown.width() > 360 || shown.height() > 360) shown.scale(360, 360, Qt::KeepAspectRatio);
    QSize pixels = (shown * dpr).toSize();
    if (pixels != size) reader.setScaledSize(pixels);
    QPixmap pixmap = QPixmap::fromImage(reader.read());
    pixmap.setDevicePixelRatio(dpr);
    return pixmap;
}

QPixmap Editor::preview(int position)
{
    if (!latex()) return {}; // a Markdown page sets its formulas itself, with TeX kept from files
    QString formula = mathAt(position);
    QString image = formula.isEmpty() ? imageAt(position) : QString();
    if (formula.isEmpty() && image.isEmpty()) return {};
    QString source;
    if (!formula.isEmpty())
    {
        // The document's own math packages and macro definitions, so \R or \norm render too.
        QString path = property("path").toString();
        QString text = path.isEmpty() ? toPlainText() : sourceText(BuildRunner::rootFile(path), window()->findChildren<Editor *>());
        if (text.isEmpty()) text = toPlainText();
        QString preamble = text.left(std::max(0, int(text.indexOf("\\begin{document}"))));
        static const QStringList mathPackages = {"amsmath", "amssymb", "amsfonts", "mathtools", "bm", "physics", "siunitx",
            "esint", "mathrsfs", "cancel", "braket", "nicefrac", "xfrac", "dsfont", "bbm", "stmaryrd", "upgreek", "amsthm"};
        static const QRegularExpression package(R"(^\s*\\usepackage(?:\[[^\]]*\])?\{([^{}]+)\})", QRegularExpression::MultilineOption);
        static const QRegularExpression definition(R"(^\s*\\(?:(?:re)?newcommand|providecommand|DeclareMathOperator|def)\b.*$)",
            QRegularExpression::MultilineOption);
        QStringList packages{"amsmath", "amssymb"};
        for (auto it = package.globalMatch(preamble); it.hasNext();)
            for (const auto &name : it.next().captured(1).split(',', Qt::SkipEmptyParts))
                if (mathPackages.contains(name.trimmed())) packages << name.trimmed();
        packages.removeDuplicates();
        source = "\\documentclass[border=3pt,varwidth]{standalone}\n";
        // Vietnamese and other accented text inside \text{…} needs T5 under pdfLaTeX.
        if (std::any_of(formula.cbegin(), formula.cend(), [](QChar c) { return c.unicode() > 127; })) source += "\\usepackage[T5]{fontenc}\n";
        source += "\\usepackage{" + packages.join(',') + "}\n";
        for (auto it = definition.globalMatch(preamble); it.hasNext();) source += it.next().captured(0) + '\n';
        // Its number in the document is not known here, and "(1)" would be wrong.
        source += "\\makeatletter\\def\\tagform@#1{}\\def\\@eqnnum{}\\makeatother\n";
        source += "\\begin{document}\n" + formula + "\n\\end{document}\n";
    }
    QString key = formula.isEmpty() ? image + '\n' + QFileInfo(image).lastModified().toString(Qt::ISODateWithMs) : source;
    if (auto *cached = m_previews.object(key)) return *cached;
    if (!formula.isEmpty() || image.endsWith(".pdf", Qt::CaseInsensitive))
    {
        if (!m_rendering.contains(key)) renderPreview(key, source, image);
        return {};
    }
    return remember(key, previewPixmap(image, 1, devicePixelRatioF())); // bitmaps need no rendering
}

QPixmap Editor::remember(const QString &key, const QPixmap &pixmap)
{
    // Bounded like the PDF tile cache: least recently shown previews go first.
    m_previews.insert(key, new QPixmap(pixmap), std::max<qsizetype>(1, pixmap.width() * pixmap.height() * 4 / 1024));
    return pixmap;
}

// pdfLaTeX for a formula, then pdftocairo for its (or a PDF figure's) first page, all in the background.
void Editor::renderPreview(const QString &key, const QString &source, const QString &image)
{
    static QTemporaryDir directory; // removed when the app exits
    if (!directory.isValid()) return;
    m_rendering.insert(key);
    const QString name = QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Md5).toHex();
    const double dpr = devicePixelRatioF();
    std::function<void(bool)> finish = [this, key, png = directory.filePath(name + ".png"), dpr](bool ok)
    {
        m_rendering.remove(key);
        remember(key, ok ? previewPixmap(png, dpr, dpr) : QPixmap());
        emit previewReady();
    };
    auto run = [this](const QString &program, const QStringList &arguments, std::function<void(bool)> done)
    {
        auto *process = new QProcess(this);
        process->setWorkingDirectory(directory.path());
        connect(process, &QProcess::finished, this, [process, done](int code, QProcess::ExitStatus status)
        {
            process->deleteLater();
            done(code == 0 && status == QProcess::NormalExit);
        });
        connect(process, &QProcess::errorOccurred, this, [process, done](QProcess::ProcessError error)
        {
            if (error == QProcess::FailedToStart) { process->deleteLater(); done(false); }
        });
        QTimer::singleShot(15000, process, &QProcess::kill);
        process->start(findProgram(program), arguments);
    };
    const QStringList firstPage = {"-png", "-singlefile", "-f", "1", "-l", "1"};
    if (source.isEmpty())
    {
        run("pdftocairo", firstPage + QStringList{"-scale-to", QString::number(qRound(360 * dpr)), image, name}, finish);
        return;
    }
    QFile tex(directory.filePath(name + ".tex"));
    if (!tex.open(QIODevice::WriteOnly) || tex.write(source.toUtf8()) < 0) { finish(false); return; }
    tex.close();
    run("pdflatex", {"-interaction=nonstopmode", "-halt-on-error", name + ".tex"}, [run, finish, firstPage, name, dpr](bool ok)
    {
        // 140 dpi per logical pixel: formulas a little larger than the 11 pt editor text, like Overleaf's.
        if (ok) run("pdftocairo", firstPage + QStringList{"-r", QString::number(140 * dpr), name + ".pdf", name}, finish);
        else finish(false);
    });
}

QList<OutlineEntry> Editor::outline(const QString &text, bool typst, bool markdown)
{
    if (markdown)
    {
        QList<OutlineEntry> result;
        static const QRegularExpression fence(R"(^[ >\t]*(`{3,}|~{3,})(.*)$)"), opening(R"(^[ >\t]*(?:(?:[-+*]|\d{1,9}[.)])[ \t]+)?(`{3,}|~{3,})(.*)$)"), heading(R"(^ {0,3}(#{1,6})\s+(.+?)\s*#*\s*$)"),
            under(R"(^ {0,3}(=+|-+)\s*$)"), plain(R"(^ {0,3}(?![#>|=\s]|[-+*]\s|\d+[.)]\s|-+\s*$))"), marks(R"([*_`]+|!?\[([^\]]*)\]\([^)]*\))");
        const QStringList lines = text.split('\n');
        QString open;
        bool front = lines.first().trimmed() == "---" && lines.indexOf("---", 1) > 0;
        for (int i = 0; i < lines.size(); ++i)
        {
            if (front) { front = i == 0 || lines[i].trimmed() != "---"; continue; }
            const auto f = (open.isEmpty() ? opening : fence).match(lines[i]);
            if (!open.isEmpty()) { if (f.hasMatch() && f.captured(1).startsWith(open) && f.captured(2).trimmed().isEmpty()) open.clear(); continue; }
            if (f.hasMatch()) { open = f.captured(1); continue; }
            if (const auto m = heading.match(lines[i]); m.hasMatch())
                result.append({OutlineEntry::Section, int(m.capturedLength(1)), i + 1, m.captured(2).replace(marks, "\\1")});
            else if (const auto u = under.match(lines[i]); u.hasMatch() && i > 0 && plain.match(lines[i - 1]).hasMatch())
                result.append({OutlineEntry::Section, u.captured(1)[0] == '=' ? 1 : 2, i, lines[i - 1].trimmed().replace(marks, "\\1")});
        }
        return result;
    }
    if (typst)
    {
        QList<OutlineEntry> result;
        static const QRegularExpression heading(R"(^(=+)\s+(.+))");
        int line = 0;
        for (auto row : QStringView(text).split('\n'))
        {
            ++line;
            auto m = heading.matchView(row);
            if (m.hasMatch()) result.append({OutlineEntry::Section, int(m.capturedLength(1)), line, m.captured(2).trimmed()});
        }
        return result;
    }
    static const QStringList levels = {"part", "chapter", "section", "subsection", "subsubsection", "paragraph", "subparagraph"};
    static const QRegularExpression command(
        R"(\\(part|chapter|section|subsection|subsubsection|paragraph|subparagraph|label|input|include|subfile|todo)\b\*?\s*(?:\[[^\]]*\])?\{((?:[^{}]|\{[^{}]*\})*)\})");
    static const QRegularExpression todoComment(R"(^%\s*TODO:?\s*(.*))", QRegularExpression::CaseInsensitiveOption);
    QList<OutlineEntry> entries;
    int number = 0;
    const QString source = maskedSource(text, true);
    for (const auto &line : QStringView(source).split('\n'))
    {
        ++number;
        if (!line.contains('\\') && !line.contains('%')) continue;
        qsizetype comment = -1;
        for (qsizetype i = 0; i < line.size() && comment < 0; ++i)
            if (line[i] == '\\') ++i; else if (line[i] == '%') comment = i;
        if (comment >= 0)
        {
            auto todo = todoComment.matchView(line.mid(comment));
            if (todo.hasMatch()) entries.append({OutlineEntry::Todo, 7, number, todo.captured(1).trimmed()});
        }
        for (auto it = command.globalMatchView(comment < 0 ? line : line.left(comment)); it.hasNext();)
        {
            auto match = it.next();
            QString name = match.captured(1), argument = match.captured(2).trimmed();
            int level = levels.indexOf(name);
            if (level >= 0) entries.append({OutlineEntry::Section, level, number, argument});
            else if (name == "label") entries.append({OutlineEntry::Label, 7, number, argument});
            else if (name == "todo") entries.append({OutlineEntry::Todo, 7, number, argument});
            else entries.append({OutlineEntry::Include, 7, number, argument});
        }
    }
    return entries;
}

// Hanging indent: margin = leading whitespace, first line pulled back by the same amount, so
// unwrapped lines look unchanged. Block formats never reach the saved text (toPlainText).
void Editor::applyWrapIndent()
{
    if (m_indentFrom < 0) return;
    if (document()->isRedoAvailable())
    {
        m_indentFrom = m_indentTo = -1;
        m_wrapIndentStale = true;
        return;
    }
    int from = m_indentFrom, to = std::min(m_indentTo, document()->blockCount() - 1);
    m_indentFrom = m_indentTo = -1;
    QFontMetricsF metrics(font());
    // shortcut: indents wider than 40 columns are capped so deep nesting keeps a usable width.
    double cap = metrics.horizontalAdvance(' ') * 40;
    bool modified = document()->isModified();
    bool fresh = !document()->isUndoAvailable() && !document()->isRedoAvailable();
    int stepsBefore = document()->availableUndoSteps();
    m_inApplyWrapIndent = true;
    auto resetGuard = qScopeGuard([this] { m_inApplyWrapIndent = false; });
    QTextCursor cursor(document());
    bool editing = false;
    const View place = view();
    for (auto block = document()->findBlockByNumber(std::max(0, from)); block.isValid() && block.blockNumber() <= to; block = block.next())
    {
        double width = 0;
        for (QChar ch : block.text())
        {
            if (ch == '\t') width = (std::floor(width / tabStopDistance()) + 1) * tabStopDistance();
            else if (ch == ' ') width += metrics.horizontalAdvance(' ');
            else break;
        }
        if (markdown())
        {
            static const QRegularExpression mark(R"(^\s*\K(?:>\s*)*(?:(?:[-+*]|\d{1,9}[.)])\s+(?:\[[ xX]\]\s+)?)?)");
            width += metrics.horizontalAdvance(mark.match(block.text()).captured());
        }
        width = std::min(width, cap);
        // 111% of the font's own spacing, about 1.55 em as in the design; set here with the indent so each block is touched once.
        if (qAbs(block.blockFormat().leftMargin() - width) < 0.01 && block.blockFormat().lineHeight() == 111) continue;
        // Blank lines wait for their text, so that spaces typed one by one stay one undo step.
        if (block.blockFormat().lineHeight() == 111 && block.text().trimmed().isEmpty()) continue;
        // Joined to the edit that caused it, so undo restores text and indent together.
        if (!editing) { fresh ? cursor.beginEditBlock() : cursor.joinPreviousEditBlock(); editing = true; }
        cursor.setPosition(block.position());
        QTextBlockFormat format = block.blockFormat();
        format.setLeftMargin(width);
        format.setTextIndent(-width);
        format.setLineHeight(111, QTextBlockFormat::ProportionalHeight);
        cursor.setBlockFormat(format);
    }
    if (!editing) return;
    cursor.endEditBlock();
    if (fresh)
    {
        document()->clearUndoRedoStacks(); // a freshly loaded file starts with an empty undo history
        m_formatUndoSteps.clear();
    }
    else if (document()->availableUndoSteps() > stepsBefore)
        m_formatUndoSteps.insert(document()->availableUndoSteps());
    m_undoSteps = document()->availableUndoSteps();
    document()->setModified(modified);
    putView(place);
}

void Editor::setWordWrap(bool on)
{
    keepPlace([&]
    {
        setLineWrapMode(on ? QTextEdit::WidgetWidth : QTextEdit::NoWrap);
        // Long LaTeX tokens (URLs, \\verb) still break when no word boundary fits.
        setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    });
}

void Editor::contextMenuEvent(QContextMenuEvent *event)
{
    dropCursors(); // its Cut would copy all and remove one
    std::unique_ptr<QMenu> menu(createStandardContextMenu(event->pos()));
    for (auto *action : menu->actions())
    {
        if (action->objectName() == "edit-undo") { action->disconnect(); connect(action, &QAction::triggered, this, &Editor::undoText); }
        if (action->objectName() == "edit-redo") { action->disconnect(); connect(action, &QAction::triggered, this, &Editor::redoText); }
    }
    const QString copied = QApplication::clipboard()->text();
    if (latex() && !copied.isEmpty()) menu->addAction("Paste as LaTeX\tCtrl+Shift+V", this, [this, copied] { pasteAsLatex(copied); });
    addTableMenu(menu.get());
    menu->addSeparator();
    auto *wrap = menu->addAction("Word wrap\tAlt+Z");
    wrap->setCheckable(true);
    wrap->setChecked(wordWrap());
    connect(wrap, &QAction::toggled, this, &Editor::wordWrapToggled);
    menu->exec(event->globalPos());
}

namespace
{
struct Token { QString text; int position; };

// Letter/digit runs (marks included for decomposed accents); command names after '\\' are skipped.
QList<Token> tokens(const QString &text, int offset = 0)
{
    QList<Token> result;
    for (int i = 0; i < text.size();)
    {
        auto inWord = [&](int k) { return text[k].isLetterOrNumber() || text[k].isMark(); };
        if (!inWord(i)) { ++i; continue; }
        int start = i;
        while (i < text.size() && inWord(i)) ++i;
        if (start == 0 || text[start - 1] != '\\') result.append({text.mid(start, i - start), offset + start});
    }
    return result;
}

// "hoá”." -> "hoá", "ﬁle" -> "file": the longest letter run of the PDF word.
QString key(const QString &word)
{
    QString best;
    for (const auto &token : tokens(word.normalized(QString::NormalizationForm_KC)))
        if (token.text.size() > best.size()) best = token.text;
    return best;
}
}

void Editor::goToWord(int line, const QStringList &words, int clicked)
{
    goToLine(line);
    if (clicked < 0 || clicked >= words.size()) return;
    QString target = key(words[clicked]);
    if (target.isEmpty()) return;
    // The enclosing frame, or just the line outside frames.
    const QTextBlock at = textCursor().block();
    QTextBlock first = at, last = at;
    for (QTextBlock block = at; block.isValid() && at.blockNumber() - block.blockNumber() < 400; block = block.previous())
    {
        if (block.text().contains("\\begin{frame}")) { first = block; break; }
        if (block != at && block.text().contains("\\end{frame}")) break;
    }
    if (first != at || at.text().contains("\\begin{frame}"))
        for (QTextBlock block = at; block.isValid() && block.blockNumber() - at.blockNumber() < 400; block = block.next())
            if (block.text().contains("\\end{frame}")) { last = block; break; }
    QTextCursor range(first);
    range.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
    QList<Token> source = tokens(range.selectedText().replace(QChar::ParagraphSeparator, '\n'), first.position());
    int best = -1, bestScore = -1;
    for (int i = 0; i < source.size(); ++i)
    {
        if (source[i].text != target) continue;
        // A neighbour counts if it sits at the same offset in the source, give or take one token.
        int score = 0;
        for (int k = 0; k < words.size(); ++k)
        {
            QString word = key(words[k]);
            int at = i + k - clicked;
            for (int j = std::max(0, at - 1); k != clicked && !word.isEmpty() && j <= std::min(int(source.size()) - 1, at + 1); ++j)
                if (source[j].text == word) { ++score; break; }
        }
        if (score > bestScore) { bestScore = score; best = i; }
    }
    if (best < 0) return;
    QTextBlock found = document()->findBlock(source[best].position);
    goToLine(found.blockNumber() + 1, source[best].position - found.position());
}

bool Editor::macroAt(QString &path, int &line) const
{
    const auto cursor = textCursor();
    const QString text = codeOf(cursor.block().text());
    const int column = cursor.positionInBlock();
    static const QRegularExpression word(R"(\\(input|include|subfile)\s*\{([^{}]+)\}|\\(?:begin|end)\s*\{([^{}]+)\}|\\([A-Za-z@]+))");
    for (auto it = word.globalMatch(text); it.hasNext();)
    {
        const auto match = it.next();
        if (column < match.capturedStart() || column > match.capturedEnd()) continue;
        const auto sources = projectSources();
        if (match.hasCaptured(2))
        {
            const QString own = property("path").toString();
            if (own.isEmpty()) return false;
            QString file = QDir::cleanPath(QFileInfo(BuildRunner::rootFile(own)).absoluteDir().absoluteFilePath(match.captured(2).trimmed()));
            for (const auto &source : sources) // only files the project already reads
                if (source.path == file || source.path == file + ".tex") { path = source.path; line = 1; return true; }
            return false;
        }
        const QString name = QRegularExpression::escape(match.hasCaptured(3) ? match.captured(3) : match.captured(4));
        const QRegularExpression definition(match.hasCaptured(3)
            ? R"(\\(?:newtheorem|(?:re)?newenvironment|declaretheorem|New(?:Document)Environment|newtcolorbox)\*?\s*(?:\[[^\]]*\])?\s*\{)" + name + R"(\})"
            : R"(\\(?:(?:re)?newcommand|providecommand|DeclareMathOperator|DeclareRobustCommand|(?:New|Renew|Provide|Declare)DocumentCommand|[gex]?def|let)\*?\s*\{?\s*\\)" + name + R"((?![A-Za-z@]))");
        for (const auto &source : sources)
            if (auto found = definition.match(maskedSource(source.text)); found.hasMatch())
            {
                path = source.path;
                line = 1 + int(source.text.left(found.capturedStart()).count('\n'));
                return true;
            }
        return false;
    }
    return false;
}

bool Editor::definitionAt(QString &path, int &line) const
{
    const QTextCursor cursor = textCursor();
    QString text = cursor.block().text();
    const int col = cursor.positionInBlock();
    static const QRegularExpression comment(R"((?<!\\)(?:\\\\)*\K%.*$)");
    text.remove(comment);
    if (col > text.size()) return false;

    static const QRegularExpression refOrCite(
        R"((?<!\\)(?:\\\\)*\K\\(?:(ref|eqref|autoref|cref|Cref|pageref|nameref|vref|subref)|([A-Za-z]*[Cc]ite[A-Za-z]*))\*?(?:\s*\[[^\]]*\])*\{([^{}]*)\})");
    bool isRef = false;
    QString key;
    for (auto it = refOrCite.globalMatch(text); it.hasNext();)
    {
        const auto match = it.next();
        const int argStart = match.capturedStart(3);
        const int argEnd = match.capturedEnd(3);
        if (col < match.capturedStart() || col > argEnd) continue;
        const QString arg = match.captured(3);
        const int offset = std::max(0, col - argStart); // on the command itself: its first key
        const int left = offset > 0 ? arg.lastIndexOf(',', offset - 1) : -1;
        const int right = arg.indexOf(',', offset);
        key = arg.mid(left + 1, (right < 0 ? arg.size() : right) - (left + 1)).trimmed();
        isRef = !match.captured(1).isEmpty();
        break;
    }
    if (key.isEmpty()) return macroAt(path, line);

    auto editors = window()->findChildren<Editor *>();
    if (!editors.contains(const_cast<Editor *>(this))) editors << const_cast<Editor *>(this);
    QStringList roots;
    auto addRoot = [&](const Editor *editor)
    {
        const QString p = editor->property("path").toString();
        if (p.isEmpty()) return;
        const QString root = BuildRunner::rootFile(p);
        if (!root.isEmpty() && !roots.contains(root)) roots << root;
    };
    addRoot(this);
    for (const auto *editor : editors) addRoot(editor);

    if (isRef)
    {
        for (const auto &root : roots)
        {
            const auto refs = projectRefs(root, editors);
            if (auto found = refs.labelLocations.constFind(key); found != refs.labelLocations.cend())
            {
                path = found->path;
                line = found->line;
                return true;
            }
        }
        // Fallback for unsaved/unlinked open buffers (including untitled tabs).
        static const QRegularExpression labelRe(R"(\\label\s*\{([^{}]+)\})");
        static const QRegularExpression multiComment(R"((?<!\\)(?:\\\\)*\K%.*$)", QRegularExpression::MultilineOption);
        QList<const Editor *> ordered{this};
        for (const auto *editor : editors)
            if (editor != this && !editor->property("path").toString().isEmpty()) ordered << editor;
        for (const auto *editor : ordered)
        {
            QString body = editor->toPlainText();
            body.remove(multiComment);
            int pos = 0, currentLine = 1;
            for (auto it = labelRe.globalMatch(body); it.hasNext();)
            {
                const auto match = it.next();
                currentLine += int(std::count(body.cbegin() + pos, body.cbegin() + match.capturedStart(), QChar('\n')));
                pos = match.capturedStart();
                if (match.captured(1).trimmed() == key)
                {
                    path = editor->property("path").toString();
                    line = currentLine;
                    return true;
                }
            }
        }
        return false;
    }

    QStringList files;
    for (const auto &root : roots) files += projectRefs(root, editors).bibFiles;
    auto addNearbyBibs = [&files](const QString &sourcePath)
    {
        if (sourcePath.isEmpty()) return;
        for (const auto &info : QFileInfo(sourcePath).absoluteDir().entryInfoList({"*.bib"}, QDir::Files))
            files << QDir::cleanPath(info.absoluteFilePath());
    };
    addNearbyBibs(property("path").toString());
    for (const auto &root : roots) addNearbyBibs(root);
    for (const auto *editor : editors) addNearbyBibs(editor->property("path").toString());
    files.removeDuplicates();
    for (const auto &entry : bibEntries(files, editors))
    {
        if (entry.key == key)
        {
            path = entry.path;
            line = entry.line;
            return true;
        }
    }
    const QRegularExpression item(R"(\\bibitem\s*(?:\[[^\]]*\])?\{\s*)" + QRegularExpression::escape(key) + R"(\s*\})");
    for (const auto &source : projectSources())
        if (const auto found = item.match(maskedSource(source.text)); found.hasMatch())
        {
            path = source.path;
            line = 1 + int(source.text.left(found.capturedStart()).count('\n'));
            return true;
        }
    return false;
}

void Editor::goToLine(int line, int column)
{
    if (reading() && m_reader->showHeading(line)) return;
    setReading(false);
    auto block = document()->findBlockByNumber(std::max(0, line - 1));
    if (!block.isValid()) return;
    m_smooth->stop();
    QTextCursor cursor(block);
    cursor.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, std::clamp(column, 0, block.length() - 1));
    const int top = verticalScrollBar()->value();
    setTextCursor(cursor);
    if (block.isVisible()) verticalScrollBar()->setValue(top);
    showCursor();
    setFocus();
}

// Where the cursor is not on the screen, its line comes to the middle.
void Editor::showCursor()
{
    const QRect rect = cursorRect();
    auto *bar = verticalScrollBar();
    if (rect.top() < 0 || rect.bottom() >= viewport()->height()) bar->setValue(bar->value() + rect.center().y() - viewport()->height() / 2);
    ensureCursorVisible();
}

int Editor::lineNumber() const { return textCursor().blockNumber() + 1; }

void Editor::toggleComment()
{
    if (markdown()) { commentMarkdown(); return; }
    const QString marker = typst() ? "//" : "%";
    auto cursor = textCursor();
    const auto [first, last] = selectedLines();
    bool remove = true, blank = true;
    for (auto block = first; block.isValid(); block = block.next())
    {
        const QString text = block.text().trimmed();
        if (!text.isEmpty()) blank = false;
        if (!text.isEmpty() && !text.startsWith(marker)) remove = false;
        if (block == last) break;
    }
    cursor.beginEditBlock();
    for (auto block = first; block.isValid(); block = block.next())
    {
        QTextCursor line(block);
        const int at = int(block.text().indexOf(marker));
        if (block.text().trimmed().isEmpty()) { if (blank) line.insertText(marker + " "); }
        else if (!remove) line.insertText(marker + " ");
        else
        {
            line.setPosition(block.position() + at);
            line.setPosition(line.position() + int(marker.size()) + (block.text().mid(at + marker.size(), 1) == " "), QTextCursor::KeepAnchor);
            line.removeSelectedText();
        }
        if (block == last) break;
    }
    cursor.endEditBlock();
}

// Notes where the cursor was before and after an edit, for undo and redo: Qt puts it at the end of the
// last replaced piece, which for a list or a table is lines away from where the user typed.
void Editor::settle()
{
    m_settle.stop();
    const int steps = document()->availableUndoSteps();
    const auto cursor = textCursor();
    const std::pair now{cursor.anchor(), cursor.position()};
    if (std::exchange(m_edited, false))
    {
        for (auto it = m_places.upperBound(m_settledSteps); it != m_places.end();) it = m_places.erase(it); // undone and replaced
        if (!m_places.contains(steps)) m_places[steps].before = m_settledAt;
        m_places[steps].after = now;
    }
    m_settledAt = now;
    m_settledSteps = steps;
}

void Editor::placeCursor(std::pair<int, int> place)
{
    const int limit = document()->characterCount() - 1;
    auto cursor = textCursor();
    cursor.setPosition(std::clamp(place.first, 0, limit));
    cursor.setPosition(std::clamp(place.second, 0, limit), QTextCursor::KeepAnchor);
    setTextCursor(cursor);
}

// applyWrapIndent's block formats become separate undo steps when the edit before them was
// not an edit block (typing, a single insert). Undoing such a step alone changes no text and
// made applyWrapIndent re-add it, which cleared redo and trapped Ctrl+Z.
void Editor::undoText()
{
    settle();
    m_indentFrom = m_indentTo = -1;
    m_inUndoRedo = true;
    auto resetGuard = qScopeGuard([this, top = verticalScrollBar()->value()] { m_inUndoRedo = false; keepView(top); });
    // Wrap indents may or may not have joined the edit before them, so go by the text: back to where it last differed.
    for (const QString text = toPlainText(); document()->isUndoAvailable();)
    {
        undo();
        if (toPlainText() == text) continue;
        if (const auto step = m_places.upperBound(document()->availableUndoSteps()); step != m_places.end()) placeCursor(step->before);
        break;
    }
    m_undoSteps = document()->availableUndoSteps();
    settle();
    markSaved();
}

// Steps that change only the indent of wrapped lines keep Qt from seeing that the text is the saved one again.
void Editor::markSaved()
{
    if (document()->isModified() && m_savedText && qHash(toPlainText()) == m_savedText) document()->setModified(false);
}

void Editor::redoText()
{
    settle();
    const int from = document()->availableUndoSteps();
    m_indentFrom = m_indentTo = -1;
    {
        m_inUndoRedo = true;
        auto resetGuard = qScopeGuard([this, top = verticalScrollBar()->value()] { m_inUndoRedo = false; keepView(top); });
        const auto here = m_settledAt;
        const QString old = toPlainText();
        while (document()->isRedoAvailable())
        {
            redo();
            if (toPlainText() != old) break;
        }
        if (toPlainText() == old) placeCursor(here);
        // Then the format steps recorded right after that text change; stop before the next one.
        for (const QString text = toPlainText(); document()->isRedoAvailable() && m_formatUndoSteps.contains(document()->availableUndoSteps() + 1);)
        {
            redo();
            if (toPlainText() != text) { undo(); break; }
        }
        m_undoSteps = document()->availableUndoSteps();
        if (auto step = m_places.upperBound(m_undoSteps); step != m_places.begin() && (--step).key() > from) placeCursor(step->after);
    }
    settle();
    if (m_wrapIndentStale && !document()->isRedoAvailable())
    {
        m_wrapIndentStale = false;
        m_indentFrom = 0;
        m_indentTo = document()->blockCount() - 1;
        applyWrapIndent();
    }
    markSaved();
}

void Editor::shiftLines(bool outdent)
{
    auto cursor = textCursor();
    int start = cursor.selectionStart(), end = cursor.selectionEnd();
    auto first = document()->findBlock(start), last = document()->findBlock(end);
    // A selection ending at the start of a line does not include that line.
    if (end > start && last.position() == end && last != first) last = last.previous();
    bool multiLine = first != last;
    cursor.beginEditBlock();
    for (auto block = first; block.isValid(); block = block.next())
    {
        QTextCursor line(block);
        QString text = block.text();
        if (!outdent && (!text.isEmpty() || !multiLine)) line.insertText("    ");
        if (outdent)
        {
            int remove = text.startsWith('\t') ? 1 : 0;
            while (remove < 4 && remove < text.size() && text[remove] == ' ' && !text.startsWith('\t')) ++remove;
            line.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, remove);
            line.removeSelectedText();
        }
        if (block == last) break;
    }
    cursor.endEditBlock();
    if (!multiLine) return;
    // Keep whole lines selected so Tab / Shift+Tab can be repeated.
    cursor.setPosition(first.position());
    cursor.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
    setTextCursor(cursor);
}

// Like VS Code: searching wraps around the document.
bool Editor::findText(const QString &text, QTextDocument::FindFlags flags)
{
    if (text.isEmpty()) return false;
    auto match = document()->find(text, textCursor(), flags);
    if (match.isNull())
        match = document()->find(text, flags & QTextDocument::FindBackward ? document()->characterCount() - 1 : 0, flags);
    if (match.isNull()) return false;
    m_smooth->stop();
    setTextCursor(match);
    showCursor();
    return true;
}

// Replaces the selected match, if any, then selects the next one.
bool Editor::replaceNext(const QString &text, const QString &with, QTextDocument::FindFlags flags)
{
    if (text.isEmpty()) return false;
    flags &= ~QTextDocument::FindBackward;
    auto cursor = textCursor();
    if (cursor.hasSelection())
    {
        // The selection counts as a match only if a search from its start finds exactly it.
        auto match = document()->find(text, cursor.selectionStart(), flags);
        if (match.selectionStart() == cursor.selectionStart() && match.selectionEnd() == cursor.selectionEnd())
            cursor.insertText(with);
    }
    setTextCursor(cursor);
    return findText(text, flags);
}

// One undo step for all replacements.
int Editor::replaceAll(const QString &text, const QString &with, QTextDocument::FindFlags flags)
{
    if (text.isEmpty()) return 0;
    flags &= ~QTextDocument::FindBackward;
    int count = 0;
    const View place = view();
    auto edit = textCursor(); // undo returns to where it stands now
    edit.beginEditBlock();
    // After insertText the cursor sits behind the replacement, so it is never searched again.
    for (auto match = document()->find(text, 0, flags); !match.isNull(); match = document()->find(text, match, flags))
    {
        match.insertText(with);
        ++count;
    }
    edit.endEditBlock();
    putView(place);
    return count;
}

// Tints every match while the search is open; an empty text takes the tint away.
void Editor::markMatches(const QString &text, QTextDocument::FindFlags flags)
{
    m_matches.clear();
    // shortcut: the first 2000 matches, plenty for reading; more would slow every cursor move.
    if (!text.isEmpty())
        for (auto match = document()->find(text, 0, flags & ~QTextDocument::FindBackward); !match.isNull() && m_matches.size() < 2000; match = document()->find(text, match, flags & ~QTextDocument::FindBackward)) m_matches << match;
    updateHighlights();
}

// Total matches; *current is the 0-based index of the selected match, or -1.
int Editor::countMatches(const QString &text, QTextDocument::FindFlags flags, int *current) const
{
    if (current) *current = -1;
    if (text.isEmpty()) return 0;
    flags &= ~QTextDocument::FindBackward;
    auto selection = textCursor();
    int count = 0;
    for (auto match = document()->find(text, 0, flags); !match.isNull(); match = document()->find(text, match, flags), ++count)
        if (current && match.selectionStart() == selection.selectionStart() && match.selectionEnd() == selection.selectionEnd())
            *current = count;
    return count;
}
