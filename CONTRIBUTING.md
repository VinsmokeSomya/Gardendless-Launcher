# Contributing

Thanks for helping. Our standards are in [RULEBOOK.md](RULEBOOK.md). If you use an AI agent, point it at [AGENTS.md](AGENTS.md).

## Report a Problem

Open an issue and say what you did, what happened, and what you expected. Name the versions at the lower right of the launcher.

## Build It

You need Windows 10 or 11 and [MSYS2](https://www.msys2.org) with the packages `mingw-w64-clang-x86_64-clang`, `-cmake` and `-ninja`. The page of the
Toolbox also needs Git and [Node.js](https://nodejs.org) 22.13 or later. In PowerShell:

```powershell
$env:Path = "C:\msys64\clang64\bin;$env:Path"   # the compiler, for this window
.\scripts\build\Build-Toolbox.ps1                 # once, and after a change in src\toolbox
cmake --preset x64
cmake --build --preset x64
ctest --test-dir build\x64
```

The program is then `build\x64\Gardendless Launcher.exe`. For a test, give it and the game folders of their own, so that your save stays as it is:

```powershell
$env:GARDENDLESS_LAUNCHER_DATA = "$PWD\build\test\launcher"
$env:GARDENDLESS_GAME_DATA = "$PWD\build\test\game"
```

## Change Something

1. For more than a small fix, open an issue first, so that we agree before you do the work.
2. Make the smallest change that does it. One pull request, one topic.
3. Run `.\scripts\Check-Repo.ps1` in PowerShell.
4. Show that it works: a picture, or a log line. Say what you did not test.

By contributing, you agree that your work is under the Apache License 2.0, as its section 5 says. Do not add code that you may not give away under
that license, and nothing from the game.
