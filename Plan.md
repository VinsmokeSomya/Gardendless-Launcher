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

A page Toolbox in Options opens a window of its own, which can be minimized, maximized and closed, with five parts from the makers' [website](https://pvzge.com/en/useful-tool/): Level Editor,
Keybind Editor, Plant Decoding Assistant, Save Editor, and the [Almanac](https://pvzge.com/en/almanac/). The cheat window stays as it is and is not mixed with the Save Editor. The draft is
`build/mockup/toolbox.html` in the PvZ2 project on the owner's PC.

| | Step | State |
|---|---|---|
| **1** | Trial: get everything from the game, the Level Editor in a window, Save and Play | Done on December 27, 2026; it works. The trial is in `build/trial` on the owner's PC |
| **2** | The page in Options, the window, and Get Ready | Waits for the owner's yes |
| **3** | The four tools, each tested in the real game | |
| **4** | The Almanac | |
| **5** | Test everything, release 1.1.0 | Only when the owner says so |

What the trial showed, with Gardendless 0.16.31:

- **Their code:** [pvzg_site](https://github.com/Gzh0821/pvzg_site), Apache 2.0, in `src/components/`. The Level Editor needs nothing of the website around it. Its data are JSON files that a small build plugin
  takes from the player's game instead.
- **Lists:** 40 lists of the game (`cc.resources`, `json/`) are the same as theirs. The endless worlds are the levels `<world>_dangerroom`, the boss templates are levels too, and their own script makes the board objects.
  Only the small `specials/options.json` is still theirs.
- **Pictures:** 236 plants and 388 zombies from the two sheets `SeedPacker`; 50 objects and the lawns with a hidden camera. Still to do: the planks of Pirate Seas, the lawn of Aerial Fortress, and nine weapon racks that look the same.
  The moving plants of the Almanac are in the game too.
- **Save and Play:** `LevelPlay.levelData = level.objects`, then `KeyListener.darken()` and `KeyListener.GoToGame([level.objects])`.
- **Get Ready, never while somebody plays:** a broken part stops the game's drawing loop. So the pictures are taken once, in a start of the game of its own, about 45 seconds. An error there must only leave out that part.
- **Numbers:** visible after 1.2 to 1.6 seconds, 170 to 250 MB of memory while open, nothing left after closing. It adds about 1 MB to our download.

## Decided

- **Game:** the stable version 0.16.31. Betas are not supported. A new stable version is tested first.
- **Start screen:** black, with the logo. Play, Options and Quit. Cheats and mods are a page in Options.
- **Coins and gems:** whole numbers, 0 to 999,999,999 coins and 0 to 9,999,999 gems.
- **Publisher:** Dumb Kid. **License:** Apache 2.0.
- **The repo is public** since 1.0.0. Pushing and releasing need the owner's yes.
