# Changelog

## Unreleased

## 0.14.0 — 2027-01-02

Markdown files open as a formatted page you can export to PDF or HTML, and there is a terminal beside Agent.

![LaTeX source and PDF in FoliTeX](https://raw.githubusercontent.com/aquistusfami/FoliTeX/v0.14.0/docs/screenshot.png)

### Downloads
- **Windows x64** — FoliTeX 0.11.0 and later can update itself: see the Help menu. Otherwise extract the entire portable ZIP and run `FoliTeX/folitex.exe`. This experimental build is **unsigned**. Delete the folder to uninstall.
- **Arch Linux x86_64** — Install the package with `sudo pacman -U ./folitex-0.14.0-1-x86_64.pkg.tar.zst`.
- **Other Linux distributions and macOS** — See the [installation guide](https://github.com/aquistusfami/FoliTeX/blob/v0.14.0/docs/INSTALL.md).

### Interface
- View → Terminal (Ctrl+\`) opens a shell in the project folder, in a tab beside Agent.

### Editor
- Several cursors: Alt+J adds the next place with the selected text, Ctrl+Alt+Up and
  Ctrl+Alt+Down a line above or below, Alt+click any other place. Esc leaves one.

### Markdown
- A `.md` file opens as a formatted page: headings, lists, tasks, tables, callouts, coloured
  code, pictures and LaTeX formulas. Ctrl+E or the Read | Split | Edit switch shows the source,
  or both side by side.
- Writing Markdown is quicker: `/` on an empty line inserts headings, tables, callouts and
  more; lists continue, nest with Tab and renumber themselves; Tab goes through table cells
  and lines them up; code fences close and suggest their language; a web address pasted over
  words makes a link. `[[` links another note and `:` suggests emoji. Headings are in the outline.
- File → Export Markdown writes the page as a PDF, or as one HTML file with its pictures and formulas inside,
  ready to send or to put on a web server.
- Mermaid diagrams are drawn in GitHub's colours when `mmdr` is installed. Code blocks and diagrams have a copy button.

## 0.13.0 — 2027-01-01

The menus are back in plain sight, and Windows shows the FoliTeX icon.

![LaTeX source and PDF in FoliTeX](https://raw.githubusercontent.com/aquistusfami/FoliTeX/v0.13.0/docs/screenshot.png)

### Downloads
- **Windows x64** — FoliTeX 0.11.0 and later can update itself: see the Help menu. Otherwise extract the entire portable ZIP and run `FoliTeX/folitex.exe`. This experimental build is **unsigned**. Delete the folder to uninstall.
- **Arch Linux x86_64** — Install the package with `sudo pacman -U ./folitex-0.13.0-1-x86_64.pkg.tar.zst`.
- **Other Linux distributions and macOS** — See the [installation guide](https://github.com/aquistusfami/FoliTeX/blob/v0.13.0/docs/INSTALL.md).

### Interface
- File, Edit, Insert and the other menus are a row at the top again. The row starts out
  shown even if you hid it in 0.12.0.
- On Linux and macOS, View → Menu bar hides the row; the menus are then in the **⋯** button.
- On Windows, Alt or View → Menu bar hides and shows the row until you close FoliTeX. It is
  there again at the next start, and there is no **⋯** button.
- `folitex.exe` and its windows show the FoliTeX icon in Explorer and the taskbar on Windows.

## 0.12.0 — 2026-12-28

A calmer interface, typing aids for LaTeX, and a PDF view that keeps your place.

![LaTeX source and PDF in FoliTeX](https://raw.githubusercontent.com/aquistusfami/FoliTeX/v0.12.0/docs/screenshot.png)

### Downloads
- **Windows x64** — FoliTeX 0.11.0 can update itself: see the Help menu. Otherwise extract the entire portable ZIP and run `FoliTeX/folitex.exe`. This experimental build is **unsigned**. Delete the folder to uninstall.
- **Arch Linux x86_64** — Install the package with `sudo pacman -U ./folitex-0.12.0-1-x86_64.pkg.tar.zst`.
- **Other Linux distributions and macOS** — See the [installation guide](https://github.com/aquistusfami/FoliTeX/blob/v0.12.0/docs/INSTALL.md).

Two shortcuts changed: **Find in files** is Ctrl+Shift+F, as in other editors (Ctrl+Alt+F still
works), and `\dfrac` moved to Alt+Shift+D.

### Interface
- A new look in the style of native macOS editors, in both themes: one icon set, a title that
  marks unsaved changes, and one row of controls. All menus are in the **⋯** button.
  View → Menu bar brings the classic row back, and a lone Alt shows it once.
- The bottom panel stays closed until there is something to show. Error and warning counts
  appear only when there are any.
- Find and replace has a row of its own and no longer covers the text. Find in the PDF looks
  and works the same way.
- The bottom panel's tabs share one look: lists with the place on the right, one fixed-width
  font, and agent terminal colours that fit each theme. Diffs mark added and removed lines.
- When more files are open than fit, a button beside the tabs lists them all. Tabs have a
  right-click menu to close, close the others, reveal the file or copy its path.
- The PDF bar names the PDF. Present has a button there; Focus moved to the footer, and
  both can be left with the mouse.
- Buttons in dialogs say what they do. When a file has changed on disk, keeping your edits is
  now the default, not overwriting the file.
- The Git panel offers only the actions that can work now, and says plainly when a folder has
  no repository.
- Labels in the Outline can be hidden with a right-click.

### Typing
- Closing halves for `$`, `\(`, `\[` and `\left(`, and `\end{…}` on Enter. One typed by hand
  takes the place of the one written ahead. Half-open intervals such as `$[0,1)$` work too.
- Each key has one meaning. In a list, Enter starts the next item, Shift+Enter breaks the line, and Tab
  and Shift+Tab move the whole item in or out. In a table, Shift+Enter starts a row, and Tab and
  Shift+Tab go from cell to cell. In a snippet, Tab and Shift+Tab go to the next and previous mark.
- Undo and redo (also Ctrl+Y) put the cursor and the selection back where they were, one command at a time.
- The view stays where you read when you undo, turn word wrap on or off, resize the window, change the
  text size, unfold, or replace all.
- Suggestions stay out of comments and verbatim text, never replace words typed with an input method,
  and know the commands and theorems of project files that are not open.
- Ctrl+=, Ctrl+- and Ctrl+0 change the text size when the editor has the focus.
- Find marks every match. Home goes to the text of the line first, then to its start.
- Typst: lists go on with Enter, headings fold, and comments, math, pictures and tables follow Typst rules.
- A table dialog, column alignment, and **Paste as LaTeX** for spreadsheet cells and plain text.
- Paste or drop a picture to add it to the project with a figure around it, choose one with
  **Insert → Picture…**, or drag it from Files into the text.
- Wrap the selection in an environment, change an environment's name at both ends, and move,
  duplicate or delete whole lines.
- Suggest file names in `\includegraphics`, `\input` and `\addbibresource`, and `\bibitem` keys in
  `\cite`. `\eqref` suggests equations first.
- Suggestions come from the current project only, and no longer appear on Shift or the arrow keys
  or swallow Enter.
- Say when pasted text holds a `%` that would hide the rest of the line in the PDF.
- **Go to definition** also finds commands, theorem environments and included files.
- **Find in files** names the folder it searches, and takes the project of a document from
  elsewhere. A click on a result selects the match. Tab goes from Find to Replace.

### PDF
- A PDF opens again at the page where you left it, and each document has its own zoom. Alt+Left in
  the PDF goes back after a link or a page number.
- **Save PDF as…** in the File menu and the PDF's right-click menu.
- Dark pages keep the colours of figures: red stays red and blue stays blue.
- Find in the PDF searches while you type. The page box takes the whole number: press Enter to go,
  or Escape to stay.
- Zooming keeps the middle of the page in the middle.
- While presenting, a number and Enter go to that slide, and B shows a black screen.

### Fixed
- Undo after replacing all, renaming in the project or an edit from a live session going to the top of the text.
- `\begin{itemize}` typed in full becoming `\begin{iitemize}` on Enter, as with every environment.
- **Close environment** adding a second `\end` when the environment was already closed.
- A new file getting its extension twice when you type it with the name. Escape while naming a new
  file or folder now takes it back.
- The keyboard focus after closing the command palette or quick open: it returns to the text.
- The previous project's PDF and problems staying beside a document of another project.
- After a failed build, F8 going to an earlier warning instead of the first error.
- The formula preview showing an equation number that could be wrong.
- Cancel in the spelling dictionary dialog starting the check.
- An agent that ends with an error, or on Ctrl+C, asking to save a scrollback buffer.
- The PDF moving when the find row or the bottom panel opened in a small window.
- The filter in Problems being lost after a rebuild, or hidden but active in a narrow panel.
- A click on the **⋯** of a folded line not unfolding it, and a right-click beside the text folding.
- A double-click on Present skipping a slide.
- Git listing the build folder of a project.
- The Vietnamese article template building with a warning.

## 0.11.0 — 2026-12-28

The Windows build gets an embedded agent terminal and can update itself.

### Downloads
- **Windows x64** — Extract the entire portable ZIP and run `FoliTeX/folitex.exe`. This experimental build is **unsigned**. Delete the folder to uninstall.
- **Arch Linux x86_64** — Install the package with `sudo pacman -U ./folitex-0.11.0-1-x86_64.pkg.tar.zst`.
- **Other Linux distributions and macOS** — See the [installation guide](https://github.com/aquistusfami/FoliTeX/blob/v0.11.0/docs/INSTALL.md).

Version 0.10.1 and earlier cannot update themselves. On Windows, replace them by hand this once.

### Added
- Embed the Agent terminal in Windows builds, with scrollback, text selection and a Stop
  button. The agent no longer needs a separate window.
- The Windows portable build can update itself from GitHub Releases. It checks once a day,
  which you can turn off in the Help menu, and installs only updates signed by the maintainer.

### Fixed
- A blank PDF and a busy processor core when a page was almost exactly as high as the view.
- The PDF losing its place, and showing a wrong page number, when its pane changed width.
- One undo after pasting whole lines also taking back the edit before it, with word wrap on.

## 0.10.1 — 2026-12-25

Security fixes for opening projects from other people. Everyone should update, above all on Windows.

### Downloads
- **Windows x64** — Extract the entire portable ZIP and run `FoliTeX/folitex.exe`. This experimental build is **unsigned**. Delete the folder to uninstall.
- **Arch Linux x86_64** — Install the package with `sudo pacman -U ./folitex-0.10.1-1-x86_64.pkg.tar.zst`.
- **Other Linux distributions and macOS** — See the [installation guide](https://github.com/aquistusfami/FoliTeX/blob/v0.10.1/docs/INSTALL.md).

After updating, the Git panel asks you to trust each repository once.

### Security
- The Git panel asks once per repository before it runs Git, which can start programs
  named in the repository's settings. ZIP import leaves out `.git`.
- Windows: tools such as `latexmk`, `git` and `kpsewhich` are no longer looked up in the
  current folder.
- Windows: a prompt for an agent installed as a `.cmd` file goes to the clipboard instead
  of through `cmd.exe`.
- Paths in a document no longer make FoliTeX contact another network server when the file
  is opened.

### Fixed
- Windows: stopping a build or closing FoliTeX also ends the compiler processes it started,
  such as `perl` and `pdflatex`.
- Windows: starting an agent opens its window. It used to run hidden.

## 0.10.0 — 2026-12-16

Edit LaTeX projects across files, compile Typst alongside LaTeX and review changes before saving.

![LaTeX source and PDF in FoliTeX](https://raw.githubusercontent.com/aquistusfami/FoliTeX/v0.10.0/docs/screenshot.png)

### Downloads
- **Windows x64** — Extract the entire portable ZIP and run `FoliTeX/folitex.exe`. This experimental build is **unsigned**. Delete the folder to uninstall.
- **Arch Linux x86_64** — Install the package with `sudo pacman -U ./folitex-0.10.0-1-x86_64.pkg.tar.zst`.
- **Other Linux distributions and macOS** — See the [build instructions](https://github.com/aquistusfami/FoliTeX/tree/v0.10.0#installing-on-linux-from-source).

Install TeX Live with latexmk for LaTeX or the Typst CLI for Typst. Compilers are separate downloads.


### Added
- Typst editing, heading outline, PDF builds and compiler diagnostics.
- Experimental two-person live editing of a single tab over loopback or an SSH tunnel.
- Git panel for inspecting diffs, staging files and committing locally (Ctrl+Alt+G).
- Search the local Zotero library and insert a BibTeX citation (Ctrl+Alt+C).
- Experimental Windows and macOS build jobs, a macOS app bundle and Terminal launcher.
- Local history with undoable checkpoint restoration and a diff for reviewing agent edits.
- Hunspell spelling checks (F9) and Overleaf ZIP import into a new workspace.
- Find in Files (Ctrl+Alt+F) and a Search tab with clickable results.
- Project outline grouped by source file, Find References (Shift+F12) and Rename Label
  (F2 in the editor). Renames stay open for review and undo in each affected tab.
- Go to definition (F12): from `\ref`/`\eqref`/`\autoref`/`\cref`/`\pageref` to the `\label`,
  from `\cite` and friends to the `.bib` entry; Alt+Left goes back.
- `% !TeX program = xelatex` (also `TS-program`, any case) picks the engine for that build;
  the status bar names it.
- Jump to source from the keyboard (Shift+F7, from the centre of the PDF view) and
  Focus PDF / editor (Ctrl+Alt+P).
- Build → Sync PDF after Build: forward SyncTeX to the cursor after each successful build
  (remembered between sessions).
- Build → Clean auxiliary files: `latexmk -c` in `.folitex-build/`, keeping the PDF.
- View → Selection toolbar: turns off the formatting bar shown above a mouse selection
  (on by default, remembered between sessions).

### Changed
- New look in both themes, after Inkdrop's clean style: cool grey side bar, white editor,
  slate-blue selection, one blue accent (Build, focus, SyncTeX band) and soft syntax hues.
  Panes sit flush, separated by hairlines; rows are taller. The build state (error count, or a
  green tick after a clean build) moves to the top bar. A Files | Outline switch at the top of
  the side bar and a side bar button in the top bar replace the activity bar.
- Forward SyncTeX places the target a third down the PDF view, scrolls horizontally when
  zoomed in, marks the line with a band that fades out, and waits for a reloading PDF instead
  of being dropped. The page box and session restore keep their old placement.
- Switching to a tab of another document shows that document's built PDF; F7 refuses to sync
  against a PDF that belongs to another document.
- Jumps to a problem, a line or a SyncTeX position centre the line when it was off screen.
- The status bar shows the build's elapsed time; after a failed build that left the old PDF,
  the PDF bar says "last good build". Error/warning counters are visible from the start.
- Problems list shows the line in its own column; icons follow the light theme.
- Buttons show a focus border when reached with Tab; push buttons no longer take focus on
  click, so clicking Build leaves the cursor in the editor.
- Icon-only buttons (explorer actions, panel controls, tab close, problem counters) have
  accessible names.
- Selection bar: Emphasis and Typewriter buttons read *e* and a monospace T.
- Chevrons are readable in the light theme.
- The window's minimum width is 640 px; the Problems filter hides when the panel is too narrow.

### Fixed
- F8 / Shift+F8 land on the problem's current line after lines above it were edited.
- Repeated F7 or Ctrl+click no longer lets an older SyncTeX result move the view back.
- The Output log no longer jumps to the bottom while you read earlier lines.
- Enter on a Problems row jumps to it; Escape in Problems, Output or the PDF view returns
  focus to the editor.

## 0.9.0 — 2026-11-16

### Added
- Agent panel (bottom panel, next to Output): runs Claude Code, Codex, Gemini CLI, Antigravity (`agy`) or OpenCode,
  whichever is installed, in the project folder. It uses an embedded terminal when built with
  the optional `qtermwidget`, and your own terminal otherwise.
- Ask agent (Ctrl+L, or **Ask** on the selection bar): asks the agent about the selected lines,
  named as `file lines a-b`.
- Fix with agent (right-click a problem, or Build → Fix problem with agent): sends the error,
  its location and the `latexmk` command that builds into `.folitex-build`.
- Open files are saved before a prompt is sent, so the agent reads what you see; text the
  agent changes is tinted until your next key press. Opening the Agent tab gives the
  panel at least 45 % of the editor column, so agent TUIs have room.
- Arch Linux package: `packaging/aur/PKGBUILD`.

### Changed
- `run.sh` also rebuilds after CMake was re-run (e.g. once `qtermwidget` is installed).
- Arch Linux CI installs `qtermwidget`, so it tests the embedded terminal; Debian CI tests
  the external-terminal build.

## 0.8.3 — 2026-11-16

First published release with the 0.8.2 changes (see 0.8.2 in CHANGELOG.md); the v0.8.2 tag
was never released because its CI run failed on Arch Linux.

### Fixed
- Arch Linux install instructions (and CI) add `texlive-xetex` and `texlive-fontsrecommended`,
  so XeLaTeX builds find their format and the Latin Modern OpenType fonts.

## 0.8.2 — 2026-11-15

### Added
- Help menu: Keyboard shortcuts (opens the command palette) and About FoliTeX.
- A tab whose file changed on disk while it holds unsaved edits is marked "· changed on disk"
  until a save or reload settles it.
- Building, SyncTeX and completion from an `\input`/`\include`/`\subfile`'d file without a
  `% !TeX root` comment use the document that includes it (searched up to 4 parent folders).

### Changed
- The build result and the disk-conflict message stay in the status bar instead of vanishing
  on the next cursor move.
- "Unsaved changes" names the file and shows its tab; closing during a build asks to stop it
  instead of refusing.
- One name and one case per command: sentence case everywhere, "Open file…" (was "Open TeX or
  PDF…"), "Focus" (was "Distraction free").
- Syntax colours are muted to sit with the teal interface, in both themes. Hint text
  (placeholders, palette shortcuts, tab hints) meets 4.5:1; palette match highlights follow
  the light theme.
- Dialogs match the window: bordered buttons with a filled default, visible checkboxes, roomier
  Settings. The engine box no longer shifts when Build becomes Stop.

### Fixed
- Completion in editor now ignores LaTeX comments when scanning macros, environments, labels, and packages.
- Brackets no longer auto-close after an odd number of escaping backslashes.
- Reject mixed line endings on open to preserve byte integrity and avoid mass newline churn on save.
- Prevent Save As to a path currently open in another tab, and track canonical file paths to avoid duplicate tabs for symlinks.
- Guard against zero-page PDFs in the renderer.
- Fix PDF backward search starting position and clear search highlights on empty query.
- Maintain editor cursor position and selection when an editor search has no match.
- Distinguish build failure from success in the Problems panel empty state so a failed build never misleadingly reports "No problems".
- Automatically resolve and save unsaved `.bib` and `.sty` auxiliary tabs when initiating a build from the root `.tex` document.
- Fix bottom panel maximize and restore so expanding the panel uncollapses it properly and restoring brings back the editor tabs and splitter proportion.
- Keep bottom panel maximize and close controls visible across all panel tabs (Problems and Output), while scoping problems-specific controls (filter and collapse all) to the Problems tab.
- Watch parent directories of source files so files deleted and subsequently recreated on disk are automatically re-detected and reloaded.
- Light theme: the command palette and the selection bar kept their dark backgrounds under
  dark text; disabled explorer icons looked enabled. A test now fails on any source colour the
  light theme does not map.

- An "Unsaved changes" dialog dismissed without choosing a button saved the file; only Save
  saves now.
- A window narrower than about 800 px hid the Output tab behind the problems filter and clipped
  the PDF placeholder text.

### Changed (continued)
- Opening a source shows the PDF of its last build when one exists; a failed build shows it too
  when the pane is empty.
- Find bar: drawn icons instead of text glyphs, "2 results" before a match is current,
  "Replace all" spelled out.
- The palette says "No matching results"; a failed save names the path; zoom and find buttons
  have accessible names.

## 0.8.1 — 2026-11-11

### Fixed
- Multi-folder projects using `\include{dir/file}` failed with "I can't write on file"
  because `latexmk -file-line-error -outdir=.folitex-build` did not create missing subdirectories.
  `BuildRunner` now mirrors the project's subdirectory tree into `.folitex-build/` before invoking `latexmk`.

### Added
- `--build` and `--quit-on-build` command-line options for running builds directly and for headless testing.

## 0.8.0 — 2026-11-10

### Added
- Explorer file operations, as in VS Code: New File / New Folder (buttons on the root row
  or right-click), inline Rename (F2, the name selected without its extension), Delete
  (Del, to the trash after asking), Copy Path, Copy Relative Path, Reveal in File Manager,
  Collapse Folders. Open tabs follow renamed files and folders; tabs of deleted files close
  unless they hold unsaved edits. A new file opens once named.
- The explorer also lists images (`.png`, `.jpg`, `.svg`, `.eps`), `.txt` and `.md`;
  images open in the system viewer.

- Command palette (Ctrl+K or Ctrl+Shift+P) over every menu command, quick open (Ctrl+P) for
  files and sections, Back/Forward through earlier cursor positions (Alt+Left/Right and buttons
  by the tabs), distraction-free mode (Ctrl+Alt+Z) and a formatting bar above mouse selections.
- Build button labelled "Build"/"Stop", failures shown in red; dark PDF pages; zoom percentage;
  quieter brace colours; cursor position and line ending at the right of the status bar.

### Changed
- The Problems panel is open at start (empty list explains what appears and offers Build), the
  menu bar has a Focus button (Esc leaves focus mode), the palette dims the window and marks the
  matched letters, and "Name · Key" tooltips show the key as a chip. The saved "hide menu bar"
  choice is reset once (setting renamed), so the menu bar shows again until you hide it.
- Look matched to the interface design: JetBrains Mono at 10.5 pt with ~1.55 em lines, fold
  markers left of the line numbers and the current-line band through the gutter, commands
  coloured while their arguments stay plain (\section bold), × on tabs only under the pointer,
  no underlined menu mnemonics, the Problems actions shown only once there are problems, and a
  page counter that reads "1 / 12". The editor font saved before is reset once (setting renamed).
- Empty and idle states tell the truth: Problems says "No problems yet" until a build has run
  (and names the build time after one), the panel shrinks to its Problems | Output strip when
  there is nothing to report and opens on a failed build or a click, the PDF bar shows only
  "No PDF" until a document loads, and an empty Untitled tab offers Open Folder, Open File, New
  from Template, the command palette and recent files. The zoom percentage can be typed.
  Light theme fixes for empty-state and focus-mode text; keyboard focus is outlined in the
  Explorer and Problems lists.
- Open folder moves from Ctrl+K Ctrl+O to Ctrl+Alt+O and Unfold all from Ctrl+K Ctrl+J to
  Ctrl+Alt+], so Ctrl+K can open the command palette.

## 0.7.0 — 2026-11-08

### Added
- Session restore: open files, cursor positions and the PDF come back on the next start
  (files given on the command line replace them). File → Open Recent lists files and folders.
- Build → Build on Save: Ctrl+S also builds.
- Build → Word Count runs `texcount -inc` on the root and shows its report.
- Present PDF (Shift+F5): full-screen slides from the page in view; arrows, Space, clicks
  and the wheel step pages, Esc ends. The pages before and after are rendered ahead, so
  stepping never shows a blank page.
- Hover previews: formulas render in the background through pdfLaTeX with the preamble's
  math packages and macros; `\includegraphics` shows the figure (PDF figures through
  `pdftocairo`), found through `\graphicspath` like the build. Previews are drawn at the
  screen's pixel density, so they stay sharp at fractional scaling.
- Code folding for `\begin…\end` environments and sectioning commands: click the arrow
  beside the line number, or Ctrl+Shift+[ / Ctrl+Shift+] / Ctrl+K Ctrl+J (unfold all).
  Folded lines show a ⋯ badge and open again when the cursor moves into them.
- Settings (Ctrl+,): editor font and size, dark or light theme (after a restart),
  engine, build on save, word wrap. Ctrl+wheel resizes the editor text; the font and the
  engine are remembered.
- File → New from Template: article, Vietnamese article, report, beamer and letter, plus
  your own `.tex` files in `~/.config/Folitex/FoliTeX/templates/` (U+2022 `•` marks a
  placeholder that Tab jumps to).
- Richer syntax colours, after VS Code's LaTeX Workshop, Overleaf and TeXstudio:
  `\begin`/`\end`/`\item`/sectioning as keywords, environment names, bold section titles,
  label/ref/cite/file keys, maths (inline, display and math environments, with `\text{}`
  kept as text), brackets coloured by nesting depth, `&` `~` `\\`, italic comments, and
  verbatim/listings left raw. A blank line resets bracket depth, so an unbalanced `{`
  recolours only its paragraph (32 ms instead of 390 ms in a 20,000-line file).

### Fixed
- Ctrl+S (and any other shortcut) no longer hides a menu bar revealed with Alt; only
  choosing a menu item does.
- F5, or saving with Build on Save, in a `.bib`, `.sty` or other non-TeX file builds the
  document built last instead of running `latexmk` on that file.

### Changed
- `\ref` and `\cite` completion cover the whole project: files reached through
  `\input`/`\include`/`\subfile` from the root, and the bibliographies it names.

## 0.6.1 — 2026-11-07

### Fixed
- Jump to Source (Ctrl+click in the PDF) on beamer slides lands on the clicked word instead
  of `\end{frame}`: SyncTeX reports one line for a whole frame, so FoliTeX now finds the
  clicked word, scored by its neighbours, inside that frame. Elsewhere it still uses the
  SyncTeX line.

## 0.6.0 — 2026-11-07

### Changed
- The app is now called **FoliTeX** (window title, launcher, docs). The command stays
  `folitex`; settings move once from `~/.config/Folitex/Folitex.conf` to `FoliTeX.conf`.
- Builds are up to 2.5× faster on documents with images: FoliTeX asks for light PDF
  compression (`-usepretex`, level 1 instead of 9). A report with ten RGBA screenshots:
  cold build 5.9 → 2.3 s, rebuild after an edit 3.0 → 1.2 s; the PDF is ~12 % larger
  (`research/build-speed-2026-11-07/`).

### Added
- Shift+Enter in a list starts the next `\item` (or `\task`) at the same indentation,
  also from a continuation line; elsewhere it is a plain newline instead of a U+2028 break.
- Ctrl+' puts LaTeX quotes `…' around the selection or cursor; pressed twice it gives ``…''.

### Fixed
- Pressing F5 again without changes cleared the Problems panel: latexmk does nothing and
  keeps its log, which was ignored as "old". The latest log is now always read.
- An error raised while a package loads (e.g. a bad `geometry` option) pointed at the system
  `.sty` and F8 opened it; it now lands on the project file that loaded the package.
- After a failed build the PDF view kept the previous PDF although LaTeX had written a new
  one; it now shows it.
- Shift+Enter counted `\begin`/`\end` inside comments, so `% \end{itemize}` stopped it.
- Stopping a build reported "Build failed" and opened the panel; it now says "Build stopped".
- Squiggles from the last build no longer appear on a file changed on disk since then.
- With word wrap on, Ctrl+Z could get stuck after Tab or Enter: it undid an invisible
  indentation-format step, which was immediately re-added and wiped the redo history.
  Undo and redo now skip those steps together with the text change they belong to.

## 0.5.0 — 2026-11-07

### Added
- Problems panel (next to Output, under the editor): errors from `-file-line-error`,
  LaTeX/package warnings and over/underfull boxes, grouped by file. Clicking one or F8 /
  Shift+F8 opens the file at the line; editors show squiggles with the message on hover;
  the status bar counts errors and warnings. Logs are no longer folded at 79 characters.
  The panel looks like VS Code's: pill tabs, a filter box, Collapse All, Maximize and Close.
- View → Menu Bar hides the File / Edit / … menu bar (remembered between sessions); a lone
  Alt then shows it until an item is used or Alt is pressed again, like VS Code's
  `menuBarVisibility: toggle`.

### Changed
- Five seconds after scrolling or zooming stops, the PDF view drops cached pages more than
  two pages away and tiles of old zoom levels. Scrolling a 15-page image-heavy PDF and
  pausing: cache 20.1 → 5.4 MiB, RSS 84.6 → 69.8 MiB; the visible page is not re-rendered.
- Editor tabs are pills, like the panel's: the active tab gets a rounded light background
  instead of an underline; × and the file icon sit closer together.
- The panel header and Problems list share the editor background.

### Fixed
- The first tab showed no × until hovered.

## 0.4.0 — 2026-11-07

### Added
- Package-aware completion: curated commands and environments for about 45 common
  packages (hyperref, siunitx, tikz, pgfplots, listings, mathtools, beamer, …), offered only
  when an open document loads them; other packages contribute the `\newcommand`-style
  definitions of their `.sty` files.
- File-type icons in the style of VS Code's Seti theme, in the explorer and on editor
  tabs; chevrons instead of triangles; a bold root folder row that collapses the tree.
- Tab indents and Shift+Tab outdents every selected line (one undo step each); Shift+Tab
  also outdents the current line. Tab without a selection pads to the next 4-column stop.
- Word wrap keeps the indentation: wrapped lines continue under the first non-blank
  character of their line, as with VS Code's `wrappingIndent: same`.
- GitHub Actions: build and tests on Debian 13 and Arch Linux for every push and pull
  request; pushing a `vX.Y.Z` tag publishes a release with its changelog section.

### Changed
- Side bar, editor, build log and PDF are separate rounded panels on a darker
  background, as in VS Code 1.145. The build log (Ctrl+J) opens under the editor only.
- Muted dark colour scheme (Dark Modern with custom workbench colours): darker side
  bar, flat tabs with an underline for the active one, thinner scroll bars.
- Editor tabs behave like VS Code with `tabActionLocation: left`: × left of the icon, only on
  the active or hovered tab, ● for unsaved changes (× on hover); the active tab has a light
  background and underline; faint separators. Crowded tabs keep their names and scroll sideways with the wheel or
  touchpad, without arrow buttons.
- Tabs with the same file name show their distinguishing folder, dimmed, after the name.

### Fixed
- Completion stays fast in large documents: sources over 5,000 lines are rescanned when
  typing pauses instead of on every key (50,000 lines: ~10 ms → under 1 ms per key).
- The first `\usepackage{` no longer stalls: TeX Live's package list loads in the background
  at start-up (+2.4 MiB RSS), and opening the full list takes 2 ms instead of ~50 ms.
- The compiler selector and build button sat on a black block; the tab area now paints
  its own background.
- Collapsing the root folder row moved it to the middle of the side bar; it stays put.
- Scroll bar colours were read as `#AARRGGBB` and looked olive; they use `rgba()` now.
- The editor find widget overflowed a half-width editor with wider fonts; it now shrinks
  to fit, up to 480 px.

## 0.3.0 — 2026-11-07

### Added
- Search in the PDF: Ctrl+F while the PDF has focus opens a find bar above the pages
  (Case sensitive, Whole words, Enter / Shift+Enter, "3 of 12", all matches highlighted).
- VS Code-style find widget over the editor (Ctrl+F, Ctrl+H): match case, whole word,
  match counter, Replace and Replace All (one undo step); Escape closes it.
- TeXstudio's default insert shortcuts: `\emph` Ctrl+Shift+E, `\texttt` Ctrl+Shift+T,
  `\textsc` Ctrl+Shift+C, `\textsf` Ctrl+Shift+A, `\\` Ctrl+Enter, `equation` Ctrl+Shift+N,
  `_{}` Ctrl+Shift+D, `^{}` Ctrl+Shift+U, `\frac` Alt+Shift+F, `\dfrac` Ctrl+Shift+F,
  `\sqrt` Ctrl+Shift+Q, `\left` / `\right` Ctrl+Shift+L / R; plus `\underline` Ctrl+U.

### Changed
- Open folder moves to Ctrl+K Ctrl+O and Ctrl+Enter now inserts `\\`, as in TeXstudio;
  Source → PDF stays on F7.
- Touchpad scrolling keeps gliding after a flick (kinetic scrolling) on Wayland and
  other systems without built-in inertia, in both the editor and the PDF view.
### Fixed
- After zooming or scrolling an image-heavy PDF, about 20 MiB of freed memory was not
  returned to the system (glibc mmap threshold); now fixed (`research/ram-2026-11-06/`).
- On Wayland, mouse wheel notches scrolled only 15 px: Qt sends a small pixel delta
  with each notch, which was mistaken for touchpad input. Notches now scroll 72 px in
  the editor and 120 px in the PDF view.

### Changed (scrolling)
- Touchpad movement in the PDF view is doubled.
- The PDF text test is skipped on systems without any installed font.
- README: verified Linux install steps, supported distributions and troubleshooting.

## 0.2.0 — 2026-11-06

First public release, renamed from TeXLite to Folitex.

### Added
- Context-aware completion: ~300 commands with snippet placeholders, environments with
  automatic `\end`, `\ref` labels, `\cite` keys from nearby `.bib` files, user
  `\newcommand`s, package and class names from TeX Live.
- TeXstudio-style shortcuts (F5/F6 build, F7 view, Ctrl+B/I, Ctrl+E, Alt+Return …).
- Editor aids: line numbers, current-line highlight, bracket matching, auto-closing
  brackets, auto-indent, word wrap (Alt+Z).
- Outline panel and workspace folder with a file tree.
- Silent reload of files changed by other programs (including AI agents) when the tab
  has no unsaved edits; the change can be undone.
- PDF interaction: text selection and copy, clickable links, Ctrl+click inverse search,
  right-click menu, zoom shortcuts and a PDF toolbar.
- Desktop entry and icon; `cmake --install` puts the app in the launcher.

### Changed
- VS Code "Dark Modern"-inspired interface: activity bar, menu bar, status bar, run button.
- PDF rendering uses whole pages or 1024 px tiles instead of 512 px tiles, and zoom
  re-renders once after the gesture ends. On an image-heavy page: 5.0 s → 0.69 s;
  six zoom steps: 11.0 s → 0.83 s (`research/pdf-render-2026-11-06/`).
- User interface and documentation are in English.
- Build output moved from `.texlite-build/` to `.folitex-build/`; settings move from
  `~/.config/TeXLite/` to `~/.config/Folitex/` automatically on first start.

## 0.1.0 — prototype (as TeXLite)

Native editor and tiled PDF viewer built after analysing TeXstudio 4.9.9: tabs,
`latexmk` builds with process-group cancellation, two-way SyncTeX, atomic UTF-8 saving,
DPI-aware background rendering with a bounded cache, pixel-smooth scrolling.
Measurements are in `docs/BENCHMARK.md`.
