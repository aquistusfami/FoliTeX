# Code signing policy

Windows test builds are currently unsigned. Signing is disabled until the project
is accepted and the maintainer configures the release workflow. The proposed
provider credit for approved releases is “Free code signing provided by
[SignPath.io](https://about.signpath.io), certificate by
[SignPath Foundation](https://signpath.org)”.

The [repository owner](https://github.com/aquistusfami) is the proposed committer,
reviewer of external contributions and signing approver. Require MFA on GitHub
and SignPath. Review the source, build scripts, dependencies and tag before
manually approving each request. Only FoliTeX's own executable is submitted.
The signature covers that executable alone. Check its **Properties → Digital
Signatures** in Windows before running it.

## Privacy

FoliTeX does not send documents to SignPath. Signing uses the compiled release
executable and build metadata. Live editing sends the shared tab to the invited
peer. The Windows portable build asks the GitHub API for the latest release once a
day, which shows GitHub your IP address; **Help → Check for updates daily** turns
this off. Zotero queries go to the local Zotero application. Agent commands may
share prompts and project files with the selected provider under that provider's
privacy policy. External compilers and other commands can access the network,
including to download packages. Only build projects and invite people you trust.

## Maintainer setup

1. Publish a clearly labelled unsigned Windows build with corresponding source,
   usage and removal instructions. Review the [Foundation terms](https://signpath.org/terms),
   confirm the roles and [apply](https://signpath.org/apply). Approval is discretionary.
2. After acceptance, install the [SignPath GitHub integration](https://docs.signpath.io/trusted-build-systems/github)
   for this repository. Restrict the release policy to approved release tags,
   GitHub-hosted builds and manual approval. Set the default artifact configuration
   to a ZIP containing only `folitex.exe` at its root. Enforce the product name
   `FoliTeX` and matching file and product versions in SignPath.
3. Protect release tags and restrict the GitHub environment `windows-signing`
   to release tags. Store a submitter-only `SIGNPATH_API_TOKEN` as an environment
   secret. Define repository variables `SIGNPATH_ORGANIZATION_ID`,
   `SIGNPATH_PROJECT_SLUG` and `SIGNPATH_SIGNING_POLICY_SLUG`. Set the repository
   variable `SIGNPATH_ENABLED` to `true` last.
4. A release tag matching the CMake version, such as `v1.2.3`, runs CI.
   Approve the verified request in SignPath within one hour. Failed signing or
   verification blocks release creation when signing is enabled.
5. Download the `windows-signed` Actions artifact for that run. Use the verified
   executable unchanged with the same build's runtime DLLs and Qt plugins.
   Test on Windows before separately publishing a portable package. The workflow
   does not attach a standalone executable or a Windows ZIP to the release.
