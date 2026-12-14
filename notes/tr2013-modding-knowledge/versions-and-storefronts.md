# Versions and storefronts

## Steam editions

- One appid, 203160, named "Tomb Raider Game of the Year"; GOTY is not a separate app. Store API: https://store.steampowered.com/api/appdetails?appids=203160. Package 26016 "Tomb Raider" contains only app 203160.
- GOTY content per store page: Tomb of the Lost Adventurer, 6 single-player outfits, 8 MP maps, 4 MP characters.
- Survival Edition adds artbook, soundtrack, comic, map, Guerilla Skin outfit and 3 Hitman guns (https://vgcollect.com/item/40396). A "Survival Edition Bonus Content" DLC id 208816 appears on SteamDB (**snippet**). The local `Survival Edition Content` folder matches.
- Which DLC each `DLC\PACK4..PACK8` archive holds: **unverified**.

## Patch history (PC)

| Build | Date | Change | Source |
|---|---|---|---|
| 718.4, 722.3, 730.0, 732.1, 742.0 | 10 Mar to 12 Apr 2013 | Launch fixes; 730.0 adds 99 save slots and Last Campsite Save | https://www.wikiraider.com/index.php/Template:Tomb_Raider_(2013)_PC_Patches |
| 743.0 | 17 Apr 2013 | Restores registry editing of Stereo3D strength and depth | same |
| 748.0 | 23 May 2013 | Last 2013 patch | same |
| 829.0 | 18 Oct 2021 | Multiplayer moved to Epic Online Services; broke offline start; reverted the same day | https://steamcommunity.com/app/203160/discussions/0/3111416678613474661 |
| 838 | 18 Nov 2021 | 829.0 features back, offline fixed, Epic account linking optional (Options > Multiplayer) | Steam announcement for 391220/203160 |
| exe dated 2022-09-22 | | No public patch notes found; ships `patch3.000.tiger` | **local** |

- Rollback: Steam beta branch `Build743` (named in the build 838 announcement). PCGamingWiki says 1.01.743.0 is the last build without UI scaling issues (**snippet**).
- DepotDownloader form: `-app 203160 -depot <id> -manifest <id>`; old manifest IDs live on SteamDB, which blocked fetching.

### Version pinning

Current-build tools (TrRebootModTools HookTool, TombRaiderVR, HUD-Fix-Plus) and the PDB dated 2022-09-22 target the current exe. IGCS freecam and 2013 trainers target 743-748. One install cannot serve both. Steam updates can change the exe and break RVA-based hooks; a backup of `TombRaider.exe` with its SHA-256 lets a hook detect the build.

## Other PC storefronts

| Store | What it sells | Modding status |
|---|---|---|
| Steam | GOTY, appid 203160 | Supported by all current tools; HookTool tested only here |
| Epic Games Store | GOTY; free in the trilogy giveaway until 6 Jan 2022 (Game Informer, **snippet**); https://store.epicgames.com/p/tomb-raider | TrRebootModTools manager and extractor support it; whether the exe equals Steam's is **unverified**; some mods reportedly fail on Epic (Nexus, **snippet**) |
| GOG | "Tomb Raider GOTY", DRM-free, single-player only (no MP content), changelog entry 28 Oct 2025; https://www.gog.com/game/tomb_raider_goty | Not mentioned by any tool; exe and archive layout **unverified** |
| Microsoft Store | "Tomb Raider: Definitive Edition", a different remaster; https://apps.microsoft.com/detail/bqxts0sx4w0n | Not supported by TrRebootModTools; Nexus article 12 says console and MS Store versions probably cannot be modded (**snippet**) |
| Square Enix store, Amazon, retail DVD | **unverified** | |

## macOS and Linux

- macOS: Feral port, 64-bit Metal since a July 2019 update; Steam has a `mac_1.0_32bit_only` beta branch.
- Linux: Feral native OpenGL port, released about 27 Apr 2016, delisted 15 Feb 2022 (licence expiry); existing owners can still install. https://www.gamingonlinux.com/2022/02/tomb-raiders-linux-port-from-feral-interactive-delisted-on-steam
- Neither port is supported by mod tools; whether they share data files with Windows is **unverified**.
- Windows build under Proton: ProtonDB platinum (327 reports); Steam Deck Verified, tested 17 Aug 2023 (SteamDB, **snippet**).

## Official support

No Steam Workshop (store API lists no Workshop category), no SDK, no official mod tools.

## Multiplayer status

No official server statement. EOS SDK is listed on SteamDB. Steam forum threads from May 2025 mention ranked matchmaking (**snippet**). Whether matchmaking works in 2026 is **unverified**.
