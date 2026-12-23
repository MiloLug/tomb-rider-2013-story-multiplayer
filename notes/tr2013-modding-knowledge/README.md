# Tomb Raider (2013) modding knowledge

Research snapshot taken 2026-12-14 for the story co-op mod project. It covers the PC game (Steam GOTY edition, appid 203160) and how other storefront builds differ. Everything here comes from reading the local install, static analysis of its exe, the source of public tools, and web pages; nothing was run against the game. Later in-game observations are marked **local** with their date.

## Files

| File | Contents |
|---|---|
| [local-install.md](local-install.md) | The Steam install on this machine: exe facts, hashes, archives, registry, saves |
| [archive-format.md](archive-format.md) | `.tiger` archive layout and how the game finds resources |
| [scene-format.md](scene-format.md) | Cutscene files, `.drm` collections, models and bone ids: layout, tools to read and write them, how the game applies a scene |
| [asset-modding.md](asset-modding.md) | TrRebootModTools and older tools, mod packaging, what can and cannot be modded |
| [code-modding.md](code-modding.md) | Hooking the current exe, known RVAs, networking stack, co-op prior art |
| [coop-map.md](coop-map.md) | What co-op needs, where each need hooks in, what blocks it |
| [player-and-instances.md](player-and-instances.md) | Instances, players, spawning a second Lara, health, inventory, allocator |
| [animation-camera-input.md](animation-camera-input.md) | Animation state, puppet replay, input, cameras |
| [world-and-saves.md](world-and-saves.md) | Frame loop, threads, pause, streaming, saves, death, world objects |
| [scripting-ai-debug.md](scripting-ai-debug.md) | Scripts, triggers, cinematics, AI, developer features |
| [networking.md](networking.md) | EOS transport, login, sessions, replication, co-op rules in the exe |
| [ui-render-loader.md](ui-render-loader.md) | DLL loading, frame hooks, overlay, menus, HUD, integrity checks |
| [types.md](types.md) | Full layouts of the structures, classes and enums the topic notes name |
| [addresses.csv](addresses.csv) | Function RVAs, signatures and first bytes: the functions the notes cite and the other methods of their classes; [tools/check-addresses.py](tools/check-addresses.py) verifies them against an exe |
| [versions-and-storefronts.md](versions-and-storefronts.md) | Patch history, version pinning, Steam/Epic/GOG/MS Store/Mac/Linux |
| [community-and-legal.md](community-and-legal.md) | Hubs, tutorials, publisher policy |
| [placed-npcs-and-kills.md](placed-npcs-and-kills.md) | Live solo session: placed vs runtime NPC ids, listener coverage, XP per kill, reload rollback, a main-menu heap hang |
| [open-questions.md](open-questions.md) | Unverified claims and the build choice for the co-op project |

## Evidence labels

- **local**: read from the install on this machine (`D:\Games\Steam\steamapps\common\Tomb Raider`).
- **source**: read from a fetched page or repository file; URL given.
- **snippet**: seen only in a search-engine snippet; the page itself returned 403 (Nexus Mods, Tomb Raider Forums, SteamDB, PCGamingWiki, ModDB, Reddit all blocked fetching).
- **analysis**: read in the code of the local exe without running it.
- **listed**: name, address or layout taken from the local exe's analysis; the body or the fields were not checked one by one.
- **observed**: seen in a live run of the game on this machine (probe, self-test or dump of the running game).
- **unverified**: no source confirmed it, or it is runtime behaviour nobody has observed.

Claims without a label are **source**.

## Short answer

- The Steam build on this machine (buildid 9573671, exe SHA-256 `f36b8dd2bd74d48c14bf910ad9bd4ac9f4024433523ffc7e46d5c85c3dd618f5`) is the build current tools target.
- Asset modding: [arcusmaximus/TrRebootModTools](https://github.com/arcusmaximus/TrRebootModTools) (extractor, mod manager, Blender addon, hook tool).
- Code modding: no framework exists. Two projects hook this exact exe: TrRebootModTools' `Tr2013Hook` and [farmerarmor/TombRaiderVR](https://github.com/farmerarmor/TombRaiderVR).
- Story co-op: no prior art found. The exe allows a second Lara and remote-player replay in principle; NPC sync, death handling and loading distant areas are the open blockers ([coop-map.md](coop-map.md)).
