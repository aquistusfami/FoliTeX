# Contributing to FoliTeX

Bug reports, documentation fixes, packaging help and code are all welcome.

## Before you start

- **Found a bug?** Search the [issues](https://github.com/aquistusfami/FoliTeX/issues), then open a
  bug report with the smallest document that shows it.
- **Small fix?** Send a pull request directly.
- **New feature, new dependency or large refactoring?** Open an issue first, so we can agree
  on the approach before you spend time on it. FoliTeX aims to stay small and fast, so some
  good ideas will not fit.
- **Security problem?** Do not open an issue. Follow [SECURITY.md](SECURITY.md).

Be respectful and keep criticism about the work. Maintainers may remove comments or block
people who do not.

## Set up

Install the dependencies from the [installation guide](docs/INSTALL.md), then:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

`./run.sh` starts the app and rebuilds it when sources have changed.
[Architecture](docs/ARCHITECTURE.md) explains how the parts fit together.

## Make a change

1. Branch from `main`. Outside contributors work in a fork. Use a short name that says
   what it does, such as `fix/windows-log-paths` or `feature/bibtex-sorting`.
2. Keep one topic per pull request. Leave unrelated formatting alone.
3. Add a test in `tests/tests.cpp` for new behaviour. A bug fix needs a test that fails
   without the fix.
4. Update the [user guide](docs/USER-GUIDE.md) when behaviour changes, and add a line under
   `## Unreleased` in [CHANGELOG.md](CHANGELOG.md) for anything users will notice.

### Code rules

- Four-space indentation, braces on their own line, Qt naming, `m_` for members. Match the
  code around you. User-facing text is in English.
- Keep PDF rendering off the UI thread, keep image caches bounded and drop stale results.
- Never put the user's source at risk: saves stay atomic and keep the file's bytes, BOM and
  newlines.
- Cancelling a build stops every process it started and no others.
- Treat documents and projects as untrusted. Opening one must not run programs or contact a
  server that its text names. Start external tools through `findProgram()`.

### Run the right tests

Run one test by name while you work:

```bash
QT_QPA_PLATFORM=offscreen ./build/folitex_tests tiledPdf
```

Run the full suite before you open the pull request. For rendering or layout changes, also
run it scaled:

```bash
QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=1.25 ./build/folitex_tests
QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=2 ./build/folitex_tests
```

Tests skip themselves when a tool such as `typst` or `latexmk` is missing, so check the
number of skipped tests. The Windows and macOS jobs run only a few tests. If a change
affects those systems, name your new test in `.github/workflows/ci.yml`.

### Commits

Write the subject as an instruction that says what changes, for example
`Clean up Windows compiler process trees`. Use the body for the reason and for how you
checked it. Add `Fixes #123` to the pull request when it closes an issue.

## Review and merge

- All CI jobs must pass: Debian 13, Arch Linux, macOS and Windows.
- A maintainer reviews every outside contribution. Maintainers also use pull requests for
  their own changes, and ask for a review when a change touches saving, process handling,
  security or releases.
- Say in the pull request what you tested and what you could not test.
- Pull requests are merged with a merge commit, so tidy your commits first.
- If a review stalls for two weeks, leave a comment. We may close pull requests that have
  waited more than a month for their author; you can reopen them any time.

## Using AI tools

AI assistance is fine. You are responsible for the result: understand every line, run the
tests yourself and be ready to explain the change. Say so in the pull request if a tool
wrote most of it. Repository rules for agents are in [AGENTS.md](AGENTS.md).

## License

By contributing you agree that your work is licensed under [GPL-3.0-only](LICENSE), and
confirm that you have the right to submit it.
