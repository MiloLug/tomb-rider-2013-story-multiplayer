# Open questions

## Unverified

| Question | How to settle it |
|---|---|
| Is the Epic exe byte-identical to Steam's? | Compare SHA-256 against `f36b8dd2...d618f5` on an Epic install |
| GOG exe and archive layout | Inspect a GOG install |
| What changed in the 2022-09-22 build | SteamDB patch notes (blocked to fetching) |
| Which DLC each `PACK4..PACK8` holds | Extract and inspect |
| Mac and Linux ports: shared data files? | Inspect a Feral install |
| Multiplayer matchmaking alive in 2026 | Try matchmaking |
| Locale mask bit meanings in `.tiger` entries | Compare entries across language archives |
| Bink and Scaleform UI modding | No source found |
| Contents of Nexus pages | Read them in a browser (403 to fetching) |
| Goldberg emulator workaround for HookTool | Not tested here |

## Settled by static analysis

| Question | Answer |
|---|---|
| Does `patch3.000.tiger` override a modded `patch2.000.tiger`? | Yes for the same resource. `cdc::InitArchive` (`0x135550`) mounts `BIGFILE`, `TITLE`, `PATCH`, `PATCH2` (`JCONTENT` instead on a Japanese system), then `PATCH3`, each in front of the others, and `MultiFileSystem` serves the first hit (**analysis**). DLC archives mount later through `DLCSystemW32`; their position was not traced |

Runtime tests for the hook targets are in the `## Open` table of each topic note.

## Build choice for the co-op project

1. Stay on Steam build 9573671 (recommended). HookTool RVAs and TombRaiderVR both fit it. A Steam update can break RVA-based hooks, so keep a backup of `TombRaider.exe` and check its SHA-256 at hook start.
2. Roll back to beta branch `Build743`. Gains the IGCS freecam and 2013-era Cheat Engine tables; loses the current tools and verified RVAs.
