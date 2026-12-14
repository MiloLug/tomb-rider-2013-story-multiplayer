# Security

Risks that come with each connection option, and what the mod does about them.

## IP exposure

- Direct paths (A1 to A4, B, Tailscale) show each player's public IP to the other. An ICE join code already contains the host's public IP in its STUN candidate, so a code posted in a public channel publishes the IP.
- Steam Datagram Relay hides IP addresses (Valve's docs). TURN, iroh relays and EOS relays carry the traffic, but ICE and iroh still try direct paths that reveal addresses unless the mod restricts candidates to relays (`ICE_Enable_Relay` in GameNetworkingSockets, relay-only setups elsewhere: **unverified** per library).

## Join codes and room secrets

- A join code lets the holder connect; it is shared privately, expires, and is valid for one session.
- Anything compiled into the mod (a room secret, a DDNS token, an API key) is readable by every player who has the mod. Cloudflare's TURN key stays on a server for this reason ([relays.md](relays.md#credentials)).
- Signaling over public relays (Nostr, MQTT, trackers) is readable by anyone, so candidates are encrypted and authenticated with a key derived from the join code.

## Port mappings

UPnP has no authentication. The mod maps only its own port, with a lease, and removes it on exit ([direct-reachability.md](direct-reachability.md#security)). A forwarded port stays open to the whole internet while the game runs.

## Overlay VPN sharing

A Tailscale share grants the friend access to the shared machine only, and shared machines are quarantined (they cannot start connections) by default ([overlays-and-tunnels.md](overlays-and-tunnels.md#sharing-the-hosts-machine-with-a-friend)). Joining a friend to the whole tailnet grants more than the game needs.

## Input from the network

The mod receives network data inside the game process. Every message is length-checked and validated before it touches game state: a malformed packet from a peer must not crash the host or write outside a buffer. Peers are identified by the transport (ICE session, SteamID, EOS product user ID, iroh endpoint ID), and the host accepts only the peer it invited.
