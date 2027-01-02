# User guide

Open a `.tex` file, press **F5** to build, and the PDF appears on the right. Settings
(workspace folder, open files, recent files, font, theme, engine, word wrap, build on save) are stored in `~/.config/Folitex/` on Linux.
FoliTeX remembers menu bar visibility on Linux and macOS.

## Features

### Editor

- Tabs, UTF-8 sources, LaTeX syntax highlighting (keywords, environment names, section
  titles, labels and citations, maths, brackets by nesting depth, verbatim left raw),
  line numbers, bracket matching, auto-closing `{}` `[]` `()`, indentation kept on Enter.
- Context-aware completion (Ctrl+Space, or automatically while typing):
  ~300 LaTeX/amsmath commands with snippet placeholders (Tab jumps to the next one),
  environments with automatic `\end{…}`, `\ref` labels and `\cite` keys from the whole
  project (followed through `\input`/`\include` from the root, bibliographies named by
  `\addbibresource`/`\bibliography`), your own `\newcommand`s, package/class names from the installed TeX Live, and
  the commands of the packages you load (curated for ~45 common packages, read from the
  `.sty` for the rest).
- Pairs close themselves: brackets, `$…$`, `\(…\)`, `\[…\]`, `\left(…\right)`. Typing the closing
  half steps over it, and typing a bracket, `$` or `"` with text selected puts it around the text.
- Enter after `\begin{…}` writes the missing `\end{…}`. Ctrl+E with text selected wraps it in an
  environment (selected lines become the items of a list), and Insert → Change environment…
  renames both ends at once.
- Lists: Enter at the end of an item starts the next `\item`; on an empty item it leaves the
  list. Shift+Enter breaks the line inside the item. Tab moves the whole item into a list under the
  one above, Shift+Tab moves it back out. Lists in Typst (`-`, `+`, `1.`) go on with Enter too.
- Tables, matrices and `align`: Shift+Enter ends the row and starts the next one, Tab and
  Shift+Tab go from cell to cell, and Tab in the last cell starts a row. Ctrl+Shift+J lines the
  columns up. Ctrl+T starts a new table.
- Ctrl+Shift+V pastes as LaTeX: spreadsheet or CSV cells become a table, or rows of the table you are in, and in other text
  characters such as `%`, `&` and `_` are escaped.
- Paste or drop a picture, or use Insert → Picture…, to add it to the project's `figures/` folder with a `figure` around it.
  `\includegraphics{`, `\input{` and `\addbibresource{` suggest the project's files.
- F12 opens the definition of the label, citation, command, theorem environment or `\input` file
  under the cursor.
- Hover a formula (`$…$`, `\[…\]`, `align`, …) or an `\includegraphics` to preview it;
  formulas render in the background with your preamble's math packages and macros.
- Fold environments and sections from the gutter (the arrows appear under the pointer) or with Ctrl+Shift+[ / Ctrl+Shift+].
- Settings (Ctrl+,) for the editor font, a light or dark theme, engine and build on save;
  Ctrl+wheel resizes the editor text. File → New from Template starts an article,
  report, beamer deck or letter, or one of your own templates.
- Word wrap (Alt+Z or right-click → Word Wrap); wrapped lines stay aligned with their
  line's indentation.
- Find and replace in a row above the text (Ctrl+F, Ctrl+H): match case, whole word,
  match counter, Replace All as one undo step.
- Tab / Shift+Tab indent and outdent the selected lines; TeXstudio's insert shortcuts
  (`\textbf` Ctrl+B, `\emph` Ctrl+Shift+E, `\frac` Alt+Shift+F, …) plus `\underline` Ctrl+U.
- Files edited by another program — another editor or an AI coding agent — reload
  silently while the tab has no unsaved edits; the cursor stays put, the changed text is
  tinted until your next key press and Ctrl+Z undoes the change. Unsaved edits are never
  overwritten.
- Safe saving: atomic writes, BOM / NBSP / CRLF preserved, invalid UTF-8 refused.
- The open files, cursors and PDF come back on the next start; File → Open Recent.

### Local history and review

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

### Spelling and imports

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

### Build and preview

