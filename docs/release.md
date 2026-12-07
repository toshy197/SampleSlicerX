# Making a version

Steps and traps for building, archiving and publishing a version. The short rules are in `CLAUDE.md`;
the record of each version is [versions.md](versions.md).

## Steps

1. Bump `VERSION` in `CMakeLists.txt`.
2. `. .\env.ps1`, then `.\build.ps1 -Test -BuildDir E:\chopshop-build-X.Y.Z` (a new folder, about 6 minutes).
3. `.\debug-test.ps1`: fails on any JUCE assertion or leak report.
4. pluginval strictness 10 (command in `CLAUDE.md`); the last log line must be `SUCCESS`.
5. If the interface changed: new snapshots and a new manual PDF ([areas/manual.md](areas/manual.md)).
   The version number is in `build-manual.ps1`, `manual.css` (footer), the cover and the README link.
6. Archive to `E:\ChopShop-versions\vX.Y.Z\`: `VST3\SampleSlicerX.vst3`, `Standalone\SampleSlicerX.exe`,
   `SampleSlicerX-vX.Y.Z-Windows-VST3.zip`, `themes\` snapshots, and `SOURCE.txt` ("source commit: <hash>").
   The built files are under `ChopShop_artefacts\Release\`.
7. Commit on a branch `release-X.Y.Z`. Update [versions.md](versions.md), `status.md`, `decisions.md` and the
   area files in the same commit.
8. Push, tag and release only when the owner asks.

## Publishing

- `git push` works after `. .\env.ps1`: Git Credential Manager holds the owner's login.
- Plain pushes do not start CI. CI (`.github/workflows/build.yml`) runs on `v*` tags or by hand: Windows build,
  six tests, pluginval 1.0.4 strictness 10, then the zip. It costs paid minutes.
- A release is made through the GitHub REST API: POST `/repos/toshy197/SampleSlicerX/releases` with `tag_name`,
  `target_commitish` = the full commit hash, `make_latest`; then upload the zip and the manual PDF to
  `upload_url`. The token comes from `git credential fill`; never print it, never ask the owner for one.
- Creating the tag this way starts one CI run. CI sees the release already exists and does not make another.
- Release notes: New, Also, Install, Checked (with what was not checked).

## Traps

- `CMakeLists.txt` holds the owner's uncommitted `CHOPSHOP_BUILD_VIDEO` block, and `Tools/` is untracked. Stage
  only the `VERSION` line: write the HEAD file with the new version through `git hash-object -w`, then
  `git update-index --cacheinfo 100644,<hash>,CMakeLists.txt`.
- Bumping `VERSION` in an existing build folder leaves `ChopShop_resources.rc` at the old version: delete it and
  rebuild, then check the exe's ProductVersion.
- Debug folder after a new icon: `LNK1236` in `ChopShopIcons.lib`. Run `ninja -t clean ChopShopIcons` in
  `E:\chopshop-build-debug`, then `debug-test.ps1` again.
- The repo is LF. Edit with Python in binary mode (`'rb'` / `'wb'`); text mode on Windows writes CRLF.
- Text that is not ASCII in a C++ literal must go through `juce::String::fromUTF8 ("\xc3\x97")`. A plain
  literal shows as "Ã" in FL Studio (the 1.13.0 passes menu).
- pluginval is a GUI program: start it with `Start-Process ... -RedirectStandardOutput <log> -Wait -NoNewWindow`.
- The DBWIN capture in `debug-test.ps1` hears every process. Lines from Edge (a PDF build running at the same
  time) are not the plugin's.
- Windows PowerShell 5: no `Set-Content -NoNewline`, and a here-string does not pipe to `git commit -F -`;
  write the message to a file.
