# Plan

Only what comes next, and what somebody must know to go on. What is done is in [docs/History/](docs/History/), how we work in
[RULEBOOK.md](RULEBOOK.md).

## Version 1

| | Step | Finished when | State |
|---|---|---|---|
| **1** | This repo, the rules, the check for new versions | The check finds 0.16.31 as stable and 0.16.44 as beta | Done |
| **2** | Start screen, find the game, Play with our look | No old picture appears; every setting works on the title, on the map and in a level | Done. A level has no settings page, only its own pause page |
| **3** | Cheat window, Undo, copies of the save | All worlds, all plants and all wrong numbers are tested | Done |
| **4** | Download, the update icon, back to the tested version | It works with a cut connection and a damaged file too | Done |
| **5** | Setup and portable ZIP | Installing, updating and uninstalling keep the save | Done |
| **6** | A full trial; then the owner installs it, moves the save and plays | The owner says yes | Done, on December 27, 2026 |
| **7** | The repo becomes public, release 1.0.0 | Only when the owner says so | Done, on December 27, 2026 |

## Version 2

Mods from other people: add, remove, on and off. They need the F9 manager (GP-Next), which has no license, so the player gets it from its maker.

## A Toolbox (1.1.0)

A page Tools in Options opens a window of its own, the Toolbox, which can be minimized, maximized and closed, with five parts from the makers' [website](https://pvzge.com/en/useful-tool/): Level Editor,
Keybind Editor, Plant Decoding Assistant, Save Editor, and the [Almanac](https://pvzge.com/en/almanac/). The cheat window stays as it is and is not mixed with the Save Editor. The draft is
`build/mockup/toolbox.html` in the PvZ2 project on the owner's PC.

| | Step | State |
|---|---|---|
| **1** | Trial: get everything from the game, the Level Editor in a window, Save and Play | Done on December 27, 2026; it works. The trial is in `build/trial` on the owner's PC |
| **2** | The page in Options, the window, Get Ready, and the Level Editor with Save and Play | Done on December 27, 2026, not released: [docs/Architecture.md](docs/Architecture.md) |
| **3** | The other three tools, each tested in the real game | Done on December 27, 2026, not released |
| **4** | The Almanac, with moving plants | Done on December 27, 2026, not released |
| **5** | Test everything, release 1.1.0 | Waits for the owner's yes |

What still counts for step 5:

- **Not tested yet:** Windows 10, a real screen with scaling (the page itself is tested at 150 %), a full disk during Get Ready, an update from 1.0.0 to a launcher with the Toolbox.
- **Pictures** of the rails are not read from the game; the editor does not ask for them. The Almanac leaves out the view for developers, and has Windows' letters instead of the game's (the owner's choice).
- **An idea, not decided:** a list My Levels, to start a saved level without the editor.
- **For the release:** `VERSION`, the release notes, `docs/History/1.1.0.md`, and the README with a picture of the Toolbox.

## Decided

- **Game:** the stable version 0.16.31. Betas are not supported. A new stable version is tested first.
- **Start screen:** black, with the logo. Play, Options and Quit. Cheats and mods are a page in Options.
- **Coins and gems:** whole numbers, 0 to 999,999,999 coins and 0 to 9,999,999 gems.
- **Publisher:** Dumb Kid. **License:** Apache 2.0.
- **The repo is public** since 1.0.0. Pushing and releasing need the owner's yes.