- One-key asynchronous builds through `latexmk` with pdfLaTeX, LuaLaTeX or XeLaTeX;
  `% !TeX root = …` for multi-file projects and `% !TeX program = …` (`TS-program`) to
  select the engine per document; output goes to `.folitex-build/`.
  Build → Build on save rebuilds on every Ctrl+S (in a `.bib` or `.sty` it rebuilds the
  last document); Build → Sync PDF after build runs forward SyncTeX automatically after each
  successful build; Build → Clean auxiliary files clears `.aux`/`.log` in `.folitex-build/`
  while keeping the PDF; Edit → Word count runs `texcount`.
- Two-way SyncTeX: F7 jumps from the source to the PDF, Shift+F7 or Ctrl+click in the PDF
  jumps back, and Ctrl+Alt+P switches focus between the editor and the PDF.
- Problems panel after each build: errors with file and line, LaTeX and package warnings,
  over/underfull boxes. Click one (or F8 / Shift+F8) to jump there; the lines get red or
  yellow squiggles with the message on hover, and the footer counts them.
- PDF viewer: continuous pages, text search (Ctrl+F in the PDF), select and copy text,
  clickable links, zoom, page jump, automatic reload after each build, right-click menu
  with Jump to source. On beamer slides Jump to source lands on the clicked word.
- File → Save PDF as… copies the PDF out of the build folder, to send or print.
- Present the PDF full screen (Shift+F5) from the page in view: arrows, Space, clicks or
  the wheel change slides, a number and Enter go to a slide, B shows a black screen; Esc or
  right-click → End presentation ends.
- The bar above the PDF names the file. A document of another project that has no PDF yet
  shows none, until you build it.
- Background rendering at the display's native pixel density with a bounded image
  cache; image-heavy pages render in a single Poppler call (≈7× faster than small tiles).

### Typst

![Typst source and its rendered equations and table in the light theme](typst.png)

Install the optional `typst` CLI on your PATH. Open a `.typ` file or choose File → New Typst document.
Use `=` headings for the outline, type `#` for snippets and press F5 to compile.
FoliTeX builds the current file as the entry point and previews `.folitex-build/name.typ.pdf`.
Save included files before building the entry point. Check Problems for compiler errors.
SyncTeX and LaTeX project navigation are unavailable in Typst mode.

### Live editing for two people (experimental)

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

### Git and Zotero

