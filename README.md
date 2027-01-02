# FoliTeX

[![CI](https://github.com/aquistusfami/FoliTeX/actions/workflows/ci.yml/badge.svg)](https://github.com/aquistusfami/FoliTeX/actions/workflows/ci.yml)
[![Latest release](https://img.shields.io/github/v/release/aquistusfami/FoliTeX)](https://github.com/aquistusfami/FoliTeX/releases/latest)
[![License: GPL-3.0-only](https://img.shields.io/badge/license-GPL--3.0--only-blue)](LICENSE)

FoliTeX is a native **LaTeX and Typst editor** with a built-in PDF viewer.
Open a project, press **F5** to build and read the result beside your source.
It needs no account and no cloud service.

![LaTeX in the dark theme with the compiled equations beside the source](docs/screenshot.png)

## Highlights

- **Build and preview** with pdfLaTeX, LuaLaTeX, XeLaTeX or Typst. Errors link to their
  line, and SyncTeX jumps between LaTeX source and PDF.
- **Completion** for commands, labels, citations and your own macros across the project.
- **Less typing**: closing brackets and `\end{…}`, the next `\item` on Enter, Tab between
  table cells, a table dialog, and pictures or spreadsheet cells pasted as LaTeX.
- **Formula and figure previews** when you hover over them in the source.
- **Project tools**: outline, Find in Files, label rename, Git, Zotero citations, spelling
  checks and Overleaf ZIP import.
- **Comfortable reading**: a PDF opens where you left it, with dark pages, search and a
  presentation mode.
- **Safe files**: atomic saves, local history, and no overwriting of unsaved edits.
- **Coding agents**: run Claude Code, Codex, Gemini CLI and others in the project folder,
  then review what they changed.

The [user guide](docs/USER-GUIDE.md) covers every feature, shortcut and known limitation.

## Install

| Platform | How |
|---|---|
| Arch Linux | Install the package from the [latest release](https://github.com/aquistusfami/FoliTeX/releases/latest) with `pacman -U` |
| Debian 13, Ubuntu 25.04 and newer | [Build from source](docs/INSTALL.md#installing-on-linux-from-source) |
| Windows x64 (experimental, unsigned) | Extract the portable ZIP from the [latest release](https://github.com/aquistusfami/FoliTeX/releases/latest). It can then update itself |
| macOS (experimental) | [Build from source](docs/INSTALL.md#macos-experimental) |

Compilers are separate: install TeX Live with `latexmk` for LaTeX, or the `typst` CLI for
Typst. See the [installation guide](docs/INSTALL.md) for packages and troubleshooting.

## Quick start

1. Open a `.tex` or `.typ` file, or a project folder with Ctrl+Alt+O.
2. Press **F5** to build. The PDF opens on the right.
3. In a LaTeX document, press **F7** to find the cursor's place in the PDF. Ctrl+click
   the PDF to go back to the source.

## Documentation

- [User guide](docs/USER-GUIDE.md) and [installation guide](docs/INSTALL.md)
- [Changelog](CHANGELOG.md)
- [Architecture](docs/ARCHITECTURE.md) and [release process](docs/RELEASING.md)
- [Research](docs/REA-ANALYSIS.md), [benchmark](docs/BENCHMARK.md) and
  [validation](docs/VALIDATION.md) records from the prototype phase, under the former name TeXLite

## Contributing

Bug reports, ideas and pull requests are welcome. Start with [CONTRIBUTING.md](CONTRIBUTING.md).
Report security problems privately, as described in [SECURITY.md](SECURITY.md).

## License

FoliTeX is licensed under [GPL-3.0-only](LICENSE). It was previously developed as TeXLite.
The interface icons are from [Framework7 Icons](https://framework7.io/icons/) ([MIT](src/icons/LICENSE)), the emoji names from [gemoji](https://github.com/github/gemoji) ([MIT](src/emoji-LICENSE)).
Its behaviour was informed by studying TeXstudio and VS Code; it contains no code from
either project and is not affiliated with them.
