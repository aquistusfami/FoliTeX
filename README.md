# FoliTeX

[![CI](https://github.com/aquistusfami/FoliTeX/actions/workflows/ci.yml/badge.svg)](https://github.com/aquistusfami/FoliTeX/actions/workflows/ci.yml)

FoliTeX is a native **LaTeX and Typst editor** with a built-in PDF viewer.
Open a project, press **F5** to build and read the result beside your source.
For LaTeX, jump between a line and its PDF position with SyncTeX.

[Download 0.10.0](https://github.com/aquistusfami/FoliTeX/releases/tag/v0.10.0) · [Arch Linux](#installing-on-arch-linux) · [Windows x64](#windows-x64-experimental) · [Build from source](#installing-on-linux-from-source) · [Changelog](CHANGELOG.md)

![LaTeX in the dark theme with the compiled equations beside the source](docs/screenshot.png)

**New in 0.10.0** — Search across files, rename LaTeX labels throughout a project,
import an Overleaf ZIP and restore local checkpoints. Review agent edits, check
Git diffs and insert citations from Zotero. Share one tab with a collaborator
or try the new Typst editor.

<details>
<summary>Preview Typst in the light theme</summary>

![Typst source and its rendered equations and table in the light theme](docs/typst.png)

</details>

> FoliTeX was previously developed as **TeXLite**. Its behaviour was informed by
> studying TeXstudio and VS Code; it contains no code from either project and is
> not affiliated with them.

## Features

**Editor**
- Tabs, UTF-8 sources, LaTeX syntax highlighting (keywords, environment names, section
  titles, labels and citations, maths, brackets by nesting depth, verbatim left raw),
  line numbers, current-line
  highlight, bracket matching, auto-closing `{}` `[]` `()`, indentation kept on Enter.
- Context-aware completion (Ctrl+Space, or automatically while typing):
  ~300 LaTeX/amsmath commands with snippet placeholders (Tab jumps to the next one),
  environments with automatic `\end{…}`, `\ref` labels and `\cite` keys from the whole
  project (followed through `\input`/`\include` from the root, bibliographies named by
  `\addbibresource`/`\bibliography`), your own `\newcommand`s, package/class names from the installed TeX Live, and
  the commands of the packages you load (curated for ~45 common packages, read from the
  `.sty` for the rest).
- Hover a formula (`$…$`, `\[…\]`, `align`, …) or an `\includegraphics` to preview it;
  formulas render in the background with your preamble's math packages and macros.
- Fold environments and sections from the gutter or with Ctrl+Shift+[ / Ctrl+Shift+].
- Settings (Ctrl+,) for the editor font, a light or dark theme, engine and build on save;
  Ctrl+wheel resizes the editor text. File → New from Template starts an article,
  report, beamer deck or letter, or one of your own templates.
- Word wrap (Alt+Z or right-click → Word Wrap); wrapped lines stay aligned with their
  line's indentation.
- VS Code-style find and replace over the editor (Ctrl+F, Ctrl+H): match case, whole word,
  match counter, Replace All as one undo step.
- Tab / Shift+Tab indent and outdent the selected lines; TeXstudio's insert shortcuts
  (`\textbf` Ctrl+B, `\emph` Ctrl+Shift+E, `\frac` Alt+Shift+F, …) plus `\underline` Ctrl+U.
- Files edited by another program — another editor or an AI coding agent — reload
  silently while the tab has no unsaved edits; the cursor stays put, the changed text is
  tinted until your next key press and Ctrl+Z undoes the change. Unsaved edits are never
  overwritten.
- Safe saving: atomic writes, BOM / NBSP / CRLF preserved, invalid UTF-8 refused.
- The open files, cursors and PDF come back on the next start; File → Open Recent.

**Local history and review**
- File → Create checkpoint captures the active tab, including unsaved text. Save a
  new file once so FoliTeX has a path for its history. File → Local history compares
  earlier versions against this tab. Restore in editor is undoable and leaves the
  file on disk untouched until you save.
- FoliTeX keeps up to 20 snapshots per path, including earlier text before saves
  and external reloads. Snapshots are plain UTF-8 files in
  ~/.local/share/Folitex/FoliTeX/history/ on Linux by default. They persist after
  deleting or renaming the original file. Remove that directory to clear history.
- Edit → Review agent changes compares the current tab with its latest agent
  checkpoint. Starting an agent or sending a prompt through FoliTeX snapshots the
  active document's linked TeX sources. Direct terminal input does not create a
  checkpoint per prompt. CLI tools write directly to disk, so review happens after
  edits and can include your own changes. The diff view uses GNU diff.

**Spelling and imports**
- Edit → Check spelling checks the current tab with Hunspell. Choose an installed
  UTF-8 dictionary or browse to a .dic file with a matching .aff file. Pick a
  suggestion or enter a correction. Keep the original to skip that word. The
  checker skips comments, common math environments, verbatim blocks and citation
  keys. Custom macros can still produce false positives.
- File → Import Overleaf ZIP extracts a project into a new folder inside the
  directory you choose. FoliTeX opens main.tex when available, otherwise the
  first TeX source. It does not build automatically. Only compile trusted projects.
  Imports are limited to 10,000 entries and 512 MiB of extracted data, and leave out
  any Git repository inside the archive.

**Build and preview**
- One-key asynchronous builds through `latexmk` with pdfLaTeX, LuaLaTeX or XeLaTeX;
  `% !TeX root = …` for multi-file projects and `% !TeX program = …` (`TS-program`) to
  select the engine per document; output goes to `.folitex-build/`.
  Build → Build on Save rebuilds on every Ctrl+S (in a `.bib` or `.sty` it rebuilds the
  last document); Build → Sync PDF after Build runs forward SyncTeX automatically after each
  successful build; Build → Clean auxiliary files clears `.aux`/`.log` in `.folitex-build/`
  while keeping the PDF; Build → Word Count runs `texcount`.
- Two-way SyncTeX: F7 jumps from the source to the PDF, Shift+F7 or Ctrl+click in the PDF
  jumps back, and Ctrl+Alt+P switches focus between the editor and the PDF.
- Problems panel after each build: errors with file and line, LaTeX and package warnings,
  over/underfull boxes. Click one (or F8 / Shift+F8) to jump there; the lines get red or
  yellow squiggles with the message on hover, and the status bar counts them.
- PDF viewer: continuous pages, text search (Ctrl+F in the PDF), select and copy text,
  clickable links, zoom, page jump, automatic reload after each build, right-click menu
  with Jump to Source. On beamer slides Jump to Source lands on the clicked word.
- Present the PDF full screen (Shift+F5) from the page in view: arrows, Space, clicks or
  the wheel change slides, Esc ends.
- Background rendering at the display's native pixel density with a bounded image
  cache; image-heavy pages render in a single Poppler call (≈7× faster than small tiles).

**Typst**

Install the optional `typst` CLI on your PATH. Open a `.typ` file or choose File → New Typst document.
Use `=` headings for the outline, type `#` for snippets and press F5 to compile.
FoliTeX builds the current file as the entry point and previews `.folitex-build/name.typ.pdf`.
Save included files before building the entry point. Check Problems for compiler errors.
SyncTeX and LaTeX project navigation are unavailable in Typst mode.

**Live editing for two people (experimental)**

Choose Share → Share current document, copy the one-time invite and give it privately
to one trusted collaborator. In another FoliTeX window use Share → Join session.
The guest receives the full text of this tab in a new unsaved document. Other tabs,
project files and PDFs stay local. Review received changes before saving or building.
Use Stop sharing to end the session. Each person keeps their own copy.

Connections use IPv4 loopback. For a remote host, the guest can run
`ssh -N -L 127.0.0.1:PORT:127.0.0.1:PORT user@host` before joining.
Replace both occurrences of PORT with the number before the colon in the invite.
Keep the tunnel open while editing. The app itself sends plaintext over loopback.
The limit is 524,288 UTF-16 code units. Edits in separate ranges merge automatically.
Overlapping replacements stop the session so you can reconcile the copies manually.

**Git and Zotero**
- View → Git opens the repository for the workspace, or the current file's folder if no workspace is open. Save before staging. Select a file to see its diff, stage or unstage the whole file, then commit all staged changes locally. A file can appear in both groups. Use Refresh after external Git operations. Git needs to be on PATH.
- Insert → Cite from Zotero searches up to 50 matching works in your local personal library. Open Zotero and enable [local API access](https://www.zotero.org/support/dev/web_api/v3/local_api) in Settings → Advanced. Search by title or author, choose the work and select the project's BibTeX file. FoliTeX inserts the citation and appends the BibTeX entry in separate tabs. Save both tabs. A new bibliography starts as an empty file on disk and needs to be linked in your document.
- An identical entry is reused. A different entry with the same key in the selected file stops the insertion. This is a one-time import. Changes in Zotero do not update previously imported entries.

**Coding agents**
- The Agent tab of the bottom panel runs the coding agent you already use — Claude Code,
  Codex, Gemini CLI, Antigravity (`agy`) or OpenCode — in the project folder, in an
  embedded terminal. Nothing to configure: FoliTeX finds the installed CLIs, and each uses
  its own sign-in, permissions and history.
- Ctrl+L (or **Ask** on the selection bar) asks the agent about the selected lines.
- Right-click a build problem → **Fix with agent** sends the error, its location and the
  build command, like Overleaf's Error Assist; the agent's edits appear in the editor.
- Open files are saved before a prompt is sent, so the agent reads what you see.
- On Windows, an agent installed as a `.cmd` file (npm does this) starts without the
  prompt; FoliTeX puts it on the clipboard for you to paste.

**Workspace and interface**
- Open a folder as a workspace (Ctrl+Alt+O) to browse TeX/BibTeX/PDF/image files, with
  file-type icons and a collapsible root folder. Create, rename (F2), delete (Del, to the
  trash) and copy the path of files and folders, as in VS Code; open tabs follow renames.
- Outline groups sections, labels, included files and TODOs by source file. Click to jump.
- Find in Files searches literal text without case sensitivity in the workspace's
  TeX, BibTeX, style, class, LTX, TikZ, Markdown and plain text files, skipping hidden
  paths and symlinks. Without a workspace it searches the active document and its
  included sources. Search shows up to 5,000 matches and uses unsaved tab contents.
- Place the cursor in a label key to find references or rename it across the active
  document. Rename opens the affected tabs and leaves changes unsaved. Review and
  save each tab, or undo once per tab. F2 in the file tree still renames files.
- Light and dark themes, a Files / Outline switch and tabs that scroll sideways and
  name the folder when two files share a name, the bottom panel (Ctrl+J) under the editor.

## Installing on Arch Linux

Install the package attached to the latest
[release](https://github.com/aquistusfami/FoliTeX/releases/latest); pacman pulls in Qt,
Poppler, qtermwidget and the TeX Live core:

```bash
sudo pacman -U https://github.com/aquistusfami/FoliTeX/releases/download/v0.10.0/folitex-0.10.0-1-x86_64.pkg.tar.zst
```

Or build it yourself from the [PKGBUILD](packaging/aur/PKGBUILD) (also for aarch64):

```bash
git clone https://github.com/aquistusfami/FoliTeX.git
cd FoliTeX/packaging/aur
makepkg -si
```

Add `texlive-latexextra texlive-fontsrecommended` (and `texlive-xetex`, `texlive-langother`
if you need them) for everyday documents; `makepkg` lists them as optional.

## Installing on Linux from source

FoliTeX needs **Qt 6.5 or newer**, so it installs on Arch Linux and its derivatives
(Manjaro, EndeavourOS), Debian 13 and Ubuntu 25.04 or newer. Ubuntu 24.04 LTS and
Debian 12 ship Qt 6.4 and cannot build it. The steps below were run on clean systems:
Arch Linux and Debian 13 end to end (install, build, tests, launch), Ubuntu 25.04 up to
a successful build.

### 1. Install the dependencies

Arch Linux, Manjaro, EndeavourOS:

```bash
sudo pacman -S --needed base-devel git cmake qt6-base qt6-svg poppler-qt6 libarchive hunspell hunspell-en_us diffutils qtermwidget \
    texlive-bin texlive-binextra texlive-latexextra texlive-langother texlive-xetex texlive-fontsrecommended
```

Debian 13, Ubuntu 25.04 and newer:

```bash
sudo apt install build-essential git cmake pkg-config qt6-base-dev qt6-svg-plugins \
    libpoppler-qt6-dev libarchive-dev libhunspell-dev hunspell-en-us diffutils poppler-utils latexmk texlive-latex-extra texlive-lang-other \
    texlive-extra-utils
```

`qtermwidget` (optional; in the Arch command above) embeds a terminal in the **Agent** panel, which runs a coding
agent you already use (Claude Code, Codex, Gemini CLI, Antigravity or OpenCode) in the project folder.
Without it, the panel opens the agent in your own terminal (`$TERMINAL`). Re-run CMake after
installing it.

The `texlive-…` packages and `latexmk` are what compile your documents. The
`langother` / `lang-other` package adds Vietnamese and other languages; skip it if you
only write in English. A TeX distribution you already have works too, as long as
`latexmk`, `synctex` and `kpsewhich` are on your `PATH`. Formula and PDF-figure
previews also need `pdflatex` and `pdftocairo` (poppler), Word Count needs `texcount`.

### 2. Download, build and install

```bash
git clone https://github.com/aquistusfami/FoliTeX.git
cd FoliTeX
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
cmake --install build --prefix ~/.local
```

No root access is needed for this step. FoliTeX now appears in your application
launcher, and `folitex paper.tex` opens a file from a terminal. If the shell says
`folitex: command not found`, add `~/.local/bin` to your `PATH`.

Optionally, check the build with `ctest --test-dir build --output-on-failure`
(it compiles small documents, so it needs the TeX packages above).

### Updating

```bash
cd FoliTeX
git pull
cmake --build build --parallel
cmake --install build --prefix ~/.local
```

### Uninstalling

```bash
rm ~/.local/bin/folitex ~/.local/share/applications/folitex.desktop \
   ~/.local/share/icons/hicolor/scalable/apps/folitex.svg
rm -r ~/.config/Folitex   # optional: settings
```

Build output next to your documents lives in `.folitex-build/` folders, which you can
delete at any time.

### Troubleshooting

| Message or symptom | Fix |
|---|---|
| `Could not find a configuration file for package "Qt6" that is compatible with requested version "6.5"` | Your distribution's Qt is too old (Ubuntu 24.04, Debian 12). Use a newer release. |
| `Could NOT find PkgConfig` | Install `base-devel` (Arch) or `pkg-config` (Debian/Ubuntu). |
| `CMAKE_CXX_COMPILER not set` or `CMAKE_MAKE_PROGRAM` not found | Install `base-devel` (Arch) or `build-essential` (Debian/Ubuntu). |
| `No package 'poppler-qt6' found` | Install `poppler-qt6` (Arch) or `libpoppler-qt6-dev` (Debian/Ubuntu). |
| Icons in the side bar or tabs are blank | Install `qt6-svg` (Arch) or `qt6-svg-plugins` (Debian/Ubuntu). |
| Building a document fails with `Encoding scheme 'T5' unknown` or `Unicode character … not set up` | Install the language package: `texlive-langother` / `texlive-lang-other`. |
| F5 shows `Cannot start latexmk` | Install `texlive-binextra` (Arch) or `latexmk` (Debian/Ubuntu). |
| FoliTeX does not appear in the launcher | Log out and back in, or run `update-desktop-database ~/.local/share/applications`. |

## Windows x64 (experimental)

Download the [portable ZIP](https://github.com/aquistusfami/FoliTeX/releases/download/v0.10.0/FoliTeX-0.10.0-windows-x64.zip).
Extract the entire archive and open `FoliTeX/folitex.exe`. Version 0.10.0 is **unsigned**.
See the [Code signing policy](docs/WINDOWS-SIGNING.md). To uninstall, close the
application and delete the extracted folder.

To build from source, use an MSYS2 CLANG64 shell.

```bash
pacman -S --needed git diffutils mingw-w64-clang-x86_64-{clang,lld,cmake,ninja,pkgconf,qt6-base,qt6-svg,poppler-qt6,libarchive,hunspell}
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/folitex.exe
```

Install [TeX Live for Windows](https://tug.org/texlive/windows.html) and put its binaries on PATH.
Keep the runtime DLLs and the Qt plugin directories beside the executable when moving it
outside MSYS2. The agent opens in a separate terminal. Cancelling latexmk may leave child
processes running.

## macOS (experimental)

Install Homebrew and MacTeX. Build a local app bundle with the following commands.

```bash
brew install cmake pkgconf qtbase qtsvg poppler-qt6 libarchive hunspell
export PKG_CONFIG_PATH="$(brew --prefix poppler-qt6)/lib/pkgconfig:$(brew --prefix qtbase)/lib/pkgconfig:$(brew --prefix libarchive)/lib/pkgconfig:$(brew --prefix hunspell)/lib/pkgconfig"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$(brew --prefix qtbase)"
cmake --build build --parallel
open build/folitex.app
```

The bundle uses the local Homebrew libraries. It has not been signed or notarized.
Finder launches include the MacTeX and Homebrew binary paths. Starting a coding agent
opens Terminal and may prompt for macOS Automation permission. Native validation is pending.

## Using FoliTeX

Open a `.tex` file, press **F5** to build, and the PDF appears on the right. Settings
(workspace folder, open files, recent files, font, theme, engine, word wrap, menu bar, build on save) are stored in `~/.config/Folitex/`.

Keyboard shortcuts follow TeXstudio where TeXstudio documents them.

| Key | Action |
|---|---|
| F5 / F6 | Build, or stop a running build |
| F7 / Shift+F7 | Show the cursor position in the PDF / jump to source from the PDF |
| F8 / Shift+F8 | Next / previous build problem |
| Ctrl+click in the PDF | Jump to the matching source line |
| Ctrl+Space | Complete command, environment, package, `\ref` or `\cite` |
| Tab / Ctrl+Right / Ctrl+Left | Next / next / previous snippet placeholder |
| Ctrl+B / Ctrl+I / Ctrl+U | `\textbf{}` / `\textit{}` / `\underline{}` (wrap the selection) |
| Ctrl+Shift+E / T / C / A | `\emph{}` / `\texttt{}` / `\textsc{}` / `\textsf{}` |
| Ctrl+Enter | New line `\\` |
| Ctrl+' (twice for ` ``…'' `) | `` `…' `` quotes around the selection |
| Ctrl+Shift+M / Alt+Shift+M / Ctrl+Shift+N | Inline math `$…$` / display math `\[…\]` / `equation` |
| Ctrl+Shift+D / Ctrl+Shift+U | Subscript `_{}` / superscript `^{}` |
| Alt+Shift+F / Ctrl+Shift+F / Ctrl+Shift+Q | `\frac{}{}` / `\dfrac{}{}` / `\sqrt{}` |
| Ctrl+Shift+L / Ctrl+Shift+R | `\left` / `\right` |
| Ctrl+Shift+I / Ctrl+E | `\item` / insert an environment |
| Shift+Enter | New `\item` (or `\task`) on the next line, inside a list |
| Alt+Return | Close the last open environment or brace |
| Tab / Shift+Tab | Indent / outdent the selected lines |
| Ctrl+/ | Toggle comment |
| Ctrl+Shift+[ / Ctrl+Shift+] / Ctrl+Alt+] | Fold / unfold at the cursor / unfold all |
| Ctrl+, | Settings |
| Ctrl+wheel in the editor | Larger / smaller editor text |
| Alt+Z | Toggle word wrap |
| Ctrl+F / F3 / Shift+F3 / Ctrl+G | Find (in the PDF when it has focus) / next / previous / go to line |
| Ctrl+Alt+G | Open or refresh Git |
| Ctrl+Alt+C | Cite from Zotero |
| Ctrl+Alt+F | Find in Files |
| Ctrl+Alt+S / Ctrl+Alt+H | Create checkpoint / local history |
| Ctrl+Alt+D | Review agent changes in this tab |
| F9 | Check spelling |
| F12 / Shift+F12 / F2 in the editor | Go to definition / find label references / rename label |
| Ctrl+H or Ctrl+R | Replace, Replace All in the current file |
| Ctrl+N / Ctrl+O / Ctrl+S / Ctrl+Shift+S / Ctrl+W | New / open / save / save as / close |
| Ctrl+Alt+O | Open a workspace folder |
| Ctrl+K or Ctrl+Shift+P / Ctrl+P | Command palette (every menu command) / quick open (files and sections) |
| Alt+Left / Alt+Right | Go back / forward through earlier cursor positions |
| Ctrl+Alt+Z | Distraction-free mode: only the editor (press again to restore) |
| Ctrl+PgDown / Ctrl+PgUp | Next / previous tab |
| Ctrl+= / Ctrl+- / Ctrl+0 | Zoom the PDF in / out / fit width |
| Shift+F5 | Present the PDF full screen from the current page (Esc ends) |
| Ctrl+\ / Ctrl+J / Ctrl+Shift+O | Toggle PDF / bottom panel (Problems, Output, Agent, Search, Git) / side bar |
| Ctrl+Alt+P | Switch keyboard focus between the editor and the PDF |
| Ctrl+L | Ask the coding agent about the selected lines |
| View → Menu Bar, then Alt | Hide the menu bar; a lone Alt shows it until an item is used |

In the PDF, drag to select text, double-click to select a word, Ctrl+C to copy and
click links to follow them. Right-click for Jump to Source, Copy, zoom and Open in
External Viewer.

## Status and limitations

Known limitations include the following.

- No grammar checking or full LaTeX parser.
- Outline and label tools follow up to 300 sources via literal \input, \include
  and \subfile paths. They do not expand macros. Check custom reference commands
  with Find in Files before saving a rename.
- Previews use pdfLaTeX and the preamble's math packages; formulas that need other
  packages or beamer commands show no preview.
- PDF text selection stays within one page.
- Very large sources (tens of thousands of lines) use noticeably more memory, because
  the editor keeps pixel-smooth scrolling (Qt `QTextEdit`).
- Developed on Linux (Arch, Wayland); the automated tests run offscreen at 100 %,
  125 % and 200 % scale. Native Windows and macOS builds are experimental.

## Documentation

- [Architecture](docs/ARCHITECTURE.md) — how the editor, renderer and build runner fit together.
- [Changelog](CHANGELOG.md).
- [Research and measurements](docs/REA-ANALYSIS.md), [benchmark report](docs/BENCHMARK.md)
  and [validation log](docs/VALIDATION.md) from the prototype phase, plus later
  measurements under [`research/`](research/). These records keep the former name TeXLite.

## Contributing

Issues and pull requests are welcome. Please run the test suite before submitting —
`ctest --test-dir build --output-on-failure`, and for rendering or layout changes also
`QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=1.25 ./build/folitex_tests` and scale `2`.
Code style: four-space indentation, braces on their own line, Qt naming. Rendering
stays off the UI thread and image caches stay bounded. See [AGENTS.md](AGENTS.md) for
the full guidelines.

CI builds and tests every push and pull request on Debian 13 and Arch Linux. To
release, set the version in `CMakeLists.txt` and `src/main.cpp`, add a matching
`## X.Y.Z — date` section to `CHANGELOG.md`, then push an annotated tag `vX.Y.Z`; the
release workflow reruns CI and publishes a GitHub release with that changelog section.

## License

GPL-3.0-only. See [LICENSE](LICENSE).
