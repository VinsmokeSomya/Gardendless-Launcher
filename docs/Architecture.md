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
| `src/launcher/Cheats.c`, `PlantGrid.c` | The cheat window, and its list of plants with pictures |
| `src/game/SaveFile.c` | What the launcher knows about the save, the wishes, and the old copies |
| `src/launcher/Updates.c` | The window above the update icon |
| `src/launcher/Shapes.c` | Circles, lines and boxes with smooth edges |
| `src/game/Versions.c` | Which versions of the game are out, asked at GitHub at most once an hour |
| `src/game/Download.c` | Gets the game's Setup from its makers, goes on after a break, and compares it with its checksum |
| `src/game/Json.c` | A small reader for JSON |
| `src/look/Save.js` | Runs before the game's own code: grants the wishes, gives the game new keys, and sends the save, the worlds, the plants and their pictures |
| `src/look/Look.js` | The look. The switches follow the color that the game gives each setting's row |
| `src/launcher/Toolbox.c` | The window of the Toolbox, its files, and Get Ready |
| `src/toolbox/` | Our frame around the makers' tools: a page in TypeScript and Vue, built by `scripts/build/Build-Toolbox.ps1` |
| `src/look/Read.js` | Get Ready: reads lists, levels and pictures from the game |
| `src/look/Level.js` | Save and Play: starts the level from the editor |

## The Save

The game keeps its save in the browser's storage, as readable text under the name `PvZ2_PlayerProperties`: a list of players with coins, gems, levels,
plants and worlds. It has no checksum.

- `Save.js` sends it to the launcher whenever it has changed. That copy, `Save.json`, is what the cheat window shows.
- The first time a version of the game runs, `Save.js` also sends its worlds, levels, plant quests, plants and pictures (`Game.json`). That takes about ten seconds on the
  title and disturbs nothing. So a new version of the game brings its own plants, and we ship none of its pictures.
- A cheat is remembered as a wish, such as "Ancient Egypt up to level 12". At the next Play, our code puts it into the save before the game reads it.
- Before that, the old save goes into `Old Saves`, in the format of the game's own Export.
- The game writes to the disk a few seconds after a change. So the launcher keeps the wish for ten seconds more. Each wish has a number, and the save
  remembers the last one, so none is granted twice.

## One Download at a Time

The launcher downloads the game's Setup or its own, never both. **Update Now during the game's download** asks first, stops that download, updates, and leaves the version in
`Download Waits.txt` in the cache folder. The new launcher reads it, deletes it, and goes on with the download where it stopped. While the file is checked or the game's Setup is open, a
message says to press the button again later.

## The Toolbox

Players see it as **Tools**: the page in Options, and the title of its window. In the code, the files and the folders it is the Toolbox.

The makers of the game have tools on their [website](https://pvzge.com/en/useful-tool/), under Apache 2.0. We show them in a window of our own, without internet.

- **A process of its own.** Options starts the same program with `--toolbox=level`, `keys`, `decoding`, `save` or `almanac`. When its window is closed, all of its memory is free again. A second
  start shows the window that is open, with the other tool.
- **C is the frame, WebView2 shows the page.** WebView2 is the part of Windows that shows web pages inside programs. The page is in our program and is
  unpacked into the cache. It may load only its own files and those from the game, nothing from the internet.
- **Their code is not in our repo**, because lists of the game are among it. The build gets it at a fixed commit and leaves those lists out.
- **Get Ready** fills them in, once for each version of the game: it starts the game without a window or sound and with a save folder of its own, and `Read.js`
  sends the lists, the levels and the pictures. That takes about 50 seconds. A broken part stops the game's drawing loop, so this never happens while
  somebody plays, and a picture that fails is only left out.
- **Keybind Editor.** It shows the keys that the game reported last. Use and Play writes only the changed ones into `Keys.json`, and `Save.js` gives them to the game
  once. The rules of the plant code puzzle, which the Plant Decoding Assistant needs, are read by Get Ready like everything else.
- **Save Editor.** Use and Play makes the whole save a wish, as if an old copy is brought back, so the game keeps a copy of the one before. It asks first when the save
  is from a file, when somebody has played since it was opened, and when changes from the cheat window still wait. It has nothing else to do with the cheat window.
- **Almanac.** The makers' website has a page for each plant and zombie; `Website.ts` stands in for that website. The moving plants are the game's own figures: a skeleton, a
  map of its parts and their picture, which Get Ready copies as they are. Peas, suns and the like are cut out of larger sheets, and so are the icons and
  the pictures on the buttons. Zombies do not move there either.
- **Save and Play** saves the level, starts the game with the player's own save, and hides the Toolbox until the game ends. While the title gets brighter, the
  game ignores every wish to go somewhere, so `Level.js` waits until it is over, and tries again when the game has not moved.

| Folder | What is in it |
|---|---|
| `%LOCALAPPDATA%\Gardendless Launcher\Toolbox` | The page, and what was read from the game. It can be deleted at any time |
| `%APPDATA%\Gardendless Launcher\Levels` | The player's levels, unless another folder was chosen |
| `%APPDATA%\Gardendless Launcher\Toolbox` | The browser's data: the level that was not saved yet, and the editor's settings |
