# Sources

Retrieved 2026-12-14. Pages marked (snippet) were seen only as search-result summaries.

## Standards

- RFC 8489, STUN: https://www.rfc-editor.org/rfc/rfc8489
- RFC 4787, NAT behavioural requirements for UDP: https://www.rfc-editor.org/rfc/rfc4787
- RFC 5128, P2P communication across NATs: https://www.rfc-editor.org/rfc/rfc5128

## NAT traversal and measurements

- Tailscale, How NAT traversal works (snippet): https://tailscale.com/blog/how-nat-traversal-works/
- Tailscale, NAT traversal improvements pt. 1 (snippet): https://tailscale.com/blog/nat-traversal-improvements-pt-1
- APNIC, The nature of NATs (snippet): https://blog.apnic.net/2022/04/19/how-nat-traversal-works-the-nature-of-nats/
- APNIC, NAT notes for nerds (snippet): https://blog.apnic.net/2022/04/26/how-nat-traversal-works-nat-notes-for-nerds/
- Trautwein et al., decentralized NAT traversal measurement (snippet): https://arxiv.org/abs/2510.27500
- ProbeLab, Can libp2p punch through NATs? (snippet): https://probelab.io/blog/can-libp2p-punch-through-nats/
- ProbeLab, IPFS Thing talk (snippet): https://probelab.io/talks/libp2p-nat-hole-punching-success-rate/
- punchr measurement tool (snippet): https://github.com/libp2p/punchr

## CGNAT and IPv6

- Carrier-grade NAT (snippet): https://wikipedia.com/wiki/Carrier-grade_NAT
- CGN detection study, arXiv 1704.01296 (snippet): https://arxiv.org/pdf/1704.01296.pdf
- No-IP, why CGNAT breaks remote access (snippet): https://blog.noip.com/why-cgnat-breaks-traditional-remote-access
- Google IPv6 statistics (snippet): https://www.google.com/ipv6/statistics.html
- APNIC, Google hits 50% IPv6 (snippet): https://blog.apnic.net/2026/04/28/google-hits-50-ipv6

## Port mapping and DDNS

- miniupnpc headers: https://raw.githubusercontent.com/miniupnp/miniupnp/master/miniupnpc/include/miniupnpc.h, https://raw.githubusercontent.com/miniupnp/miniupnp/master/miniupnpc/include/upnpcommands.h
- libnatpmp header: https://raw.githubusercontent.com/miniupnp/libnatpmp/master/natpmp.h
- MiniUPnP project (snippet): https://miniupnp.tuxfamily.org/
- OpenWrt UPnP setup (snippet): https://openwrt.org/docs/guide-user/firewall/upnp/upnp_setup
- pfSense UPnP and PCP (snippet): https://docs.netgate.com/pfsense/en/latest/services/upnp.html
- DuckDNS spec: https://www.duckdns.org/spec.jsp
- IONOS free DDNS overview (snippet): https://www.ionos.com/digitalguide/server/tools/free-dynamic-dns-providers-an-overview
- No-IP game server guide (snippet): https://www.noip.com/support/knowledgebase/how-to-setup-and-host-your-own-video-game-server

## ICE libraries and signaling

- libjuice: https://github.com/paullouisageneau/libjuice, https://raw.githubusercontent.com/paullouisageneau/libjuice/master/include/juice/juice.h, https://raw.githubusercontent.com/paullouisageneau/libjuice/master/test/connectivity.c
- GameNetworkingSockets: https://raw.githubusercontent.com/ValveSoftware/GameNetworkingSockets/master/README_P2P.md, https://raw.githubusercontent.com/ValveSoftware/GameNetworkingSockets/master/BUILDING.md, https://raw.githubusercontent.com/ValveSoftware/GameNetworkingSockets/master/examples/trivial_signaling_client.h, https://raw.githubusercontent.com/ValveSoftware/GameNetworkingSockets/master/examples/trivial_signaling_client.cpp, https://raw.githubusercontent.com/ValveSoftware/GameNetworkingSockets/master/tests/test_p2p.cpp, https://raw.githubusercontent.com/ValveSoftware/GameNetworkingSockets/master/include/steam/steamnetworkingtypes.h, https://raw.githubusercontent.com/ValveSoftware/GameNetworkingSockets/master/include/steam/isteamnetworkingsockets.h
- Trystero (snippet): https://github.com/dmotz/trystero
- MDN, WebRTC signaling (snippet): https://developer.mozilla.org/en-US/docs/Web/API/WebRTC_API/Signaling_and_video_calling

