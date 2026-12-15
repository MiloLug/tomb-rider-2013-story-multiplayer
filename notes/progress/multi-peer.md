# Multi-peer transport — 2026-12-14

## Implemented

- `Peers` owns three independent `Link` instances. Calling another friend no longer resets the existing connection. A full table refuses another peer without evicting anyone; idle and unanswered slots are reusable.
- F7 accepts the first displayed invitation. F8 dismisses that invitation without disconnecting other players; with no invitation, it disconnects all links. Rejected callers remain muted across slot reuse (bounded 16-entry history, 60 seconds after their last attempt).
- The panel and log identify each connection independently. Local shots go to every connected peer; the square also reflects any directly connected peer's shot.
- Steam callback requests use a bounded, deduplicated FIFO instead of a single overwritten ID. Non-friend requests are filtered before entering the queue.
- Unknown packet types, non-boolean firing flags, nonzero reserved bytes, null data and sender zero are rejected. Only a valid call from an unknown peer can allocate a connection slot.
- Packet layout is unchanged by this change. Protocol: see [shared-kills.md](shared-kills.md) for the current version. Old builds can still form one link but cannot participate with three simultaneous peers.

This is **not a shared campaign session**: no host, roster, automatic mesh, remote player spawning, world replication or shared persistence exists yet. The limit of four describes a fully connected transport test, not a global party-size enforcement mechanism. Different machines can have different sets of peers.

## Verification on this machine

Portable Zig 0.17.1 was downloaded into ignored `local-tmp/tools/zig/`; the archive SHA-256 matched the value documented in the setup notes. Build command:

```powershell
& ./tools/build.ps1 -Test -Game 'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider\TombRaider.exe'
```

All five checks passed: `link_test`, `peers_test`, `overlay_test`, `dll_test`, `load_test`. `dll_test` accepted this installation's executable. `peers_test` covers a six-link mesh of four endpoints, shot delivery, silence/recovery, disconnect/rejoin, capacity, duplicate calls, invitation rejection across slot reuse, malformed packets, and callback queue bursts/overflow/wraparound.

No live multi-account Steam test or gameplay test of this revision has run. The existing DLL in the game folder has not been overwritten. Output: `local-tmp/out/faultrep.dll`.

## Live transport test

1. Use the same new DLL on each test machine. Preserve an existing mod DLL before changing the installation; never overwrite another mod's proxy.
2. With two Steam friends, call and accept in the menu, then fire in a loaded level. Verify the per-peer route and ping and both blue squares.
3. Add two more friends. Connect all six pairs; every panel should report `4/4`. Simultaneous incoming calls must each be displayed and accepted.
4. Disconnect one player: the other three stay connected. Rejoin; then interrupt one player's network for more than 3 seconds and restore it. Verify only that player's links become lost and recover.
5. To test rejection without dropping existing links, start with two connected players and have a third call one of them. Dismiss the call with F8. The original link must remain connected and the rejected call must stay muted.
6. Collect `trcoop.log` from every machine and record the displayed build id. Direct versus relay operation is still unverified between accounts.

## Next implementation gates for seamless story co-op

1. **Safe remote character lifecycle.** Validate the second-player spawn, remote/controller flags, viewport preservation, removal, death and reload paths in a story level. The research identifies unsafe controller indexing and null dereferences; do not enable spawning for ordinary users before these are resolved.
2. **Authoritative party protocol.** Host-owned roster and campaign ID, per-connection session nonce, build/capability negotiation, explicit join/reject/leave, and a loading/checkpoint barrier. Bump the protocol when the wire format changes. Losing the host pauses campaign commits; host migration is a later feature.
3. **Replication.** Host simulates enemies, puzzles and story triggers. Clients send player input/actions. Replicate remote movement and animation, health/death, object state and streaming transitions; use stable intro IDs rather than process pointers. Late join needs an initial snapshot before live updates.
4. **Durable progress for every player.** A separate co-op campaign save namespace per Steam account, keyed by campaign ID; retain the player's solo saves. Define shared story/checkpoint state separately from per-player inventory/skills. Verify the game's save serializer and load path across machines before applying any received save.
5. **Checkpoint commit protocol.** At a safe checkpoint, the host produces a versioned snapshot and monotonically increasing revision. Transfer in bounded chunks with size/integrity validation, persist a temporary file locally, then atomically replace the last valid co-op checkpoint and acknowledge the durable revision. Track each member's last acknowledged revision and resynchronize after reconnect. Never treat network receipt alone as persistence; never blindly overwrite `profile.dat` or merge arbitrary save bytes.
6. **Gameplay acceptance.** Two then four machines: join mid-level, collect progression rewards, solve a puzzle, trigger a cinematic, die/revive/reload, change area, quit every process and resume the same campaign on each account. Add network interruption and incomplete-save recovery tests. These are required before claiming seamless co-op or shared progress works.

The existing [co-op map](../tr2013-modding-knowledge/coop-map.md) and [save research](../tr2013-modding-knowledge/world-and-saves.md) document unresolved engine behavior. Shared save persistence has not been implemented by this transport change.
