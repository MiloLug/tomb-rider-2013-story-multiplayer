# P2P connectivity knowledge

Research snapshot taken 2026-12-14 for the story co-op mod project. It covers how two players' game instances can connect when one hosts and neither has a static IP: NAT traversal, port mapping, ICE and signaling, relays, the Steam and EOS networking already inside the game, and overlay VPNs and tunnels. Facts about the game executable live in [../tr2013-modding-knowledge/](../tr2013-modding-knowledge/README.md); this directory links there instead of repeating them.

## Files

| File | Contents |
|---|---|
| [nat-traversal.md](nat-traversal.md) | NAT behaviour (RFC 4787), why hole punching works or fails, measured success rates, STUN wire format, a STUN client and hole-punch example, how to check your own network |
| [direct-reachability.md](direct-reachability.md) | Port forwarding, DDNS, UPnP/NAT-PMP from the mod (miniupnpc, libnatpmp examples), IPv6 |
| [ice-and-signaling.md](ice-and-signaling.md) | ICE with libjuice (join-code example) and GameNetworkingSockets, signaling channels including ngrok |
| [relays.md](relays.md) | TURN (Cloudflare credentials, credential endpoint example), iroh (example, pricing, self-hosted relay), libp2p |
| [steam-and-eos.md](steam-and-eos.md) | What the game's `steam_api.dll` and EOS SDK offer to a mod, with local facts and examples |
| [overlays-and-tunnels.md](overlays-and-tunnels.md) | Tailscale, ZeroTier, playit.gg, ngrok: commands and free-tier limits |
| [security.md](security.md) | IP exposure, join codes, keys, UPnP, input validation |
| [open-questions.md](open-questions.md) | Unverified claims and how to settle each one |
| [sources.md](sources.md) | Every URL used, by topic |

## Evidence labels

- **local**: read from the install on this machine (`D:\Games\Steam\steamapps\common\Tomb Raider`).
- **source**: read from a fetched page or repository file; URL in [sources.md](sources.md).
- **snippet**: seen only in a search-engine result summary; the page itself was not read.
- **unverified**: no source confirmed it.
- **not compiled**: every code block in this directory. None was built or run.

Claims without a label are **source**.

## Short answer

- A static IP is not needed. One side has to be reachable for the other's first packet. A dynamic public IP with a forwarded port works; CGNAT (the ISP's shared IP) is what blocks hosting.
- "Connect through ngrok, then switch to P2P" is signaling plus hole punching. ngrok has no UDP, so it can carry only the signaling (or a TCP fallback). A pasted join code does the same job without ngrok.
- Hole punching succeeded in about 70% of attempts in libp2p measurements, conditional on earlier setup stages (**snippet**). The notes plan for roughly 30% of pairs needing a relay (estimate).
- The game is 32-bit (**local**, [local-install.md](../tr2013-modding-knowledge/local-install.md)), so every library the mod links needs an x86 build.
- The game's `steam_api.dll` exports only the old `ISteamNetworking` P2P API (**local**). The game also ships EOS SDK 1.14.2 and runs its own multiplayer as RakNet over EOS P2P; it has no Steam P2P transport (**analysis**, one access to the Steam context not classified; [networking.md](../tr2013-modding-knowledge/networking.md#transport)).

## Terms

| Term | Meaning |
|---|---|
| NAT | A router shares one public IP among LAN devices by rewriting ports. Outbound traffic passes; unsolicited inbound traffic is dropped unless a mapping exists. |
| CGNAT | Carrier-grade NAT: the ISP puts many customers behind one shared public IP, so the home router has no public IP. A WAN address in `100.64.0.0/10` is the usual sign. |
| Mapping, filtering | How a NAT picks the public port for an outbound flow, and which inbound packets it lets through. Defined in [nat-traversal.md](nat-traversal.md). |
| Port forwarding | A static router rule that sends inbound traffic on a port to one LAN machine. |
| UPnP IGD, NAT-PMP, PCP | Protocols a program uses to ask the router for a port forwarding rule. PCP is the successor of NAT-PMP. |
| DDNS | Dynamic DNS: a hostname an update client keeps pointed at the current public IP. |
| STUN | A server that replies with the public IP:port a request came from (RFC 8489). |
| Candidate | One address a peer might be reachable at: LAN, STUN-discovered public, or relay. |
| Signaling | Any channel that carries candidates between peers before they can talk directly. |
| Hole punching | Both peers send UDP to each other's public candidate, so each NAT treats the other's packets as replies. |
| ICE | Interactive Connectivity Establishment: gathers candidates, exchanges them through signaling, tests pairs, picks a working path. Used by WebRTC. |
| TURN | Relay server standardised for ICE; carries all traffic when no direct pair works. |
| Relay | Any server forwarding traffic between peers: TURN, iroh relays, Steam Datagram Relay, EOS relays, Tailscale DERP. |
| Overlay VPN | A virtual network (Tailscale, ZeroTier) giving each machine a private IP the other members can reach. |
| Tunnel | A service (ngrok, playit.gg) that gives the host a public address and forwards traffic to it over an outbound connection. |

