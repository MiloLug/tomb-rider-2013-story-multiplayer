# Remote Lara models and skeletal animation — 2026-12-15

The user confirmed that both games now show partner coordinates and alive/dead state. They requested character models, then animation synchronization in the same iteration.

## Implemented

- A separate visual Lara instance per direct peer (up to three), created through `Instance::BirthObjectInstance` using the locally loaded Lara object. A private family replaces Player callbacks, optional component overrides omit modern gameplay components, action-graph/script introduction is disabled, and the animation graph is deactivated. Common/legacy engine components still initialize; this is not a claim that every possible asset side effect has been ruled out.
- Native GameShell update callback for engine mutations, salted handles for lifetime resolution, deferred `EnableRemove` cleanup, no-save object flag, distance/area/freshness checks. F10 disables models, F11 creates a local pose-following preview at world +X 200 units.
- Final skeletal matrices are captured and encoded as 12 int16 values per bone. Basis precision is 1/8192, translation relative to the avatar has precision 1/8 game unit. At most 256 bones. Matching object ID/model index/bone count is required before application; no pointers or native animation indices come from the network.
- Protocol v3 at that time ([shared-kills.md](shared-kills.md) adds channel 9 and protocol v4). Control and snapshots keep their 184-byte packet on Steam channel 7. Poses use channel 8, up to 20 Hz; fixed 1140-byte chunks contain 40 bones plus frame metadata. A 238-bone Lara uses six chunks (136,800 bytes/s per peer at 20 Hz, excluding transport overhead). A maximum 256-bone pose uses seven. Independent bounded reassembly per peer accepts only established, fresh links, matches the remote lifetime/area and atomically exposes complete frames. Partial frames expire after 250 ms, complete frames after 500 ms. Sequence wrap, reordered chunks and duplicate rejection are handled.
- A private copy of the `InstanceDrawable` primary vtable overrides BeforeDraw/Draw only on puppets. Final matrices are applied before the engine prepares rendering, with smoothed relative bone matrices and position. Previous matrices are updated to avoid motion blur from a locally generated rest pose. The global drawable vtable and executable instructions are unchanged.
- Remote death can be displayed as a skeletal pose without executing death/reload code locally. Local death/loading removes the puppets. Separate weapons, hair simulation, projectiles, damage, loot, enemies, puzzles and campaign persistence are not synchronized.

## Evidence and validation

All eight build checks pass: link, four-peer simulation, state capture, model position policy, animation codec/reassembly/capture, overlay, DLL/executable compatibility, shim loading. Tests cover failed guarded reads, changed instance/salt, invalid/oversized matrices and bone counts, truncation, duplicate/reordered/lost parts, mixed metadata, sequence wrap, respawn and expiration. Actual engine spawning/removal/drawing is not exercised by these tests.

Read-only live test on the user's running game: production `capture_probe.exe` returned `animation_probe: ok`, object **18**, model **0**, **238** render bones, area `ac_forest`, instance 177. A separate inspection showed model `numSegments` 179; the render skeleton at `Model+0x6c` overrides this to 238. Matrix translations are world-space and the first matrix matches the avatar position. Capture therefore uses the render skeleton count and subtracts the avatar position before quantization.

First F11 run of `20261215-0107`: native creation succeeded and the drawable callback applied 238 bones (`models: first animated draw`), followed by an immediate crash on the game thread. Windows exception `0xc0000005`, RVA **0x3100fd**, dump `TombRaider.exe.13100.dmp`; EAX was zero. `TriggerManager::Process` reads `Player+0x21a0` for assets with the player flag, but this visual instance intentionally has no Player. The legacy physics constructor (`0x120a30`, call at `0x120a79`) registers it through `AddTrackedObjectInstance` because Lara's asset has the tracking flag. Fix: `TriggerManager::RemoveTrackedObjectInstance` (`0x313d30`) in visual init, again after birth and on each model update. Its entry is now part of the executable gate and mutation regression test. The original asset and local player's controller remain unchanged. The failing run's log is preserved at `local-tmp/crash-v3-0107.log`.

Second F11 run of `20261215-0111`: the trigger crash did not recur; the preview remained active for about 45 seconds. The user reported a yellow triangle and Lara's yellow ponytail instead of a complete character. F11 removal then crashed at **0x57a610**, `PlayerSpawnManager::NotifyPlayerRemoved`: again a null Player, this time in the removal notification. Dump `TombRaider.exe.3124.dmp`, preserved log `local-tmp/crash-v3-0111.log`. The caller `0x33f910` is a game callback at vtable entry **0x97c524**. The new filter skips that callback only for salted handles in the mod's visual slots and forwards all others. It deliberately does not resolve components at this late cleanup stage: they have already been destroyed. Instructions remain unpatched; the data-table entry is changed atomically after executable verification.

Read-only inspection of the user's next running game confirmed another difference: the source drawable's **+0x48** points to the visible outfit RenderModelInstance. The default array entry refers to a different RenderMesh. Both have 238 bones, so bone-count equality alone cannot identify the visible model. The new code creates an independent PCDX11RenderModelInstance with the source's currently selected RenderMesh using factory **0x2200d0**. Its owned array entry is replaced and +0x48 selects that entry; the native drawable destructor retires it exactly once. Source material/GPU/matrix-state pointers are not copied. Bone constants are copied by value through **0x2fd910**, and the source's effective hidden-group mask is applied to the puppet. Rendering is suppressed if the source lifetime/mesh changes or a compatible pose is unavailable. Puppet skeleton preparation runs synchronously to avoid worker reads racing with pose writes. Data snapshot: `local-tmp/visual-source-0111.json`.

