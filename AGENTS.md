# AGENTS.md

Orientation for AI coding agents, and for people in a hurry. Read this, [RULEBOOK.md](RULEBOOK.md) and [Plan.md](Plan.md), then the guide for the
part you touch. Measure before you claim: nothing "works" until a picture, a log line or a test shows it.

## What This Repo Is

A Windows launcher for PvZ2 Gardendless, a fan game built with Cocos Creator inside Electron. The launcher is plain C with Windows' own functions. What
runs inside the game is JavaScript.

```
VERSION                  our version, separate from the game's
game/                    the version of the game we tested: its link, size and checksum
logo/                    the game's logo and icon, the only pictures that are not ours
src/launcher/            the windows: start screen, Options, cheats, updates, Toolbox
src/game/                finds, downloads and starts the game, and keeps copies of the save
src/look/                what runs inside the game: the new look, what changes the save, what reads the game for the Toolbox
src/toolbox/             the page of the Toolbox, around the makers' own tools
scripts/                 the build, the Setup, the release, and the check for new versions
tests/                   all tests
docs/                    Architecture, Testing, New Game Version, Last Checked, Releasing, Release Notes/, History/
build/                   on a developer's PC only
```

## Rules

- **Never change a file of the game.** It checks its own files and closes itself. Our code is handed over at the start, through a private pipe
  ([docs/Architecture.md](docs/Architecture.md)).
- **Never commit anything of the game,** except the two pictures in `logo/`. No personal data either: home folders, email addresses, saves.
- **Write new code.** Our other launcher, PvZ2 for Windows, is under the GPL. Its code must not be copied into this Apache 2.0 repo.
- **Never change `src/launcher/UpdateKey.h`** after the first release, and never put its private half into the repo, a log or a command line.
- **The look must do nothing when a part of the page is missing.** Then the game starts with its own look.
- **Before a cheat, a copy of the save is kept.**
- Tests run in copies with their own save folder, never in the player's.
- Comments are full sentences that say *why*.

## Before a Pull Request

Run `.\scripts\Check-Repo.ps1`, and show the change with a picture or a log line: [CONTRIBUTING.md](CONTRIBUTING.md).
