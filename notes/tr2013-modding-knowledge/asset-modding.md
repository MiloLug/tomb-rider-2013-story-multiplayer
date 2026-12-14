# Asset modding

Archive layout is in [archive-format.md](archive-format.md).

## TrRebootModTools (main toolset)

- Repo: https://github.com/arcusmaximus/TrRebootModTools (MIT, 47 stars, last push 2026-06-25, 147 commits). Docs: [Documentation.md](https://github.com/arcusmaximus/TrRebootModTools/blob/main/Documentation.md).
- Downloads: https://www.nexusmods.com/shadowofthetombraider/mods/185 (link from the repo README). The Nexus page "TR2013 Modding Tools" is https://www.nexusmods.com/tombraider2013/mods/112 (**snippet**).
- Supports TR2013, ROTTR and SOTTR. For TR2013 only the GOTY edition (Steam, Epic) is supported; the Xbox-store Definitive Edition is not.
- Credits: alphaZomega (file format descriptions), Ekey (CDCE TIGER Tool).

| Component | Purpose |
|---|---|
| Extractor | Browse and extract resources and files; textures come out as DDS, `locals.bin` as JSON, `.mul` as `.wav` + `.json` subtitles + `.trXcineanim` |
| Mod Manager | Install, uninstall, temporarily disable mods; converts DDS back to the game format without quality loss |
| Blender addon `io_scene_tr_reboot.zip` | Import/export meshes, skeletons, cloth, hair, animations; requires Blender 5.0 or later |
| SoundConverter | `.wav` to `.trXsound` / `.mul`; needs FMOD Designer 4.36.04 installed |
| HookTool | Live file and animation logging, live mod reload, material editing (details in [code-modding.md](code-modding.md)) |
| Binary templates | ImHex and 010 Editor templates, including `tr9` lists |

### How TR2013 mods are installed

- The manager backs up `patch2.000.tiger` and replaces it with a rebuilt one containing all installed mods. For Japanese system UI with `jcontent.000.tiger` present, it uses `jcontent.000.tiger` instead.
- Deleting a mod's files does not uninstall it; uninstall through the manager or restore the backup (Nexus mod pages, **snippet**).
- Nexus mod pages advise using the tool version from the time a mod was made when a mod breaks with a newer tool (**snippet**).

### Mod package layout

- A folder or `.zip/.7z/.rar`. Dragging a folder onto the manager reinstalls it in place, which suits iteration.
- Resources (meshes, DDS textures) can sit in any subfolders. No `.drm` files are needed; the manager adds references.
- Files keep their original path from `pc-w\` (for example `pc-w\local\locals.bin`).
- Large files can ship as an IPS32 patch: same path and name plus `.ips32`.
- Variations (for example colour variants) are subfolders; the manager shows a picker on install.

### What can be modded in TR2013

| Area | Status | TR2013 details |
|---|---|---|
| Meshes, textures | yes | Generate mipmaps; match original compression. One texture can affect several outfits |
| Text | yes | `pc-w\local\locals.bin`; partial JSON with only changed entries is accepted |
| In-game animations | yes | `.trXanim` |
| Cloth physics | yes | Cloth strips and physics bones go into `laracroft.drm`, not the outfit; outfit skeleton must be rebuilt from the laracroft skeleton |
| Hair | yes | One Blender hair-curves object per part, keep the part count; game expects 16 vertices per strand (addon resamples); colour from `7827.dds` in `generalbank.drm` |
| Sound | yes | FMOD `.fsb` inside `.trXsound` (effects) and `.mul` (dialogue, music, cutscene audio) |
| Level geometry | partial | Import for viewing from `pc-w\streamlayers`; cannot add, move or remove level objects; collision import/export not available for TR2013 |
| Cutscene animation | no | Stored in `.mul` as `.trXcineanim`, not viewable or editable |
| Blend shapes | no | TR2013 has none |
| Scripts | no | `.trXscript` is listed as unexplored |
| Bink movies, Scaleform UI | **unverified** | Not covered by any tool docs found; outfit menu icons sit under `design\image resources\` |

Resource extensions use `X` for the game number: `.tr9*` is TR2013 (`.tr9objectref` root of a DRM, `.tr9model`, `.tr9modeldata`, `.tr9material`, `.tr9shaderlib` (DXBC), `.tr9anim`, `.tr9dtp` (generic data), `.tr9contentref` (lists of collectibles, outfit traits), `.tr9sound`, `.tr9script`).

## Other tools

| Tool | What it does | Notes |
|---|---|---|
| [TheIndra55/Yura](https://github.com/TheIndra55/Yura) | Bigfile browser and extractor, image and locale viewers | C#, GPL-3, last push 2026-06-01; many cdc games incl. TR2013; no repacking |
| [Ekey/CDCE.TIGER.Tool](https://github.com/Ekey/CDCE.TIGER.Tool) | Unpack TIGER, dump DRM | TR2013, ROTTR, SOTTR, Temple of Osiris, Avengers; no repacking; must be compiled |
| [gibbed/Gibbed.CrystalDynamics](https://github.com/gibbed/Gibbed.CrystalDynamics) (`bin_tr9`) | Original Xentax-era unpacker (`Gibbed.TombRaider9.Unpack`) | Drag a `.tiger` on it to get a `*_unpack` folder; repack **unverified** |
| [aman-11111/TR9-mod-tools](https://github.com/aman-11111/TR9-mod-tools) | Blender 2.7x addon `io_TR9_mod_tool`, injector into `patch?.000.tiger` / `PACK???.tiger` | Outdated; needs Ekey's DRM dumper and Gh0stBlade's `CDRM.exe`. Old workflow hit crashes above about 42 bone-weighted vertex groups per mesh (**snippet**) |
| Special K | Texture injection at runtime | Used by some Nexus texture mods with `inject=true`, `AllowUnsafeRefCounting=false` (**snippet**) |

Tools that do not support TR2013: Gh0stBlade/cdcEngineTools, Raq1/cdcEditor, TombRaiderModding/ModLoader (all Legend/Anniversary/Underworld era). No TR2013 Noesis plugin, 3ds Max script or QuickBMS script was found.

## Typical published mods

Outfits (Definitive Edition Lara model ports, Turning Point Edition), texture packs, translations, HUD and FOV fixes. Download counts and categories on Nexus are **snippet** only.