**Local preview passed on build 0124.** The user confirmed the full Lara model, movement/jump animations, and removal with a second F11 without a crash ("все работает!"). The log shows creation and independent outfit mesh selection at 01:26:18, 238-bone drawing, movement, F11 off at 01:26:51, the filtered Player removal notification, and subsequent successful player capture. Preserved at `local-tmp/preview-success-v3-0124.log`. Installed DLL hash matched the archive. A separate attempted window capture failed (`foreground window did not report a process id`); appearance confirmation is the user's observation, not an assistant screenshot.

**Two-player Steam test passed on build 0124.** Both users confirmed models, animation and F8 disconnect/reconnect work on both machines. The local log records a direct connection at 01:32:36, independent outfit instance creation and 238-bone animation reception; further engine removals/recreations resumed animation without a crash. A window capture also showed two complete Lara body models, `2/4 connected`, `Models 1, animated 1`, direct route and approximately 46 ms ping. Several minutes of forest traversal were observed. The preserved partial network log is `local-tmp/network-test-v3-0124.log` (through 01:36:56). The game restarted at 01:38:24 before the final log copy, so the subsequent startup log is separately preserved as `local-tmp/post-test-restart-v3-0124.log`. F8 reconnect success is confirmed by the users; that final sequence is not in the preserved partial log.

**Still unverified in-game:** cleanup on checkpoint reload while connected, long-session stability, different outfits and three/four players. The outfit is selected from locally loaded assets, not from remote appearance metadata. Weapons/impacts, shared world state and save persistence are still separate milestones.

## Next live test

Current tested artifact: `local-tmp/releases/trcoop-v3-20261215-0124.zip` (visible outfit and removal callback fixes). DLL SHA256: `693ee29831197560f4e708537fee13cb1eee758a6ce94a8d85fe4a3cfdbb96f1`. This directory is gitignored; compile with `tools/build.ps1 -Test -Game '<path>\TombRaider.exe'` on another machine. All eight checks passed for build 0124, including verification of the new render entry points and rejection of a modified removal callback table. Builds **0107 and 0111 are broken and superseded**, not stable fallbacks. Local F11 preview and two-player models/animation/reconnect passed. The checklist below is retained for regression testing; checkpoint reload and larger parties remain outstanding.

1. Close the game and replace the old test DLL with this v3 DLL. Start from Steam and continue the existing save.
2. Alone, outside the camp menu, press F11. Turn the camera to find the second Lara along world +X; walk/turn/jump. Expect `Models 1, animated 1` and `models: first animated draw` in `trcoop.log`.
3. F11 again must remove the preview. F10 off/on must not duplicate it. Reload checkpoint and repeat. If it crashes, preserve that run's `trcoop.log` before restarting (the log is recreated each launch).
4. Both players install the same v3 build. Connect with F6/F7 in the same area. Observe walking, turning, jumping, aim/fire body motion, death/reload, disconnect/reconnect. Body animation does not imply remote weapons or impacts exist.
5. Test three/four players only after the local preview and two-player lifecycle pass. Different outfits currently require compatible local assets; no asset selection or download is driven by the peer.

## Executable evidence (Steam build 9573671)

| RVA | Use |
|---|---|
| `0x3203c0` | cdecl `Instance::BirthObjectInstance(BirthParams*)`; 0x50-byte parameter layout |
| `0x321e04` | copies 50 DWORD component overrides from BirthParams+0x2c |
| `0x321800` | BirthParams flags bit 2 skips action-graph introduction |
| `0x1d5510` | cdecl RegisterObjectFamily; private key `0x54524350`, collision checked first |
| `0x13ff90`, `0x13f2eb` | UpdateLoopCallback registration and invocation (vtable slot 0) |
| `0xdd930`, `0x2ee6ca` | salted Instance resolution and copying pool identity into Instance+0x50 |
| `0x2f10d0` | EnableRemove, engine-owned deferred cleanup |
| `0x298400`, `0x1ce89d` | no-save ObjectComponent bit 0x400; initialization may clear it, so set again after birth |
| `0x2f96c0`, `0x2fe260` | instance movement and Euler rotation |
| `0x2f5990`, `0x2f4ff0` | transform/mesh component pool layouts and generation validation |
| `0x2f9910`, `0x2f98c8` | render matrices at TransformComponent+0x30, render skeleton override |
| `0x97b1b8` | InstanceDrawable primary vtable, 21 methods and a preceding RTTI locator; slots 10/13 BeforeDraw/Draw; secondary table at `0x97b210` |
| `0x2ecce0`, `0x2efc40` | original draw functions retained by wrappers |
| `0x313d30`, `0x120a79`, `0x3100fd` | detach tracked trigger participant; automatic legacy registration; first live crash caused by null Player |
| `0x97c524`, `0x33f910`, `0x57a610` | game removal callback table entry, notification wrapper target, second live crash |
| `0x2200d0`, `0x96f854`, `0x96f804` | DX11 render-model-instance factory, instance/mesh vtables |
| `0x91c310`, `0x22dc00` | RenderModelInstance mesh at +0x1c; RenderMesh bone count from header +0x18/+0x8c |
| `0x2fd910`, `0x2f1200`, `0x2ebc20` | independently allocated bone constants; native ownership/retirement of render instances |

The native function entries, critical layout instructions and drawable vtable targets are gated by executable checks. No external input selects native code addresses.
