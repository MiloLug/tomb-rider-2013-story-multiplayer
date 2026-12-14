# Open questions

## Unverified

| Question | How to settle it |
|---|---|
| Does `GetISteamGenericInterface` on the game's `SteamClient017` return `ISteamNetworkingMessages`, and with which version string? | From an injected DLL, call `SteamClient()->GetISteamGenericInterface(SteamAPI_GetHSteamUser(), SteamAPI_GetHSteamPipe(), "<version>")` with version strings from a current Steamworks SDK header; non-null means available |
| Which Steam P2P channels does the game's RakNet layer read, and does it reject sessions it did not start? | Hook `ISteamNetworking::ReadP2PPacket`, `IsP2PPacketAvailable` and `AcceptP2PSessionWithUser` in the game's `SteamNetworking005` vtable and log the channel arguments during a multiplayer match |
| Does old `ISteamNetworking` traffic use Steam Datagram Relay on current Steam clients? | `GetP2PSessionState`'s relay flag is set for any relay, so it cannot tell; compare the remote address it reports with Valve relay (SDR point of presence) addresses during a relayed session |
| Does the game log in to EOS during a story session, with or without `-noepic`, and with which credential type? | Hook `EOS_Connect_Login` and log the options and result |
| Does the game's EOS peer-connection handler filter by socket ID? | Hook `EOS_P2P_AddNotifyPeerConnectionRequest` and read its options |
| Can a second EOS platform with another product's IDs run in the game process? | Test from an injected DLL with a registered test product |
| EOS 1.14.2 struct fields, `EOS_P2P_MAX_PACKET_SIZE`, `EOS_ERelayControl` values, `bDisableAutoAcceptConnection` | Read the SDK 1.14.2 headers (`eos_p2p_types.h`, `eos_connect_types.h`) |
| EOS relay bandwidth limits and terms for a mod of another publisher's game | Epic developer portal and EOS terms (pages are client-rendered or behind login) |
| libjuice: may the host gather before setting a remote description? Which thread runs callbacks? How long does the client's agent wait before `FAILED`? Does `juice_get_local_description` after gathering already contain the candidate lines (duplicating the join code's list)? | Read `agent.c` and the SDP generator; build libjuice x86 and run the join-code example between two machines with a 60 s paste delay |
| GameNetworkingSockets: public init and callback-pump names, TURN config format, whether ICE needs the WebRTC submodule | Read `steamnetworkingsockets.h`, `steamnetworkingtypes.h` and `BUILDING_WINDOWS_MANUAL.md`; build `gamenetworkingsockets[ice]:x86-windows` |
| Does iroh build for `i686-pc-windows-msvc`? Does it expose QUIC datagrams? | `cargo build --target i686-pc-windows-msvc` on a test crate; read `Connection` docs |
| Exact `turn:`/`turns:` URL strings in Cloudflare's credential response | Make one credential request |
| Do consumer routers drop unsolicited inbound IPv6? | Test on the players' routers |
| `IPV6_V6ONLY` default on Windows | Read Microsoft's socket docs or test |
| miniupnpc `UPNPUrls`/`IGDdatas` field names; libnatpmp PCP support and `natpmp_t` socket field | Read `upnpc.c`, `igd_desc_parse.h`, libnatpmp README |
| Windows Firewall prompt for a socket opened by an injected DLL | Run the mod's listener once |
| Does portchecktool.com test UDP? | Read its page |
| Free-tier figures marked **snippet** (Tailscale, ZeroTier, DuckDNS, No-IP, playit bandwidth) | Read each provider's pricing page |

## Decisions for the project owner

1. Transport for release: libjuice ICE with join codes (recommended in [README.md](README.md#recommendation)), Steam P2P through the game, EOS, or iroh.
2. Whether to run one small server (Cloudflare Worker) for TURN credentials, so the estimated 30% of pairs that cannot hole-punch still connect.
3. Whether a Steam-only or EOS-dependent mod is acceptable, given Epic and GOG copies and the terms questions above.
