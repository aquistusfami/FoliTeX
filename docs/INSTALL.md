# Installing FoliTeX

FoliTeX runs on Linux. The Windows and macOS builds are experimental.

## Installing on Arch Linux

Install the package attached to the latest
[release](https://github.com/aquistusfami/FoliTeX/releases/latest); pacman pulls in Qt,
Poppler, qtermwidget and the TeX Live core:

```bash
sudo pacman -U https://github.com/aquistusfami/FoliTeX/releases/download/v0.13.0/folitex-0.13.0-1-x86_64.pkg.tar.zst
```

Or build it yourself from the [PKGBUILD](../packaging/aur/PKGBUILD) (also for aarch64):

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

Download the [portable ZIP](https://github.com/aquistusfami/FoliTeX/releases/download/v0.13.0/FoliTeX-0.13.0-windows-x64.zip).
Extract the entire archive and open `FoliTeX/folitex.exe`. Version 0.13.0 is **unsigned**.
See the [Code signing policy](WINDOWS-SIGNING.md). To uninstall, close the
application and delete the extracted folder.

To build from source, use an MSYS2 CLANG64 shell.

```bash
pacman -S --needed git diffutils mingw-w64-clang-x86_64-{clang,lld,cmake,ninja,pkgconf,qt6-base,qt6-svg,poppler-qt6,libarchive,hunspell,libvterm}
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/folitex.exe
```

Install [TeX Live for Windows](https://tug.org/texlive/windows.html) and put its binaries on PATH.
Keep the runtime DLLs and the Qt plugin directories beside the executable when moving it
outside MSYS2. The optional libvterm package enables the embedded Windows Agent terminal.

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
