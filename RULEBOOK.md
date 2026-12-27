# Rulebook

**Version 1.3.0** · December 27, 2026

How this project is kept going: what to do when the game gets a new version, and the standards that never change. It is for everyone who works here,
people and AI agents. The same rules hold in our other project, PvZ2 for Windows.

## 1. When a New Version of the Game Comes Out

Always in this order. Do not start with step 4.

| Step | What to do | Finished when |
|---|---|---|
| **1. Notice** | The daily check opens an issue | You know the version, and whether it is stable or a beta |
| **2. Compare** | Unpack both installers and compare them | You know what changed: plants, worlds, levels, the settings page |
| **3. Test** | Our look and the cheats, in a copy with its own save folder | You know what still fits |
| **4. Fix** | Only what no longer fits | It works in the copy |
| **5. Ask** | Show the result. The owner says yes or no | There is a clear yes |
| **6. Release** | The new version in `game/`, and a new launcher | Players see "Tested" |

**A beta needs nothing.** It only tells us early what the next stable version may bring.

**Players are never stuck.** Until we have tested a new version, the launcher says "Not Tested", and the old one keeps working.

### When the Owner Says "Check for Updates"

Check all of these, every time, and only read. **[Last Checked](docs/Last%20Checked.md) says where to begin:** up to where we have read, and when. Afterwards, write the new
points and dates there.

