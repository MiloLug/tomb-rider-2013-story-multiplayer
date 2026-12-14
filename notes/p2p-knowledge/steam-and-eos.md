# Steam and EOS networking inside the game

The game process already loads Steam and Epic Online Services (EOS) and runs its own multiplayer as RakNet over EOS P2P (**analysis**, [networking.md](../tr2013-modding-knowledge/networking.md#transport)). Both services provide NAT traversal with relays, so a mod could use them instead of its own ICE stack. This file lists what the shipped DLLs offer and what a mod would have to do.

## What the game ships

All **local**, read 2026-12-14 from `D:\Games\Steam\steamapps\common\Tomb Raider`. Export names were found by searching the DLL bytes for the names, not by parsing the PE export table.

### `steam_api.dll`

| Property | Value |
|---|---|
| Size | 227,616 bytes |
| VERSIONINFO | FileVersion `04.28.51.07`, ProductVersion `01.00.00.01`, "Steam Client API" |
| Client interface string | `SteamClient017` |
| Networking flat exports | `SteamAPI_ISteamNetworking_*` only: `SendP2PPacket`, `IsP2PPacketAvailable`, `ReadP2PPacket`, `AcceptP2PSessionWithUser`, `CloseP2PSessionWithUser`, `CloseP2PChannelWithUser`, `GetP2PSessionState`, `AllowP2PPacketRelay`, plus the socket functions (`CreateListenSocket`, `CreateP2PConnectionSocket`, `SendDataOnSocket`, ...) |
| Not present | any `SteamNetworkingMessages` or `SteamNetworkingSockets` name |
| Other exports | `SteamClient`, `SteamAPI_GetHSteamUser`, `SteamAPI_GetHSteamPipe`, `SteamAPI_RegisterCallback`, `SteamAPI_UnregisterCallback`, `SteamAPI_RunCallbacks`, `SteamInternal_ContextInit`, `SteamInternal_CreateInterface`, `SteamAPI_ISteamClient_GetISteamNetworking`, `SteamAPI_ISteamClient_GetISteamGenericInterface` |

The exe imports 15 functions from it: `SteamAPI_Init`, `SteamAPI_Shutdown`, `SteamAPI_IsSteamRunning`, `SteamAPI_RestartAppIfNecessary`, `SteamAPI_RunCallbacks`, `SteamAPI_RegisterCallback`, `SteamAPI_UnregisterCallback`, `SteamAPI_RegisterCallResult`, `SteamAPI_UnregisterCallResult`, `SteamAPI_GetHSteamUser`, `SteamAPI_GetHSteamPipe`, `SteamInternal_ContextInit`, `SteamInternal_CreateInterface`, `SteamAPI_WriteMiniDump`, `SteamAPI_SetMiniDumpComment`. The exe contains the interface string `SteamNetworking005` ([local-install.md](../tr2013-modding-knowledge/local-install.md#strings-of-interest)).

### `EOSSDK-Win32-Shipping.dll`

| Property | Value |
|---|---|
| Size | 16,805,328 bytes, no VERSIONINFO |
| Embedded version string | `1.14.2-20976885` |
| P2P exports | `EOS_P2P_SendPacket`, `GetNextReceivedPacketSize`, `ReceivePacket`, `AcceptConnection`, `CloseConnection`, `CloseConnections`, `AddNotifyPeerConnectionRequest`, `AddNotifyPeerConnectionEstablished`, `AddNotifyPeerConnectionClosed`, `AddNotifyIncomingPacketQueueFull` (and the matching `RemoveNotify*`), `QueryNATType`, `GetNATType`, `SetRelayControl`, `GetRelayControl`, `SetPortRange`, `GetPortRange`, `SetPacketQueueSize`, `GetPacketQueueInfo`, `ClearPacketQueue` |
| Connect exports (subset checked) | `EOS_Connect_CreateDeviceId`, `DeleteDeviceId`, `Login`, `CreateUser` |
| Other | `EOS_Initialize`, `EOS_Platform_Create`, `EOS_Platform_GetP2PInterface`, `EOS_Platform_Tick`, `EOS_ProductUserId_ToString`, `FromString`, `IsValid` |

The exe references `EOS_Initialize`, `EOS_Platform_Create`, `EOS_Platform_GetP2PInterface`, `EOS_Platform_Tick`, `EOS_Auth_Login`, `EOS_Connect_Login`, `EOS_Connect_CreateUser`, external-account mapping queries, and `EOS_P2P_SendPacket`, `ReceivePacket`, `AcceptConnection`, `AddNotifyPeerConnectionRequest`, `RemoveNotifyPeerConnectionRequest`.

## Steam

### Valve's API status

- `ISteamNetworking`: "This API is deprecated and may be removed in a future Steamworks SDK release. Please use ISteamNetworkingSockets or ISteamNetworkingMessages instead." Its header says these APIs establish NAT-traversing or relayed connections automatically (**snippet**). "P2P packet relay is allowed by default" (`AllowP2PPacketRelay`).
- `ISteamNetworkingMessages`: UDP-like messages to any Steam user, sessions created implicitly, "Traffic is relayed through the Valve backbone, or a direct connection may be established when appropriate". Steam Datagram Relay hides IP addresses.
- Valve's docs do not say whether old `ISteamNetworking` traffic goes through Steam Datagram Relay on current clients.
- The Steamworks SDK version that introduced `ISteamNetworkingMessages` was not found.

The shipped `steam_api.dll` exposes only `ISteamNetworking`. The Steam client process (`steamclient.dll`) is current, so `ISteamClient::GetISteamGenericInterface` with a newer interface version string might return `ISteamNetworkingMessages` through the old `steam_api.dll` (**unverified**; the check is one call from an injected DLL, see [open-questions.md](open-questions.md)).

### Requirements and risks

- Every player owns the Steam version and they are Steam friends or exchange SteamIDs. Epic and GOG copies are excluded.
- No infrastructure, no cost, Valve relays included.
- The game has no Steam P2P transport: it reads no P2P packets, accepts and closes no sessions and registers no `P2PSessionRequest_t` callback, so any channel is free (**analysis**, one access to the Steam context not classified; [networking.md](../tr2013-modding-knowledge/networking.md#transport)).

### Old ISteamNetworking API

Signatures marked (summary) came from a model summary of the Steamworks page, not verbatim text.

```cpp
bool SendP2PPacket(CSteamID steamIDRemote, const void *pubData, uint32 cubData,
                   EP2PSend eP2PSendType, int nChannel = 0);                       // (summary)
bool IsP2PPacketAvailable(uint32 *pcubMsgSize, int nChannel = 0);                  // (summary)
bool ReadP2PPacket(void *pubDest, uint32 cubDest, uint32 *pcubMsgSize,
                   CSteamID *psteamIDRemote, int nChannel = 0);                    // (summary)
bool AcceptP2PSessionWithUser(CSteamID steamIDRemote);
bool CloseP2PSessionWithUser(CSteamID steamIDRemote);
bool CloseP2PChannelWithUser(CSteamID steamIDRemote, int nChannel);
bool AllowP2PPacketRelay(bool bAllow);
```

- `AcceptP2PSessionWithUser`: "this call should only be made in response to a P2PSessionRequest_t callback!"
- Callbacks: `P2PSessionRequest_t { CSteamID m_steamIDRemote; }`, `P2PSessionConnectFail_t { CSteamID m_steamIDRemote; uint8 m_eP2PSessionError; }` (summary).
- `EP2PSend` (summary): `k_EP2PSendUnreliable` 0, `k_EP2PSendUnreliableNoDelay` 1, `k_EP2PSendReliable` 2, `k_EP2PSendReliableWithBuffering` 3. Unreliable sends are limited to 1200 bytes, reliable sends to 1 MB (summary).

### Example: old ISteamNetworking through the game's session

Not compiled. Needs Steamworks SDK headers matching `SteamClient017` and `SteamNetworking005` (which SDK release: **unverified**). The game calls `SteamAPI_Init` and `SteamAPI_RunCallbacks`, so the mod neither initialises nor pumps Steam.

```cpp
#include <steam/steam_api.h>
#include <vector>

static ISteamNetworking *g_net;
static CSteamID g_peer;                       // from a join code holding the friend's SteamID64
static const int kModChannel = 7;             // a channel the game never reads (unverified)

class SessionListener {
    STEAM_CALLBACK(SessionListener, OnSessionRequest, P2PSessionRequest_t);
};
static SessionListener *g_listener;           // registers the callback when constructed

void SessionListener::OnSessionRequest(P2PSessionRequest_t *req) {
    if (req->m_steamIDRemote == g_peer) g_net->AcceptP2PSessionWithUser(req->m_steamIDRemote);
}

bool InitSteamP2P() {
    HSteamUser user = SteamAPI_GetHSteamUser();
    HSteamPipe pipe = SteamAPI_GetHSteamPipe();
    g_net = SteamClient()->GetISteamNetworking(user, pipe, "SteamNetworking005");
    if (!g_net) return false;
    g_listener = new SessionListener();
    return true;
}

void SendToPeer(const void *data, uint32 size, bool reliable) {
    g_net->SendP2PPacket(g_peer, data, size,
                         reliable ? k_EP2PSendReliable : k_EP2PSendUnreliable, kModChannel);
}

void PollPeer() {
    uint32 size = 0;
    while (g_net->IsP2PPacketAvailable(&size, kModChannel)) {
        std::vector<uint8> buf(size);
        CSteamID from;
        if (g_net->ReadP2PPacket(buf.data(), size, &size, &from, kModChannel) && from == g_peer) {
            // hand buf to the game thread
        }
    }
}
```

Matchmaking: Valve's networking overview says the API "works best when used with Steam Matchmaking & Lobbies". The `ISteamMatchmaking` page was not read; a SteamID64 in a join code is the simpler start.

### ISteamNetworkingMessages (if reachable)

Verbatim signatures:

```cpp
EResult SendMessageToUser(const SteamNetworkingIdentity &identityRemote, const void *pubData,
                          uint32 cubData, int nSendFlags, int nRemoteChannel);
int ReceiveMessagesOnChannel(int nLocalChannel, SteamNetworkingMessage_t **ppOutMessages,
                             int nMaxMessages);
bool AcceptSessionWithUser(const SteamNetworkingIdentity &identityRemote);
bool CloseSessionWithUser(const SteamNetworkingIdentity &identityRemote);
bool CloseChannelWithUser(const SteamNetworkingIdentity &identityRemote, int nLocalChannel);
ESteamNetworkingConnectionState GetSessionConnectionInfo(const SteamNetworkingIdentity &identityRemote,
                                                         SteamNetConnectionInfo_t *pConnectionInfo,
                                                         SteamNetConnectionRealTimeStatus_t *pQuickStatus);
```

- A send to a user without a session creates one; "Sending a message to a host will also implicitly accept any incoming connection from that host."
- `SteamNetworkingMessagesSessionRequest_t { SteamNetworkingIdentity m_identityRemote; }` arrives when a peer sends first; answer with `AcceptSessionWithUser`. `SteamNetworkingMessagesSessionFailed_t { SteamNetConnectionInfo_t m_info; }` reports failures; there is no notification when a peer closes.
- `SendMessageToUser` returns `k_EResultNoConnection` after a failed or closed session unless the send uses `k_nSteamNetworkingSend_AutoRestartBrokenSession` (value not found).
- Received messages must be freed with `SteamNetworkingMessage_t::Release`.
- Identity from a SteamID: `SteamNetworkingIdentity::SetSteamID(CSteamID)` or `SetSteamID64(uint64)`.
- Send flags (summary): `k_nSteamNetworkingSend_Unreliable` 0, `NoNagle` 1, `NoDelay` 4, `UnreliableNoDelay` 5, `Reliable` 8, `ReliableNoNagle` 9.

## EOS

### State in the game process

- `EOSSDK-Win32-Shipping.dll` was seen in the Steam install only. The GOG build is single-player only ([versions-and-storefronts.md](../tr2013-modding-knowledge/versions-and-storefronts.md#other-pc-storefronts)), so whether it ships the EOS SDK is **unverified**; the Epic build is unchecked.

- The game creates an EOS platform unless started with `-noepic`, and uses `EOS_P2P_*` for its multiplayer (**analysis**).
- Login is requested from one main menu selection only, so a story session should not log in (**unverified**). The default is `EOS_Connect_Login` with a Steam session ticket; a linked account goes through `EOS_Auth_Login` first (**analysis**, [networking.md](../tr2013-modding-knowledge/networking.md#eos-login)).
- The game's connection notify filters on socket `"CHAT"` and accepts every user. While its layer is active it drains all received packets on every socket and drops non-zero channels (**analysis**).
- The game ticks its platform (`EOS_Platform_Tick` is imported); EOS work, callbacks included, happens inside that tick (**unverified** for 1.14.2).

### Two ways a mod could use EOS

| | Reuse the game's EOS platform | Own EOS product |
|---|---|---|
| How | Capture the platform handle from `EOS_Platform_Create` and the local product user ID from the game's Connect login (hooks), open a P2P socket with the mod's own socket name | Register a product on the Epic developer portal, create a second platform with its own IDs, log in with a Device ID |
| Login | whatever the game uses, only when the game is logged in | `EOS_Connect_CreateDeviceId`, then `EOS_Connect_Login` with the Device ID credential; `EOS_Connect_CreateUser` on first login (**unverified** flow, docs not readable by fetch) |
| Risks | While the game's transport is active it consumes the mod's packets; use an own socket name, and only while no game session exists. Using the game's EOS client credentials for another purpose is a terms question for the project owner. | `EOS_Initialize` is already called by the game; whether a second platform with different product IDs works in one process is **unverified**. Developer portal setup and terms for a mod of another publisher's game are **unverified**. |

Device ID login needs no Epic account; the ID is tied to the logged-in Windows user, is PC only and is not linked to an identity (**snippet**). Two clients on one machine share a Device ID; a forum user hit "Pending Connection Failure" that way, so local tests need two Windows users (**snippet**). Epic markets EOS as free with no royalty or hosting fees; relay bandwidth limits are not stated anywhere found (**snippet**).

### API as far as checked

No page of Epic's documentation could be read (client-rendered), so this section has no code. From the docs.rs listing of the Rust `eos-sys` bindings, whose SDK version may differ from 1.14.2 (**snippet**):

- `EOS_P2P_SendPacketOptions` carries the local and remote product user IDs, a socket ID, a channel, the data and its length, and a reliability value: unreliable unordered, reliable unordered, or reliable ordered.
- A `bDisableAutoAcceptConnection` flag makes sending skip automatic connection setup; the send then returns `EOS_NoConnection` until the connection is accepted. Whether 1.14.2 has this flag is **unverified**.
- `EOS_ERelayControl` sets whether relay servers are used.
- `EOS_P2P_MAX_PACKET_SIZE` was not found.

Expected flow, to be checked against the 1.14.2 headers: get the P2P handle with `EOS_Platform_GetP2PInterface`; exchange product user IDs as strings (`EOS_ProductUserId_ToString` / `FromString`) through a join code; register `EOS_P2P_AddNotifyPeerConnectionRequest` and call `EOS_P2P_AcceptConnection` for the expected peer and socket; send with `EOS_P2P_SendPacket`; each tick, read with `EOS_P2P_GetNextReceivedPacketSize` and `EOS_P2P_ReceivePacket`. `EOS_P2P_QueryNATType` reports the NAT class.

The EOS SDK headers for 1.14.2 come with the SDK download from the Epic developer portal (account required, **unverified**).
