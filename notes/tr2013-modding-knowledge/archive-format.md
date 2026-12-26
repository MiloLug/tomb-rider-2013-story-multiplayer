# `.tiger` archive format (TR2013 PC)

Sources: hex dumps of the local archives (**local**) and `Shared/Cdc/Tr2013/Tr2013Archive.cs` and `Tr2013ArchiveSet.cs` in [TrRebootModTools](https://github.com/arcusmaximus/TrRebootModTools).

## Header (52 bytes)

| Offset | Size | Field | Example (`patch3.000.tiger`) |
|---|---|---|---|
| 0 | 4 | magic `TAFS` | `54 41 46 53` |
| 4 | 4 | version: 3 in every archive dumped; the tool expects 3 | `03 00 00 00` |
| 8 | 4 | part count (`bigfile` has 4: `.000` to `.003`) | `01 00 00 00` |
| 12 | 4 | file entry count | `11 00 00 00` (17) |
| 16 | 4 | archive ID | `45 00 00 00` (69) |
| 20 | 32 | platform, zero-padded | `pc-w` |

## Entry (16 bytes, from offset 52)

| Offset | Field |
|---|---|
| 0 | name hash (u32) |
| 4 | locale mask (u32); `0xFFFFFFFF` on language-neutral entries, values like `0xFFFF3100` on others |
| 8 | size (u32) |
| 12 | packed offset (u32) |

Packed offset decoding (from `Tr2013Archive.cs`): `offset = packed & 0xFFFFF800`, `archiveId = (packed >> 4) & 0x7F`, `part = packed & 0xF`. Data is 2 KiB aligned.

The field order of hash, locale and size is inferred from the bytes. The decode checks out on two samples: the first `patch3` entry `0x00000C50` gives archive ID 69, part 0, offset `0x800`; the second `bigfile` entry `0x4D4B0003` gives archive ID 0, part 3. The meaning of individual locale bits is **unverified**.

## Archives on this install (local)

| Archive | ID | Parts | Entries |
|---|---|---|---|
| `bigfile.000.tiger` | 0 | 4 | 6759 |
| `bigfile_ENGLISH.000.tiger` | 0 | 1 | 8641 |
| `bigfile_JAPANESE.000.tiger` | 0 | 1 | 8642 |
| `bigfile_RUSSIAN.000.tiger` | 0 | 1 | 8618 |
| `DLC\PACK4..PACK8.000.tiger` | 4..8 | 1 | 16, 55, 19, 30, 87 |
| `title.000.tiger` (+ `_ENGLISH`, `_RUSSIAN`) | 64 | 1 | 3741 (11, 11) |
| `patch.000.tiger` (+ `_ENGLISH`, `_RUSSIAN`) | 65 | 1 | 3658 (1, 1) |
| `jcontent.000.tiger` (+ `_ENGLISH`, `_JAPANESE`) | 66 | 1 | 177 (0, 1) |
| `patch2.000.tiger` (+ `_ENGLISH`, `_RUSSIAN`) | 67 | 1 | 160 (0, 0) |
| `patch3.000.tiger` | 69 | 1 | 17 |

ID 68 is not present on this install.

## How the game resolves data

- The exe hardcodes the archive names listed in [local-install.md](local-install.md) and loads the `DLC\PACK*` archives. Archives are children of a `MultiFileSystem` (HookTool mounts extra ones through `MultiFileSystem::AddChild`). No source or exe string found indicates loose-file loading.
- TR2013 archives have no `.nfo` companion files (ROTTR and SOTTR do, and there the archive with the higher `.nfo` version wins).
- Archives store only name hashes. Tools resolve names from lists: TrRebootModTools ships `Extractor/TR2013_PC_Release.list` and `Tr2013Hash.cs`; Yura uses `.txt` lists in a `FileLists` folder.
- TrRebootModTools sorts archives with ID up to 67 by ID, then appends the rest (patch3, ID 69). Whether the game lets patch3 override patch2 for the same resource is **unverified**. Of `bigfile`, `title`, `patch` and `patch2` the later one wins for a level file (**local**: node numbers read in the running game fit that version only); `tools/tr_files.py` reads them so and takes patch3 and jcontent last.
- Content types inside archives: *resources* (ID only: meshes, textures, materials, animations) and *files* (path and name: `.drm` collections, `.mul` streams, `locals.bin`, sound). A `.drm` lists the resources an object needs and where they live; it does not contain them, and many `.drm` share one resource.
