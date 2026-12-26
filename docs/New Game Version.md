# New Game Version

What to do, in detail. The short table is in the [Rulebook](../RULEBOOK.md#1-when-a-new-version-of-the-game-comes-out).

## Where New Versions Appear

The makers release here: [PvZ2-Gardendless-GitHubLevels](https://github.com/NanGarden31415926/PvZ2-Gardendless-GitHubLevels/releases). Our check looks
there every day. By hand:

```powershell
.\scripts\release\Check-Game-Versions.ps1
```

**Stable** means: not marked as a pre-release, and a plain number, such as `v0.16.31`. Everything else is a beta.

## What to Compare

| Part | Why it matters |
|---|---|
| The settings page and the title's buttons | Our look is built on their names |
| Worlds, levels and the way between them | The cheat window reads them from the game; a new kind of place could be missed |
| The names in the save | The cheats write them |
| `package.json` in `app.asar` | In 0.16.44 the code of the program is packed differently. The F9 manager refuses that, our way does not |

## What 0.16.44 (Beta) Changes, Compared with 0.16.31

One more plant (Baby Lightning Reed), four unfinished ones, Ancient Egypt with levels 36 to 42, pool lawns, accounts and an online versus mode. The
settings page is the same, and our look fits.
