<h1 align="center">Gardendless Launcher</h1>

<p align="center"><b>A launcher, a calm new look, a cheat window and a Toolbox for PvZ2 Gardendless on Windows.</b></p>

<p align="center"><img src="logo/logo.png" alt="PvZ2 Gardendless" width="480"></p>

<p align="center">
  <img alt="Gardendless version" src="https://img.shields.io/badge/PvZ2%20Gardendless-0.16.31-2ea44f">
  <img alt="Launcher version" src="https://img.shields.io/badge/Launcher-1.1.0-7048c8">
  <img alt="Windows" src="https://img.shields.io/badge/Windows-10%20%26%2011%20x64-0078d4">
  <a href="LICENSE"><img alt="License" src="https://img.shields.io/badge/License-Apache%202.0-d97706"></a>
</p>

[PvZ2 Gardendless](https://pvzge.com) is a free fan game. This launcher finds it on your PC, or gets it from its makers, and starts it with a nicer settings page.
It changes none of the game's files, and the game is not in our downloads.

## The Game and the Launcher

| | PvZ2 Gardendless | Gardendless Launcher |
|---|---|---|
| Made by | its own team | Dumb Kid, unofficial |
| Version | 0.16.31, the stable one | 1.1.0 |
| Download | 1.3 GB, by the launcher | 4 MB |
| On your disk | 1.7 GB | 8 MB, and 80 MB more when you use the Toolbox |
| Your save | in the game's own folder, as before | keeps old copies in `%APPDATA%\Gardendless Launcher` |

## Download

Two downloads, on the [releases page](https://github.com/VinsmokeSomya/Gardendless-Launcher/releases/latest). **Not sure? Take the Setup.**

| Download | Size | How It Works | Updates |
|---|---|---|---|
| **Setup** | 3.9&nbsp;MB | Installs the launcher, without an administrator question | By itself, with Update Now |
| **Portable ZIP** | 1.6&nbsp;MB | Unpack it and start the program. Nothing is installed | You download the new ZIP |

The programs are not signed, so Windows shows "Windows protected your PC" the first time: click **More info**, then **Run anyway**.

**On the first start,** the launcher looks for the game. If it is not there, **Download the Game** gets the official Setup from the game's makers, checks it and opens it. You can stop
and go on later.

**Your save stays.** Updating or uninstalling the launcher never touches it. To bring a save from another version of the game, export it there, then choose
Options, Saves, Import.

## Features

* **Launcher** with Play, Options and Quit. It hides while you play and closes together with the game.
* **A new settings page in the game**, like the one of the real PvZ2: calm rows, switches and a scroll bar. You can turn it off.
* **An "i" and a power button** on the title, instead of the big Quit Game row.
* **Tested or Not Tested:** the update icon says whether we tested a version of the game. You may install a new one anyway, and go back to the tested one.
* **Old copies of your save.** The launcher keeps one before every change. Bring one back, export or import.
* **Cheat window**, if you want it, with Undo.
* **Toolbox** with five tools: build your own levels, change the keys, look up plants and zombies, and more.

## Cheats

* **Worlds:** open or finish each one, or win a number of its levels. The plants and upgrades of those levels come with them, as in the game.
* **Skip the Original Game:** the levels that PvZ2 itself has count as won, such as 1 to 25 of 35 in Ancient Egypt. Newer levels and worlds stay for you to play. A list
  shows you every world first.
* **Premium plants,** with their pictures.
* **Coins and gems:** up to 999,999,999 coins and 9,999,999 gems. The window shows what you have now and what you will have.

Cheats count from the next Play.

## Toolbox

Options, Tools opens a window of its own with the tools that the game's makers have on their [website](https://pvzge.com/en/useful-tool/). Here they work without internet.

| Tool | What it is for |
|---|---|
| **Level Editor** | Build your own levels: board, waves, plants, even boss fights. **Save and Play** starts the game with your level |
| **Keybind Editor** | Choose which key does what. **Use and Play** gives your keys to the game |
| **Plant Decoding Assistant** | Suggests the next try in the plant code puzzle of the Arcade |
| **Save Editor** | Change your save or a file: plants, upgrades, garden and more. The old save is kept |
| **Almanac** | All plants and zombies with their texts and values. The plants move |

The first time, click **Get Ready**: the tools take the plants, zombies and pictures from your own game, so that everything fits its version. That takes about a minute.
Your levels are files that you can keep, share and open again.

## Good to Know

* Start the game with the launcher. Started by itself, the game has its own look.
* **Show Launcher on Startup** off: the game starts at once. Hold `Shift` while starting to see the launcher again.
* The Toolbox is shown by Microsoft Edge WebView2, a part of Windows 11 and of most PCs with Windows 10. If it is missing, the Toolbox tells you where to get it.
* While you play, the launcher runs unseen. When it ends, the game ends too.

## Build It Yourself

You need Windows 10 or 11, [MSYS2](https://www.msys2.org), Git and [Node.js](https://nodejs.org). The steps are in [CONTRIBUTING.md](CONTRIBUTING.md), and [docs/Releasing.md](docs/Releasing.md) says how the Setup and the
ZIP are made.

## Known Issues

* Tested on Windows 11. Windows 10 should work but is untested.
* The Toolbox is in English only, and it is for your version of the game: a plant that is only in a beta is not there.
* The programs are not code-signed, so SmartScreen warns the first time.
* Beta versions of the game are not supported. They may work; cheats and the new look may not.

## How It Works

The launcher is a small program in C. It starts the game with a private connection that only the two of them share, and through it gives the game our look
before the first picture appears. The same connection tells the launcher which worlds and plants the game has and hands over your cheats. The Toolbox shows the makers' own tools, with the lists and pictures of the game on your PC.

| Folder | What is in it |
|---|---|
| `src/launcher/` | the windows: start screen, Options, cheats, updates |
| `src/game/` | finding, getting and starting the game, and the save |
| `src/look/` | the scripts for the game: our look, the save, and what the Toolbox reads |
| `src/toolbox/` | the page of the Toolbox, around the makers' tools |
| `game/` | the version of the game that we tested, with its link and checksum |
| `logo/` | the logo and the icon |
| `scripts/` | building, checking and releasing |
| `tests/` | the tests |
| `docs/` | how it works, testing, a new game version, releasing |

**[docs/Architecture.md](docs/Architecture.md) explains it from the start.**

## Contributing

Fixes and ideas are welcome. [CONTRIBUTING.md](CONTRIBUTING.md) has the steps, [RULEBOOK.md](RULEBOOK.md) our standards, and [docs/Testing.md](docs/Testing.md) how to test
without touching your own save. Coding agents start at [AGENTS.md](AGENTS.md). Found a bug? Open an issue with `launcher.log`.

## Thanks

Thanks to the team of **PvZ2 Gardendless** for the game, and for its [tools](https://github.com/Gzh0821/pvzg_site), which are open source.

## License

Copyright 2026 Dumb Kid, under the [Apache License 2.0](LICENSE). The logo, the icon and the game belong to others: [NOTICE](NOTICE).

This is a fan project. It does not belong to the makers of PvZ2 Gardendless, to Electronic Arts or to PopCap.
