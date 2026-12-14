# Tomb Raider (2013) modding knowledge

Research snapshot taken 2026-12-14 for the story co-op mod project. It covers the PC game (Steam GOTY edition, appid 203160) and how other storefront builds differ. Everything here was gathered by reading the local install, the source of public tools, and web pages; nothing was built or run against the game.

## Files

| File | Contents |
|---|---|
| [local-install.md](local-install.md) | The Steam install on this machine: exe facts, hashes, PDB id, archives, registry, saves |
| [archive-format.md](archive-format.md) | `.tiger` archive layout and how the game finds resources |
| [asset-modding.md](asset-modding.md) | TrRebootModTools and older tools, mod packaging, what can and cannot be modded |
| [code-modding.md](code-modding.md) | Hooking the current exe, known RVAs, symbols, networking stack, co-op prior art |
| [versions-and-storefronts.md](versions-and-storefronts.md) | Patch history, version pinning, Steam/Epic/GOG/MS Store/Mac/Linux |
| [community-and-legal.md](community-and-legal.md) | Hubs, tutorials, publisher policy |
| [open-questions.md](open-questions.md) | Unverified claims and the build choice for the co-op project |

## Evidence labels

- **local**: read from the install on this machine (`D:\Games\Steam\steamapps\common\Tomb Raider`).
- **source**: read from a fetched page or repository file; URL given.
- **snippet**: seen only in a search-engine snippet; the page itself returned 403 (Nexus Mods, Tomb Raider Forums, SteamDB, PCGamingWiki, ModDB, Reddit all blocked fetching).
- **unverified**: no source confirmed it.

Claims without a label are **source**.

## Short answer

- The Steam build on this machine (buildid 9573671, exe SHA-256 `f36b8dd2bd74d48c14bf910ad9bd4ac9f4024433523ffc7e46d5c85c3dd618f5`) is the build current tools target.
- Asset modding: [arcusmaximus/TrRebootModTools](https://github.com/arcusmaximus/TrRebootModTools) (extractor, mod manager, Blender addon, hook tool).
- Code modding: no framework exists. Two projects hook this exact exe: TrRebootModTools' `Tr2013Hook` and [farmerarmor/TombRaiderVR](https://github.com/farmerarmor/TombRaiderVR). Debug symbols for a 2022-09-22 build are listed publicly.
- Story co-op: no prior art found.