- View → Git opens the repository for the workspace, or the current file's folder if no workspace is open. Save before staging. Select a file to see its diff, stage or unstage the whole file, then commit all staged changes locally. A file can appear in both groups. Use Refresh after external Git operations. Git needs to be on PATH. The panel asks once before it uses a repository, because Git can run programs that a repository's settings name. Choose **Trust repository** only if you know where it came from.
- Insert → Cite from Zotero searches up to 50 matching works in your local personal library. Open Zotero and enable [local API access](https://www.zotero.org/support/dev/web_api/v3/local_api) in Settings → Advanced. Search by title or author, choose the work and select the project's BibTeX file. FoliTeX inserts the citation and appends the BibTeX entry in separate tabs. Save both tabs. A new bibliography starts as an empty file on disk and needs to be linked in your document.
- An identical entry is reused. A different entry with the same key in the selected file stops the insertion. This is a one-time import. Changes in Zotero do not update previously imported entries.

### Markdown

Open a `.md` or `.markdown` file to read it as a formatted page.

- Ctrl+E or the **Read | Split | Edit** switch goes between the page and its source, at the
  same place. **Split** shows both; the page follows as you type and scroll. FoliTeX
  remembers the choice. The PDF pane makes room when it is empty or in Split.
- The page shows headings, lists, tasks, tables, quotes, GitHub callouts such as
  `> [!NOTE]`, code and pictures. Comments, strings, numbers and common keywords of well-known
  languages are coloured.
- Formulas in `$…$`, `$$…$$`, `\(…\)` and `\[…\]` need pdfLaTeX and `pdftocairo`. Without
  them, or when a formula has an error, the page shows its source.
- The page loads nothing from the internet. A picture with a web address shows its
  description instead. Web links open in your browser, and links to files open in FoliTeX.
- Most HTML is left out and only its text is shown. Files of a million characters or more
  open as source.

**File → Export Markdown** writes the page to a file, always in light colours:

- **PDF**: A4 with page numbers, links and text you can select.
- **HTML**: one file with its formulas and the pictures on your computer inside, so you can send it or put it on any web
  server. It fits phones and prints well. Pictures from the web stay links.

Formulas need `pdflatex`; without it they stay as source, and the status bar says so.

Point at a code block or a diagram on the page to copy its source with the button in its corner. Blocks
marked `mermaid` are drawn as diagrams, in the colours GitHub gives them, when
[mmdr](https://github.com/1jehuang/mermaid-rs-renderer) is installed
(on Arch `yay -S mmdr-bin`, elsewhere `cargo install mermaid-rs-renderer`); otherwise you see their source.

While you write:

- Type `/` on an empty line for headings, lists, tables, code, formulas, callouts and more.
- Enter continues a list, a task list or a quotation, and on an empty one ends it. Tab and
  Shift+Tab move an item with all it holds under the one above or back out. Numbers follow.
- In a table, Tab and Shift+Tab go from cell to cell and line the columns up. Enter goes down a
  row, Shift+Enter adds one. Right-click → **Table** adds, deletes and aligns rows and columns.
- Enter after three backticks writes the closing fence; the language is suggested as you type. So are
  the names after `> [!` and the project's files in `[…](…)`.
- `[[` suggests the project's other Markdown files and writes a link with the title of the one you
  choose. `:` and two letters suggest emoji; `:tada:` also shows as 🎉 on the page.
- Type `*`, `_`, `~`, `$` or a backtick over selected words to put it around them, or paste a web
  address over them to make a link. The selection bar has the rest.
- Lines wrap (Alt+Z turns it off for Markdown alone), and Ctrl+/ makes an HTML comment.

### Coding agents

- The Agent tab of the bottom panel runs the coding agent you already use — Claude Code,
  Codex, Gemini CLI, Antigravity (`agy`) or OpenCode — in the project folder, in an
  embedded terminal. Nothing to configure: FoliTeX finds the installed CLIs, and each uses
  its own sign-in, permissions and history.
- Ctrl+L (or **Ask** on the selection bar) asks the agent about the selected lines.
- Right-click a build problem → **Fix with agent** sends the error, its location and the
  build command, like Overleaf's Error Assist; the agent's edits appear in the editor.
- Open files are saved before a prompt is sent, so the agent reads what you see.
- On Windows, **Start** opens the embedded Agent terminal in builds with libvterm.
  **Stop** closes the session and its child processes. **Open in terminal** opens
  a separate window. Scroll with the mouse wheel or Shift+PgUp/PgDn; drag to select, then
  copy with Ctrl+C (Ctrl+Shift+C copies the visible screen when nothing is selected).
  An agent installed as a `.cmd` file (npm does this) starts
  without the prompt; FoliTeX puts it on the clipboard for you to paste.

### Workspace and interface

- Open a folder as a workspace (Ctrl+Alt+O) to browse TeX/BibTeX/PDF/image files, with
  file-type icons and a collapsible root folder. **+** creates files and folders. Create, rename (F2), delete (Del, to the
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
  name the folder when two files share a name (a single file has no tab row; the title shows
  its name and unsaved changes). A button at the end lists all tabs once they no longer fit;
  right-click a tab to close it or the others, or to copy its path. The bottom panel (Ctrl+J) sits under the editor.
- **View → Terminal** starts your shell the first time you open the tab. It uses the
  workspace, the root document's folder or your home folder, in that order. Switching
  tabs or hiding the panel keeps the shell running. **Restart** uses the current project.
  **Open in terminal** opens a separate window. On builds without an embedded terminal,
  use that button to start a shell.
- On Windows, the menu row appears directly below the window title bar at startup. Press Alt on its own
  to hide or show them for the current session. While in Focus, Alt reveals just the menus.
- On other platforms, the menus are the row at the top. View → Menu bar turns it off;
  the **⋯** button above the editor opens the menus while the row is hidden.

## Keyboard shortcuts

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
| Alt+Shift+F / Alt+Shift+D / Ctrl+Shift+Q | `\frac{}{}` / `\dfrac{}{}` / `\sqrt{}` |
| Ctrl+Shift+L / Ctrl+Shift+R | `\left` / `\right` |
| Ctrl+Shift+I / Ctrl+E | `\item` / insert an environment, or wrap the selection in one |
| Enter / Shift+Enter | At the end of an `\item`: next item / new line. Shift+Enter in a table or matrix: next row |
| Alt+Return | Close the last open environment or brace |
| Tab / Shift+Tab | Next / previous table cell; nest / unnest a list item; indent / outdent the selected lines |
| Ctrl+T / Ctrl+Shift+J | New table / align its columns |
| Ctrl+Shift+V | Paste as LaTeX |
| Alt+Up / Alt+Down | Move the line or the selected lines |
| Ctrl+D / Ctrl+Shift+K | Duplicate / delete the line |
| Alt+J | Select the word, then add the next place with it: type at all of them (Esc leaves one) |
| Ctrl+Alt+Up / Ctrl+Alt+Down, Alt+click | Add a cursor above / below / where you click |
| Ctrl+/ | Toggle comment |
| Ctrl+Shift+[ / Ctrl+Shift+] / Ctrl+Alt+] | Fold / unfold at the cursor / unfold all |
| Ctrl+, | Settings |
| Ctrl+wheel in the editor | Larger / smaller editor text |
| Alt+Z | Toggle word wrap |
| Ctrl+F / F3 / Shift+F3 / Ctrl+G | Find (in the PDF when it has focus) / next / previous / go to line |
| Ctrl+Alt+G | Open or refresh Git |
| Ctrl+Alt+C | Cite from Zotero |
| Ctrl+Shift+F | Find in Files (also Ctrl+Alt+F) |
| Ctrl+Alt+S / Ctrl+Alt+H | Create checkpoint / local history |
| Ctrl+Alt+D | Review agent changes in this tab |
| F9 | Check spelling |
| F12 / Shift+F12 / F2 in the editor | Go to definition / find label references / rename label |
| Ctrl+H or Ctrl+R | Replace, Replace All in the current file |
| Ctrl+N / Ctrl+O / Ctrl+S / Ctrl+Shift+S / Ctrl+W | New / open / save / save as / close |
| Ctrl+Alt+O | Open a workspace folder |
| Ctrl+K or Ctrl+Shift+P / Ctrl+P | Command palette (every menu command) / quick open (files and sections) |
| Alt+Left / Alt+Right | Go back / forward through earlier cursor positions; in the PDF, Alt+Left goes back after a link or a page number |
| Ctrl+Alt+Z | Distraction-free mode: only the editor (press again to restore) |
| Ctrl+PgDown / Ctrl+PgUp | Next / previous tab |
| Ctrl+= / Ctrl+- / Ctrl+0 | In the editor: larger / smaller / normal text. In the PDF: zoom in / out / fit width |
| Shift+F5 | Present the PDF full screen from the current page (Esc ends) |
| Ctrl+\ / Ctrl+J / Ctrl+Shift+O | Toggle PDF / bottom panel (Problems, Output, Agent, Terminal, Search, Git) / side bar |
| Ctrl+\` | Focus the Terminal tab. Press again in the shell to hide the panel and return to the editor. |
| Ctrl+E | In a Markdown file: switch between the page and its source |
| Ctrl+Alt+P | Switch keyboard focus between the editor and the PDF |
| Ctrl+L | Ask the coding agent about the selected lines |
| View → Menu bar, or Alt | Windows: hide or show the menus for this session. Elsewhere, a lone Alt temporarily shows a hidden menu row. |

In the PDF, drag to select text, double-click to select a word, Ctrl+C to copy and
click links to follow them. Right-click for Jump to source, Copy, Back, zoom and Open in
external viewer. Type a page number in the PDF bar and press Enter to go there.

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

### Updating the Windows portable app

FoliTeX asks GitHub once a day whether a newer stable release exists. The footer and the
**Help** menu say so when there is one. **Help → Check for updates daily** turns this off, and
**Help → Check for updates…** checks at any time. Builds from source have no updater.

1. Choose **Help → Update to FoliTeX X.Y.Z…**, then **Update**. FoliTeX checks the
   maintainer's signature before it downloads and unpacks the new version.
2. Choose **Restart to update** and save open edits if asked.

If the new version does not start, the previous one is put back. Otherwise FoliTeX deletes the
previous version after running for a minute.

- Keep the app in its own folder on a local NTFS drive, and your projects elsewhere. An update
  stops if the FoliTeX folder has changed or extra files.
- Only you and the administrators may have write access to the folder that contains FoliTeX.
  A folder in your user profile works; `C:\FoliTeX` usually does not.
- If the power fails during the restart, the FoliTeX folder may be missing. Move
  `.folitex-update-…\previous` from beside it back to its old place and rename it.
- Version 0.10.1 and earlier have no updater. Replace them by hand once.