| | What to check | Where | If there is something new |
|---|---|---|---|
| 1 | **A new stable version** | `.\scripts\release\Check-Game-Versions.ps1` | The six steps above |
| 2 | **A new beta version** | the same script | Only tell the owner what it brings. We do not support betas |
| 3 | **The makers' tools** behind our Tools: Level Editor, Keybind Editor, Plant Decoding Assistant, Save Editor, Almanac | the code of their website, with the command below | Say what changed. Then build with the new commit and test every tool |
| 4 | **New tools or pages** | [their website](https://pvzge.com/en/useful-tool/) | Ask the owner whether we want them |
| 5 | **Issues in our own repo** | GitHub | Reports from our players |

```powershell
gh api repos/Gzh0821/pvzg_site/compare/6fa7d6d...HEAD --jq '.commits[].commit.message'
```

`6fa7d6d` is the bookmark: the version of their tools that we use. It is `$commit` in `scripts/build/Build-Toolbox.ps1`, and both must be the same. No answer means
that nothing is new.

**Their website is often made for the beta.** The tools must still work with the stable version that we support, so test them with the player's game before taking them
over.

Then tell the owner what is new, what it would bring, and what it would cost. **Change nothing before the owner's yes.**

## 2. Names and Texts

| What | Rule | Example |
|---|---|---|
| **Every text a player sees** | Title Case, full sentences too, no exception | `A Copy of Your Save Is Kept First.` |
| Short words in it | stay small: a, an, and, at, for, in, of, on, or, the, to, with | `Copies of Your Save` |
| `.md` files | Title Case with spaces, or all capitals | `New Game Version.md`, `RULEBOOK.md` |
| C, C++ and JavaScript files | PascalCase | `StartGame.c`, `Look.js` |
| Scripts | PascalCase with dashes | `Check-Repo.ps1` |
| Folders | small letters; inside `docs/`, Title Case like its files | `src/launcher/`, `docs/Release Notes/` |
| The game | `PvZ2 Gardendless`, or `Gardendless` | |
| The publisher | always the same | `Dumb Kid` |

## 3. Code

- **Fast C.** Measure before and after, and keep only what helps.
- **Only C, C++, JavaScript, PowerShell and CMD.** No Python. JavaScript only for what runs inside the game.
- **Small changes.** Every changed line belongs to the task.
- **Comments say why,** in full sentences.
- **Every source file begins with** `SPDX-License-Identifier: Apache-2.0`.
- **No code from GPL projects,** also not from our own PvZ2 for Windows.

## 4. How We Work

1. **Talk first.** Show a plan, a mockup or a draft. Build it only after the owner's yes.
2. **One step at a time,** and a commit after each one. Commit titles: `fix(cheats): ...`, `feat(launcher): ...`, `docs: ...`.
3. **Push only when the owner says so. Release only when the owner says so.**
4. **Test in copies,** with their own save folder. Never in the owner's game.
5. **Say what was not tested.** "It builds" is not a test.
6. **No backup folders.** Git keeps the history.

## 5. Never

- Never change a file of the game.
- Never commit anything of the game, a save or personal data. The two pictures in `logo/` are the only exception.
- Never call the launcher official.
- Never change the update key or the Setup's ID after the first release: installed copies depend on them.
- Never show the private key to anybody.
- Never use a version number twice, and never publish a download that was not tested.

## 6. Our Version Number

It is our own and does not follow the game's.

| Change | Example |
|---|---|
| The first release | `1.0.0` |
| A fix | `1.0.0` to `1.0.1` |
| A new version of the game, or something new for players | `1.0.1` to `1.1.0` |
| A big change, such as mods from other people | `1.1.0` to `2.0.0` |

## 7. What We Learned

Each line cost us time once.

| Rule | What happened |
|---|---|
| **Hand our code over before the game draws its first picture** | Put on later, the old look flashed for half a second |
| **The launcher stays in the background while the game runs** | When it ended, the game ended with it |
| **Do not end the game right after a change to the save** | It writes the save a few seconds later. A new amount of coins was lost |
| **Handle a failed start** | One of about thirty starts ended by itself. Ten more in a row were fine |
| **"Stable" is more than the tick at GitHub** | 0.16.24-pre and 0.16.26-pre are not marked as betas there, but their names say it |
| **Read a setting from the color the game gives its row,** also when the row is hidden | Our own list of settings missed three of eight switches |
| **A new page of the game is empty at first** | The launcher took a game that the player had closed for a failed start, and opened it again |
| **Turn on `Runtime.enable` before `Runtime.addBinding`** | Without it, our function was not there yet when our script began, and nothing arrived |
| **Windows' simple drawing has hard edges.** Use `Shapes.c` | The owner saw at once that the icon and the round corners were not sharp |
| **An empty search finds nothing** in Windows' `StrStrI` | The page with the premium plants stayed empty |
| **The look of a page is more than its colors** | Only the zoomed picture showed that the shadow and the round corners were missing |
| **In PowerShell, no name is `[NullString]::Value`,** not `$null` | `$null` became an empty name, and Windows wanted to keep a second copy of the update key |
| **A button that cannot work now says why,** or is gray | Update Now did nothing while the game was being downloaded. The owner clicked, and nothing happened |
| **Look which programs the owner has installed before a test installs one** | The tests' Setup would have replaced the owner's own launcher |
| **PowerShell scripts are plain ASCII** | PowerShell 5.1 misreads other letters |
| **The daily check runs only from the default branch** | Without the file there, it stops without a word |

## 8. Keeping This Book Alive

- **Something surprised you or cost you time?** Add a line to part 7 in the same commit as the fix.
- **A new or changed rule** needs the owner's yes. A new lesson does not.
- Every change gives the book a new version and a line here.

| Version | Date | What changed |
|---|---|---|
| 1.0.0 | December 26, 2026 | The first version |
| 1.1.0 | December 27, 2026 | What to check when the owner says "check for updates" |
| 1.2.0 | December 27, 2026 | The page Last Checked: up to where we have read |
| 1.3.0 | December 27, 2026 | Two lessons: buttons that do nothing, and tests on the owner's PC |

**The history folder:** [docs/History/](docs/History/) has one page for every version of the launcher, for us and the next AI agent: In Short, What We
Built, Problems We Solved, What We Decided, What Is Not Tested. The [release notes](docs/Release%20Notes/README.md) are for players and only a few
lines long.
