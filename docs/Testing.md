# Testing

**Never test with a save that somebody plays with.** These settings give the launcher and the game folders of their own. Set them only for the program that you start:

| Variable | What it does |
|---|---|
| `GARDENDLESS_LAUNCHER_DATA` | The launcher's own folder. It also turns the test mode on: without it the others do nothing, and the player's game is not found |
| `GARDENDLESS_GAME_DATA` | The folder in which the game keeps its save |
| `GARDENDLESS_SERVER` | A server on this PC instead of GitHub, such as `http://127.0.0.1:8899`. It gets only the last part of each address |
| `GARDENDLESS_SETUP_OPTIONS` | For the game's Setup, such as `/S /D=D:\Test`. The game is then found like for a player |
| `GARDENDLESS_ROOM` | So many bytes are free on the disk |

`Gardendless Launcher.exe --launcher` always shows the start screen. `launcher.log` says what happened.

## Before a Release

1. **New player:** no game, download, install, Play, close. The save is read, the cheat window has all worlds.
2. **Cut connection, damaged file, full disk, no connection:** a clear message, and the download goes on where it was.
3. **Cheats:** a world, a plant, an upgrade, coins and gems, Skip the Original Game. Play, and look at the map. Undo. Wrong numbers: `-5`, `1.5`, text, too high.
4. **Two players in the save:** only the current one changes.
5. **Settings page** of the game: every switch, the scroll bar with mouse and wheel, on the title and on the map.
6. **A level** that comes after the skipped ones, with a plant that was unlocked.
7. **An untested version** of the game: Not Tested, and the way back.
8. **Setup:** install, update from the version before, a changed `Update.txt`, a damaged Setup, Setup while the launcher is open, uninstall. Settings and old copies stay.
9. **Portable:** everything is in `Data` beside the program, and the update button opens the page.
10. **Toolbox:** Get Ready as a new player, Cancel, and closing in the middle: no game window is ever seen, and no game is left running. Save, Save As, Open, a broken
    file, a new level after a saved one: no other file is overwritten. Save and Play: the level starts, and the Toolbox comes back after the game.
    Without WebView2, and without the game: a clear message.
11. **Keys and saves in the Toolbox:** a changed key works in a level, and the keys changed before are still there, also for a new player. A changed save is in the game after
    Use and Play, and the old one is in Old Saves. The three questions before a save is replaced. A wrong file changes nothing. Closing with unused changes asks.
12. **Almanac:** open every plant and press all its buttons: no error in the page. Search, world, family, and back to the same place in the list. The links from the Level Editor and the Save Editor.
    With 150 % scaling nothing is cut off.

13. **Update Now while the game is being downloaded,** checked, installed, and after its Setup was closed. The download goes on in the new launcher at the same byte.

14. **Startup Mode:** Full Screen fills the screen from the start and stays so for 20 seconds; Windowed is a window.
15. **Alt and Tab on the start screen:** Alt shows nothing, Tab a frame.

16. **Side levels:** the tick on and off, Play, and the save has all 15 of Ancient Egypt with Squash, Dandelion and Pea Vine. Undo. Finish All Worlds with both answers.

**Is the launcher installed on this PC for real? Then do not run its Setup for a test:** it would replace the owner's. Make one with another `AppId` and folder.

## Tested for 1.2.1

On December 27, 2026: 16, and all 45 plants compared with the prizes in the levels' files.

## Tested for 1.2.0

On December 27, 2026: 14 and 15, Play in both modes, the Updates window with and without a new version, the dates of the save's copies, also at midnight and noon, and Bring This One Back.

## Tested for 1.1.2

On December 27, 2026: 13, with a Setup for tests; Cancel in the question; a second download from the update window gives a message. The released Setup itself was not run, because the owner's
launcher is installed on this PC.

## Tested for 1.1.1

On December 27, 2026: only texts have changed since 1.1.0. All texts with the new name, a level with Save and Play, and the update from 1.1.0: Update Now asks to close the tools first, and nobody
has to get ready again.

## Tested for 1.1.0

On December 27, 2026, with 0.16.31 on Windows 11, with the packages themselves: 1 with a cut and a damaged download, but without running the game's Setup again; 3 with a world, coins and
gems, Undo and a wrong number; 8 with an update from 1.0.0 in 3 seconds and both answers of the uninstaller; 9; 10 with a boss level too; 11; 12 with 229 plants and 798 buttons. 2, 4, 5, 6
and 7 were not repeated, because nothing in them has changed. After the release, an installed 1.0.0 found 1.1.0 on the public page and updated itself in 3 seconds. On a real screen at 125 %, the launcher, Options, the cheats and
the Toolbox are sharp and nothing is cut off, also when the scale changes while they are open. **Not tested:** Windows 10, an ARM PC, more than 125 %, a second monitor.

## Tested for 1.0.0

All of the above on December 26 and 27, 2026, with 0.16.31 on Windows 11, and 7 with 0.16.44. After the release, an older launcher found
1.0.0 on the public page and updated itself in 6 seconds. **Not tested:** Windows 10, an ARM PC, a screen with scaling, a second monitor.
