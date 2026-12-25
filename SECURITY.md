# Security policy

## Supported versions

Only the [latest release](https://github.com/aquistusfami/FoliTeX/releases/latest) and `main`
receive security fixes.

## Report a vulnerability

Please do not open a public issue. Use
[Report a vulnerability](https://github.com/aquistusfami/FoliTeX/security/advisories/new)
on GitHub, which only the maintainers can read. Include:

- the FoliTeX version and operating system;
- the steps or a small project that triggers it;
- what an attacker gains.

We aim to reply within a week. We will agree on a disclosure date with you and credit you in
the release notes, unless you prefer otherwise.

## What counts

Opening, previewing or importing a project must be safe even when you do not trust it.
Problems of this kind are vulnerabilities, for example:

- a document, ZIP or repository that runs a program before you build or trust it;
- a document that makes FoliTeX contact a server or reveal credentials;
- data loss or writes outside the project;
- a live-editing guest who reaches more than the shared tab.

**Building is different.** LaTeX and Typst compilers run instructions from the document, so
only build projects you trust. The same applies to repositories you mark as trusted in the
Git panel and to the coding agents you start. Report flaws in those tools to their own projects.
