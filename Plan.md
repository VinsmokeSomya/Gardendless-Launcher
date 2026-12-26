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

## Idea: a Toolbox (1.1.0, Not Decided)

The owner thinks about it (December 27, 2026). Nothing is built. The draft is `build/mockup/toolbox.html` in the PvZ2 project on the owner's PC.

| | What we know |
|---|---|
| **What** | A page Toolbox in Options. It opens a window of its own, which can be minimized, maximized and closed, with four tools of the makers' [website](https://pvzge.com/en/useful-tool/): Level Editor, Keybind Editor, Plant Decoding Assistant and Save Editor. Not the Plant Matcher |
| **Cheat window** | Stays as it is. The Save Editor is for save files, and the two are not mixed |
| **Their code** | [pvzg_site](https://github.com/Gzh0821/pvzg_site), Apache 2.0, in `src/components/`: Vue and TypeScript. We keep the license and name them in `NOTICE`. No ads and no tracking |
| **Game version** | Their data is for 0.16.44 now. Commit `eed6690` has the data for 0.16.31 |
| **How** | The window in C, the tools in WebView2, which is part of Windows 11 |
| **Pictures** | From the player's game, not in our download. For plants this works already; zombies and board objects are not tested. What is missing there could be downloaded once from the website |
| **Fast and light** | Loaded only when it is opened, only the pictures that are seen, asleep when minimized, all memory given back when closed |

First a trial with the Level Editor alone: does it run without internet, do the pictures come from the game, and can Save and Play start the game with the level? It measures the opening time, the memory
and the size of the download. It needs the game, the WebView2 files from Microsoft and the npm packages of the tools.

## Decided

- **Game:** the stable version 0.16.31. Betas are not supported. A new stable version is tested first.
- **Start screen:** black, with the logo. Play, Options and Quit. Cheats and mods are a page in Options.
- **Coins and gems:** whole numbers, 0 to 999,999,999 coins and 0 to 9,999,999 gems.
- **Publisher:** Dumb Kid. **License:** Apache 2.0.
- **The repo is public** since 1.0.0. Pushing and releasing need the owner's yes.
