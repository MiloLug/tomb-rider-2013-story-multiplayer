# Open questions

## Unverified

| Question | How to settle it |
|---|---|
| Does `patch3.000.tiger` (ID 69) override a modded `patch2.000.tiger` (ID 67) for the same resource? | List patch3's 17 hashes, install a mod touching one, check in game or with HookTool file logging |
| Is the Epic exe byte-identical to Steam's? | Compare SHA-256 against `f36b8dd2...d618f5` on an Epic install |
| GOG exe and archive layout | Inspect a GOG install |
| Does the `2022-09-22` PDB match this exe? | Compare its GUID and age with `6184FF4BF74F48B1870934914AED73FC` / 1 |
| What changed in the 2022-09-22 build | SteamDB patch notes (blocked to fetching) |
| Which DLC each `PACK4..PACK8` holds | Extract and inspect |
| Mac and Linux ports: shared data files? | Inspect a Feral install |
| Multiplayer matchmaking alive in 2026 | Try matchmaking |
| Locale mask bit meanings in `.tiger` entries | Compare entries across language archives |
| Bink and Scaleform UI modding | No source found |
| Contents of Nexus pages | Read them in a browser (403 to fetching) |
| Goldberg emulator workaround for HookTool | Not tested here |

## Build choice for the co-op project

1. Stay on Steam build 9573671 (recommended). HookTool RVAs, TombRaiderVR and the 2022 PDB all fit it. A Steam update can break RVA-based hooks, so keep a backup of `TombRaider.exe` and check its SHA-256 at hook start.
2. Roll back to beta branch `Build743`. Gains the IGCS freecam and 2013-era Cheat Engine tables; loses the current tools, verified RVAs and the matching PDB.
