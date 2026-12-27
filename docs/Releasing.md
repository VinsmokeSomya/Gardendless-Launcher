# Releasing

A release has four files. All of them are made and tested on the owner's PC, and only the owner says when a release goes out.

| File | What it is |
|---|---|
| `Gardendless-Launcher-<version>-Setup.exe` | Installs the launcher for one user, without an administrator question |
| `Gardendless-Launcher-<version>-Portable.zip` | The same program with a file `portable`: it keeps its things in the folder `Data` beside it |
| `Update.txt` | Tells installed launchers about this version, signed with our key |
| `Versions.txt` | The SHA-256 of the two packages, for whoever wants to compare |

The game is in none of them.

## A Release

1. Raise `VERSION`. An update must have a higher version than the installed one. Never use a version twice.
2. Write `docs/Release Notes/<version>.md` in players' words, and finish `docs/History/<version>.md`. The version is in `README.md` too.
3. Run `.\scripts\Check-Repo.ps1`, commit, and build both packages with `.\scripts\Build-Release.ps1`. It needs the compiler, Git, Node.js and Inno Setup
   ([CONTRIBUTING.md](../CONTRIBUTING.md)).
4. Test the packages: install, Play, update from the version before, uninstall.
5. Sign the update file: `.\scripts\release\Make-Update-File.ps1 -Notes "One Line in Title Case."`
6. Make the release as a draft with the tag `v<version>`, upload the files, download them again and compare. Then publish it: from that moment on, every installed
   launcher offers the update.

## How an Installed Launcher Updates

It reads `Update.txt` of the newest release each time it asks for versions of the game. Without our signature the file counts as not there. Update Now
downloads the Setup, compares its size and SHA-256 with the signed ones, starts it silently and closes. The Setup waits until the launcher is gone, replaces it
and opens the new one, which deletes the Setup when it closes. A portable launcher opens the download page instead.

The signing key is on the owner's PC, and the owner has a copy. Its public half is `src/launcher/UpdateKey.h`. **Never change that file after the first release**, and
never print the other half or put it into the repository: installed launchers accept nothing else.

## What Must Never Change

`AppId` in `scripts/installer/Launcher.iss`, and the folder name `Gardendless Launcher`. Windows and the players' settings hang off them.

## Uninstalling

It asks whether to delete the player's levels, the old copies of the save and the settings too, with No as the main button. A silent uninstall keeps them. The save that the player uses is the
game's own and is never touched.