## Relays

- Cloudflare TURN: https://developers.cloudflare.com/realtime/turn/, https://developers.cloudflare.com/realtime/turn/generate-credentials/, https://developers.cloudflare.com/realtime/turn/faq/
- iroh: https://github.com/n0-computer/iroh, https://docs.rs/iroh/latest/iroh/, https://docs.rs/iroh/latest/iroh/endpoint/struct.Endpoint.html, https://www.iroh.computer/pricing, https://docs.iroh.computer/concepts/relays, https://docs.iroh.computer/iroh-services/relays/self-hosted
- iroh-ffi: https://github.com/n0-computer/iroh-ffi

## Steam and EOS

- Steamworks ISteamNetworkingMessages: https://partner.steamgames.com/doc/api/ISteamNetworkingMessages
- Steamworks ISteamNetworking: https://partner.steamgames.com/doc/api/ISteamNetworking
- Steamworks networking overview: https://partner.steamgames.com/doc/features/multiplayer/networking
- Steamworks steamnetworkingtypes: https://partner.steamgames.com/doc/api/steamnetworkingtypes
- EOS without an Epic account, Unreal forum (snippet): https://forums.unrealengine.com/t/how-to-implement-eos-without-the-need-of-epic-account-for-players/2698491
- EOS multiplayer page (snippet): https://onlineservices.epicgames.com/multiplayer
- eos-sys Rust bindings (snippet): https://docs.rs/eos-sys/0.1.0/eos_sys/type.EOS_P2P_SendPacketOptions.html, https://docs.rs/eos-sys/0.1.0/eos_sys/type.EOS_ERelayControl.html
- Epic docs that returned empty pages to fetching: https://dev.epicgames.com/docs/game-services/p-2-p, https://dev.epicgames.com/docs/game-services/eos-connect-interface

## Overlays and tunnels

- Tailscale sharing: https://tailscale.com/kb/1084/sharing
- Tailscale CLI: https://tailscale.com/kb/1080/cli
- Tailscale pricing (snippet): https://tailscale.com/pricing?plan=personal, https://tailscale.com/blog/pricing-v4
- ZeroTier pricing (snippet): https://docs.zerotier.com/pricing, https://freetier.co/directory/products/zerotier
- playit.gg: https://playit.gg/, https://playit.gg/support, https://playit.gg/support/playit-premium, https://playit.gg/support/satisfactory-windows
- playit.gg free-tier reply and traffic thread (snippet): https://www.trustpilot.com/review/playit.gg?page=4, https://discuss.playit.gg/t/traffic-limits/5574
- ngrok: https://ngrok.com/docs/gateway/tcp.md, https://ngrok.com/docs/agent/cli/, https://ngrok.com/docs/pricing-limits.md, https://ngrok.com/docs/gateway/domains/tcp-addresses.md
- ngrok TCP verification announcement (snippet): https://ngrok.com/blog/tcp-endpoints-require-verification

## Local

- Game install: `D:\Games\Steam\steamapps\common\Tomb Raider` (`steam_api.dll`, `EOSSDK-Win32-Shipping.dll`, `TombRaider.exe`).
- Exe facts: [../tr2013-modding-knowledge/local-install.md](../tr2013-modding-knowledge/local-install.md).
