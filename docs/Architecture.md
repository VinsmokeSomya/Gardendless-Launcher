# Architecture

How it works, tested with a trial program on December 26, 2026. [Plan.md](../Plan.md) says which parts are built.

## How the Look Gets into the Game

PvZ2 Gardendless is an Electron program: a browser that shows the game's page. Its code is in one file, `resources/app.asar`. Electron checks that file
while it reads it, and ends the program when one byte is different. So we change nothing on the disk.

```
Launcher ── starts ──> PvZ2_GE.exe --remote-debugging-pipe
   │                        │
   └──── private pipe ──────┘   1. waits until the game's page exists, before it has drawn anything
                                2. hands over our JavaScript
                                3. lets the page go on
```

- **The pipe is private.** Only the launcher and the game it started have its two ends. There is no network port, so no other program can use it.
- **Why before the first picture:** the look is put on when the game builds its page. Nobody sees the old one.
- **The launcher must stay.** When its end of the pipe closes, the game ends. So the launcher hides while the game runs, and ends with it.

## The Parts

| File | What it does |
|---|---|
| `src/launcher/Launcher.c` | The start screen. It hides while the game runs and ends with it |
| `src/launcher/Options.c` | The Options window |
| `src/game/FindGame.c` | Finds the game: the player's choice, Windows' list of programs, the usual folder |
| `src/game/StartGame.c` | Starts it, hands the script over, and waits for its end. A start that fails is tried once more |
| `src/game/Settings.c` | `settings.ini` and `launcher.log`, in `%APPDATA%\Gardendless Launcher`, or in `Data` beside a portable launcher |
| `src/look/Look.js` | The look. The switches follow the color that the game gives each setting's row |

## The Save

The game keeps its save in the browser's storage, as readable text under the name `PvZ2_PlayerProperties`: a list of players with coins, gems, levels,
plants and worlds. It has no checksum.

- The launcher keeps a copy of it each time the game runs. That copy is what the cheat window shows.
- A cheat is remembered as a wish, such as "Ancient Egypt up to level 12". At the next Play, our code puts it into the save before the game reads it.
- The game writes to the disk a few seconds after a change. "Saved" is only said when it is really there.