## What is required

- One side must receive the other's first packet. In a host-as-server design only the host needs that; the client connects outbound, which passes any NAT.
- The network role and the game role are independent. If the client is reachable and the host is not, the client can listen and the host can dial; the game still treats the host as the server.
- A dynamic IP only means the address has to be sent each session or published through DDNS.

## Options

| # | Option | Mod implements | Third party | Host behind CGNAT | Player setup | File |
|---|---|---|---|---|---|---|
| A1 | Manual port forwarding, share IP | UDP listener | none | fails | host edits router | [direct-reachability.md](direct-reachability.md) |
| A2 | Port forwarding + DDNS | UDP listener | DuckDNS, No-IP | fails | host edits router, runs DDNS client | same |
| A3 | UPnP / NAT-PMP from the mod | mapping on start, removal on exit | none | fails | none, if the router allows it | same |
| A4 | IPv6 | dual-stack listener | none | works if both have IPv6 | maybe a firewall rule | same |
| B | STUN + ICE + signaling | ICE library, signaling | free STUN, a signaling channel | works for an estimated 70% of pairs | paste join codes, or none with a live channel | [ice-and-signaling.md](ice-and-signaling.md) |
| C1 | B + TURN | TURN config, credential endpoint | Cloudflare TURN + a server holding the key | works | as B | [relays.md](relays.md) |
| C2 | iroh | Rust component with a C ABI | n0 relays (rate-limited) or own relay | works | share an endpoint ID | [relays.md](relays.md) |
| C3 | Steam P2P via the game | calls into the game's Steam session | Valve | works | Steam friends | [steam-and-eos.md](steam-and-eos.md) |
| C4 | EOS P2P | EOS calls, own product or the game's | Epic | works | exchange product user IDs; the game's EOS DLL is confirmed only in the Steam build | [steam-and-eos.md](steam-and-eos.md) |
| D | Overlay VPN or tunnel | UDP listener | Tailscale, ZeroTier, playit.gg, ngrok | works | each player installs a tool, or the host runs an agent | [overlays-and-tunnels.md](overlays-and-tunnels.md) |

## Recommendation

Derived from the local facts above and the per-option files.

1. **Development:** plain UDP to an IP over LAN or Tailscale (D). The transport sits behind one interface in the mod so the options below swap in without touching game code.
2. **Release, no infrastructure:** libjuice ICE (C, no dependencies, x86 build via CMake) with Cloudflare STUN and a two-paste join code (B). libjuice gathers IPv6 host candidates itself. A UPnP mapping would need the agent pinned to the mapped port (`local_port_range_begin`/`end`) and a hand-written candidate line in the join code (**unverified**). An estimated 70% of pairs connect. libjuice gives raw datagrams, so the mod adds its own reliability layer.
3. **Release, everyone connects:** add Cloudflare TURN to the same libjuice setup (C1). This needs one small server or Cloudflare Worker that holds the TURN key and hands out short-lived credentials; the key must never ship in the mod.
4. **Steam-only alternative:** the old `ISteamNetworking` through the game's own Steam session (C3). No infrastructure and Valve relays included, but only Steam copies, a deprecated API, and the game itself reads no Steam P2P packets, so there is no channel to collide with. Settle with the checks in [open-questions.md](open-questions.md) before choosing it.
5. iroh (C2) replaces 2 and 3 with one dependency, at the cost of a Rust component and unchecked 32-bit Windows support. GameNetworkingSockets needs a live signaling channel and an x86 build with a crypto backend and protobuf, so it ranks below libjuice for this mod.

## Not researched

Photon, Unity Relay, Discord's networking, PeerJS's hosted server, ENet over a custom socket, libdatachannel, coturn, Cloudflare Tunnel, Radmin VPN, Hamachi, cpp-libp2p, Cloudflare Workers free-tier limits.
