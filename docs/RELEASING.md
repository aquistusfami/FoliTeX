# Releasing FoliTeX

Versions are `0.MINOR.PATCH`. Raise MINOR for new features and PATCH for fixes only. Release
a PATCH as soon as a security or data-loss fix is on `main`.

## 1. Prepare a pull request

- Set the version in `CMakeLists.txt`. The app and the Windows metadata read it from there.
- Rename `## Unreleased` in `CHANGELOG.md` to `## X.Y.Z — YYYY-MM-DD` and add an empty
  `## Unreleased` above it. Compare with `git log vPREVIOUS..main` for anything missing.
- Update the package link in `docs/INSTALL.md` and the version text for Windows there.
- Merge once every CI job is green.

Before you merge, try the main path by hand on Linux: open, edit, save, build, SyncTeX and
cancel a build. Ask someone to try the CI's `windows-portable-unsigned` artifact on Windows.

## 2. Tag

```bash
git switch main && git pull --ff-only
git tag -a vX.Y.Z -m "FoliTeX X.Y.Z"
git push origin vX.Y.Z
```

The [release workflow](../.github/workflows/release.yml) runs CI again, checks that the tag
matches `CMakeLists.txt` and publishes a GitHub release with that changelog section.
Never move a published tag. If something is wrong, release the next PATCH.

## 3. Attach the downloads

The workflow does not upload files.

- **Windows:** download the `windows-portable-unsigned` artifact from the tag's run and name
  the ZIP `FoliTeX-X.Y.Z-windows-x64.zip`. It must contain one `FoliTeX/` folder.
  Signing is described in [WINDOWS-SIGNING.md](WINDOWS-SIGNING.md).
  Do not repack it: the updater needs its file list and `folitex-updater.exe`.
  Then sign it for the in-app updater with the update key:

  ```bash
  packaging/windows/sign-update.sh ~/path/to/folitex-update.pem FoliTeX-X.Y.Z-windows-x64.zip
  ```

- **Arch Linux:** in `packaging/aur`, set `pkgver`, reset `pkgrel` to 1, then run:

  ```bash
  updpkgsums   # from pacman-contrib; run it after the tag is pushed
  makepkg --printsrcinfo > .SRCINFO
  makepkg -f
  ```

- Upload the files with their checksums:

  ```bash
  sha256sum FoliTeX-X.Y.Z-windows-x64.zip folitex-X.Y.Z-1-x86_64.pkg.tar.zst > SHA256SUMS
  gh release upload vX.Y.Z FoliTeX-X.Y.Z-windows-x64.zip{,.sig} folitex-X.Y.Z-1-x86_64.pkg.tar.zst SHA256SUMS
  ```

## 4. Finish

- Install the uploaded files and check `folitex --version`.
- Commit the `PKGBUILD` and `.SRCINFO` changes through a pull request. They can only follow
  the tag, because the checksum is that of the tagged source archive.
- Publish any security advisory that this release fixes.

## The update key

The Windows app installs an update only if it is signed with this key, so whoever takes over the
GitHub account still cannot send code to users. The maintainer holds the private key; the public key
is `FOLITEX_UPDATE_KEY` in `CMakeLists.txt`. The key was made with:

```bash
openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:P-256 -aes-256-cbc -out folitex-update.pem
packaging/windows/sign-update.sh folitex-update.pem   # prints the public key
```

A build with an empty `FOLITEX_UPDATE_KEY` has no updater. Keep the private key and a backup
outside the repository and GitHub. If it is lost, installed copies can no longer update
themselves, and users must download the next version by hand.
