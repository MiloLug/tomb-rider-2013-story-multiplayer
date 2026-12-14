# ICE and signaling

Option B: each peer gathers candidates (LAN, STUN-discovered public, optional TURN relay), the candidates travel through a signaling channel, and ICE tests candidate pairs until one works. This is the standard form of "connect through ngrok, then switch to P2P": the first channel carries only signaling. Hole punching mechanics are in [nat-traversal.md](nat-traversal.md); relay fallback in [relays.md](relays.md).

## Libraries

| | libjuice | GameNetworkingSockets (Valve, open source) |
|---|---|---|
| Language, licence | C, MPL-2.0 | C++, BSD-3 (**unverified**) |
| Dependencies | none (Nettle optional for HMAC-SHA1) | crypto backend (OpenSSL 1.1.1+, libsodium, or bcrypt on Windows) and protobuf 2.6.1+ |
| What it gives | ICE over UDP: STUN, TURN, consent freshness, IPv4/IPv6 dual-stack; raw datagrams out | connections with reliable and unreliable messages over ICE |
| Signaling | application carries SDP text; works with two pastes | pluggable signaling service; needs a live push channel |
| Windows build | CMake with MSVC (`cmake -B build -G "NMake Makefiles"`, `nmake`) or MinGW | vcpkg (`vcpkg install gamenetworkingsockets`); BUILDING.md says the vcpkg default has P2P disabled, README_P2P names the `ice` feature (**unverified** for the vcpkg port) or CMake `-DENABLE_ICE=ON` |
| Limits | UDP only, one component per agent | no TURN in the example; Steam Datagram Relay code is not open source |

libdatachannel (WebRTC data channels in C++, by libjuice's author) was not researched.

## libjuice

### API (from `include/juice/juice.h`)

```c
typedef struct juice_config {
    juice_concurrency_mode_t concurrency_mode;   /* POLL (0, shared thread), MUX (one UDP socket), THREAD (thread per agent) */
    const char *stun_server_host;
    uint16_t stun_server_port;
    juice_turn_server_t *turn_servers;
    int turn_servers_count;
    const char *bind_address;
    uint16_t local_port_range_begin;
    uint16_t local_port_range_end;
    juice_cb_state_changed_t cb_state_changed;
    juice_cb_candidate_t cb_candidate;
    juice_cb_gathering_done_t cb_gathering_done;
    juice_cb_recv_t cb_recv;
    void *user_ptr;
} juice_config_t;

typedef struct juice_turn_server {
    const char *host;
    const char *username;
    const char *password;
    uint16_t port;
} juice_turn_server_t;

juice_agent_t *juice_create(const juice_config_t *config);
void juice_destroy(juice_agent_t *agent);
int juice_gather_candidates(juice_agent_t *agent);
int juice_get_local_description(juice_agent_t *agent, char *buffer, size_t size);
int juice_set_remote_description(juice_agent_t *agent, const char *sdp);
int juice_add_remote_candidate(juice_agent_t *agent, const char *sdp);
int juice_set_remote_gathering_done(juice_agent_t *agent);
int juice_send(juice_agent_t *agent, const char *data, size_t size);
juice_state_t juice_get_state(juice_agent_t *agent);
int juice_get_selected_addresses(juice_agent_t *agent, char *local, size_t local_size,
                                 char *remote, size_t remote_size);
```

States: `JUICE_STATE_DISCONNECTED`, `GATHERING`, `CONNECTING`, `CONNECTED`, `COMPLETED`, `FAILED`. Size constants: `JUICE_MAX_SDP_STRING_LEN` 4096, `JUICE_MAX_CANDIDATE_SDP_STRING_LEN` 256, `JUICE_MAX_ADDRESS_STRING_LEN` 64. Errors: `JUICE_ERR_SUCCESS` 0, `INVALID` -1, `FAILED` -2, `NOT_AVAIL` -3, `IGNORED` -4, `AGAIN` -5, `TOO_LARGE` -6.

`test/connectivity.c` zeroes the config with `memset`, sets the STUN server to `stun.l.google.com:19302`, exchanges local descriptions before gathering, forwards each candidate from `cb_candidate` to the other agent with `juice_add_remote_candidate`, calls `juice_set_remote_gathering_done` from `cb_gathering_done` (marked optional), sends from `cb_state_changed` on `JUICE_STATE_CONNECTED`, and expects `JUICE_STATE_COMPLETED` on both agents.

Which thread runs the callbacks is not documented in the README or header. The example below treats them as foreign-thread calls and hands data to the game thread through a mutex.

### Join-code flow

Two pastes per connection, through any chat app:

1. Host creates an agent, gathers candidates, and shows code 1: its local description plus all its candidates.
2. Client applies code 1 (remote description, candidates, gathering done), gathers its own candidates, and shows code 2.
3. Host applies code 2. ICE checks run on both sides; the state reaches `CONNECTED`, then `COMPLETED`.

Both directions are needed: the host's NAT must also send toward the client to open its filter. The host keeps the agent alive between the two pastes; libjuice's consent freshness checks keep traffic flowing once connected.

The client starts connectivity checks as soon as it applies code 1, while the host cannot answer them until it applies code 2. If the host pastes code 2 after libjuice's check timeout, the client's agent may already be `FAILED` and the client has to start over (timeout value **unverified**).

Host gathering before it has a remote description is the order WebRTC offerers use; libjuice's test sets the remote description first, so this order is **unverified** for libjuice.

### Example: join codes with libjuice

Not compiled. Base64 encoding of the code text and the reliability layer are left out.

```cpp
#include <juice/juice.h>
#include <atomic>
#include <cstring>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

struct IcePeer {
    juice_agent_t *agent = nullptr;
    std::mutex mu;
    std::vector<std::string> localCandidates;
    std::vector<std::string> inbox;                       // datagrams for the game thread
    std::atomic<bool> gatheringDone{false};
    std::atomic<int> state{JUICE_STATE_DISCONNECTED};
};

static void OnState(juice_agent_t *, juice_state_t s, void *u) {
    static_cast<IcePeer *>(u)->state = s;
}
static void OnCandidate(juice_agent_t *, const char *sdp, void *u) {
    auto *p = static_cast<IcePeer *>(u);
    std::lock_guard<std::mutex> lock(p->mu);
    p->localCandidates.emplace_back(sdp);
}
static void OnGatheringDone(juice_agent_t *, void *u) {
    static_cast<IcePeer *>(u)->gatheringDone = true;
}
static void OnRecv(juice_agent_t *, const char *data, size_t size, void *u) {
    auto *p = static_cast<IcePeer *>(u);
    std::lock_guard<std::mutex> lock(p->mu);
    p->inbox.emplace_back(data, size);
}

// `turn` may be null; see relays.md for where credentials come from.
bool CreateAgent(IcePeer &peer, juice_turn_server_t *turn) {
    juice_config_t c{};
    c.stun_server_host = "stun.cloudflare.com";
    c.stun_server_port = 3478;
    if (turn) {
        c.turn_servers = turn;
        c.turn_servers_count = 1;
    }
    c.cb_state_changed = OnState;
    c.cb_candidate = OnCandidate;
    c.cb_gathering_done = OnGatheringDone;
    c.cb_recv = OnRecv;
    c.user_ptr = &peer;
    peer.agent = juice_create(&c);
    return peer.agent != nullptr;
}

static const char *kSeparator = "\n--candidates--\n";

// Call after gatheringDone is true.
std::string MakeCode(IcePeer &peer) {
    char desc[JUICE_MAX_SDP_STRING_LEN];
    juice_get_local_description(peer.agent, desc, sizeof desc);
    std::string code = desc;
    code += kSeparator;
    std::lock_guard<std::mutex> lock(peer.mu);
    for (const auto &cand : peer.localCandidates) code += cand + "\n";
    return code;
}

// Returns false on a malformed paste; the code comes from another player, so it is untrusted input.
bool ApplyCode(IcePeer &peer, const std::string &code) {
    size_t sep = code.find(kSeparator);
    if (sep == std::string::npos || code.size() > 8 * JUICE_MAX_SDP_STRING_LEN) return false;
    std::string desc = code.substr(0, sep);
    if (juice_set_remote_description(peer.agent, desc.c_str()) < 0) return false;
    std::istringstream rest(code.substr(sep + strlen(kSeparator)));
    for (std::string line; std::getline(rest, line);)
        if (!line.empty() && juice_add_remote_candidate(peer.agent, line.c_str()) < 0) return false;
    juice_set_remote_gathering_done(peer.agent);
    return true;
}

// Host:   CreateAgent; juice_gather_candidates; wait for gatheringDone; show MakeCode (code 1);
//         later ApplyCode(code 2).
// Client: CreateAgent; ApplyCode(code 1); juice_gather_candidates; wait for gatheringDone;
//         show MakeCode (code 2).
// Both:   when state is CONNECTED or COMPLETED, juice_send(peer.agent, data, size);
//         each frame, swap peer.inbox out under the mutex and feed it to the game.
```

The code text holds a few SDP lines plus one line per candidate (up to 256 characters each), so a pasted code is a few hundred bytes to about 1-2 KB after base64 (estimate from the size constants, not measured).

### Reliability on top of libjuice

libjuice delivers single datagrams with no ordering or retransmission. The mod needs sequence numbers and acknowledgements for state that must arrive (door opened, item picked up) and can send position updates unreliably. Libraries that run over a caller-supplied datagram transport were not researched.

## GameNetworkingSockets

### What README_P2P says

- Signaling is "a side channel, capable of relaying small rendezvous messages from one host to another". "Only datagram "best-effort" delivery is required", and the protocol is "tolerant of dropped, duplicated, or reordered messages". Hosts need a constant connection to the signaling service that can push messages to them.
- Interfaces to implement are in `steamnetworkingcustomsignaling.h`.
- STUN servers are public; relay fallback uses TURN, which "also doubles as a STUN server"; TURN is relatively costly and you "probably will need to run your own".
- Naming hosts and authentication are out of scope for the library.
- The native ICE client has no external dependencies and is compiled in by default; Google's WebRTC ICE is the alternative (`-DUSE_STEAMWEBRTC=ON`). BUILDING.md says WebRTC is used for ICE and its submodule must be initialised; the two documents disagree (**unverified** which applies to the current build).

Because ICE sends several signals during connection setup, a pasted join code does not fit; GameNetworkingSockets needs a live channel such as the example TCP server, optionally exposed through `ngrok tcp`.

### Example signaling (from `examples/`)

- Server: `examples/trivial_signaling_server.py`. Client: `examples/trivial_signaling_client.cpp`.
- The client connects over TCP (default port 10000), sends its identity and `\n`, then each signal as `<peer identity> <hex payload>\n`. Incoming signals go to `ISteamNetworkingSockets::ReceivedP2PCustomSignal`. It queues at most 32 outbound signals and reconnects when the TCP connection drops.

```cpp
class ITrivialSignalingClient {
public:
    virtual ISteamNetworkingConnectionSignaling *CreateSignalingForConnection(
        const SteamNetworkingIdentity &identityPeer, SteamNetworkingErrMsg &errMsg) = 0;
    virtual void Poll() = 0;       // read incoming signals and dispatch them
    virtual void Release() = 0;
};

ITrivialSignalingClient *CreateTrivialSignalingClient(
    const char *address,           // "host:port"
    ISteamNetworkingSockets *pSteamNetworkingSockets,
    SteamNetworkingErrMsg &errMsg, int nLossPct = 0, int nDupPct = 0);
```

### Example: connect over custom signaling

Not compiled. Condensed from `tests/test_p2p.cpp`. The test initialises the library and pumps callbacks through its own helpers (`TEST_Init`, `TEST_PumpCallbacks`), so `GameNetworkingSockets_Init` and `RunCallbacks` below are **unverified** names. The TURN config values and `ConnectP2PCustomSignaling`'s declared parameter types come from summaries of the headers (**unverified**).

```cpp
#include <steam/steamnetworkingsockets.h>
#include <steam/isteamnetworkingutils.h>
#include "trivial_signaling_client.h"

static HSteamNetConnection g_conn = k_HSteamNetConnection_Invalid;
static ITrivialSignalingClient *g_sig;

static void OnStatusChanged(SteamNetConnectionStatusChangedCallback_t *info) {
    if (info->m_info.m_eState == k_ESteamNetworkingConnectionState_Connecting &&
        info->m_info.m_hListenSocket != k_HSteamListenSocket_Invalid) {
        SteamNetworkingSockets()->AcceptConnection(info->m_hConn);    // host side
        g_conn = info->m_hConn;
    }
}

bool StartP2P(bool isHost, const char *signalingAddr) {
    SteamNetworkingIdentity self;
    self.ParseString(isHost ? "str:host" : "str:client");             // identity format unverified
    SteamNetworkingErrMsg err;
    if (!GameNetworkingSockets_Init(&self, err)) return false;

    ISteamNetworkingUtils *utils = SteamNetworkingUtils();
    utils->SetGlobalConfigValueString(k_ESteamNetworkingConfig_P2P_STUN_ServerList,
                                      "stun.cloudflare.com:3478");
    utils->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_P2P_Transport_ICE_Enable,
                                     k_nSteamNetworkingConfig_P2P_Transport_ICE_Enable_All);
    // Optional TURN, host:port plus long-term credentials:
    // utils->SetGlobalConfigValueString(k_ESteamNetworkingConfig_P2P_TURN_ServerList, "turn.cloudflare.com:3478");
    // utils->SetGlobalConfigValueString(k_ESteamNetworkingConfig_P2P_TURN_UserList, username);
    // utils->SetGlobalConfigValueString(k_ESteamNetworkingConfig_P2P_TURN_PassList, credential);
    utils->SetGlobalCallback_SteamNetConnectionStatusChanged(OnStatusChanged);

    g_sig = CreateTrivialSignalingClient(signalingAddr, SteamNetworkingSockets(), err);
    if (!g_sig) return false;

    if (isHost) {
        SteamNetworkingSockets()->CreateListenSocketP2P(0, 0, nullptr);   // virtual port 0
    } else {
        SteamNetworkingIdentity host;
        host.ParseString("str:host");
        ISteamNetworkingConnectionSignaling *cs = g_sig->CreateSignalingForConnection(host, err);
        if (!cs) return false;
        g_conn = SteamNetworkingSockets()->ConnectP2PCustomSignaling(cs, &host, 0, 0, nullptr);
    }
    // Each frame: g_sig->Poll(); SteamNetworkingSockets()->RunCallbacks(); then PumpMessages().
    return true;
}

void PumpMessages() {
    SteamNetworkingMessage_t *msg = nullptr;
    while (SteamNetworkingSockets()->ReceiveMessagesOnConnection(g_conn, &msg, 1) == 1) {
        // msg->GetData(), msg->m_cbSize
        msg->Release();
    }
}

void Send(const void *data, uint32 size, bool reliable) {
    SteamNetworkingSockets()->SendMessageToConnection(
        g_conn, data, size,
        reliable ? k_nSteamNetworkingSend_Reliable : k_nSteamNetworkingSend_Unreliable, nullptr);
}
```

Verbatim signatures from `isteamnetworkingsockets.h`:

```cpp
virtual HSteamListenSocket CreateListenSocketP2P(int nLocalVirtualPort, int nOptions,
                                                 const SteamNetworkingConfigValue_t *pOptions) = 0;
virtual EResult AcceptConnection(HSteamNetConnection hConn) = 0;
virtual bool CloseConnection(HSteamNetConnection hPeer, int nReason, const char *pszDebug,
                             bool bEnableLinger) = 0;
virtual EResult SendMessageToConnection(HSteamNetConnection hConn, const void *pData, uint32 cbData,
                                        int nSendFlags, int64 *pOutMessageNumber) = 0;
virtual int ReceiveMessagesOnConnection(HSteamNetConnection hConn,
                                        SteamNetworkingMessage_t **ppOutMessages, int nMaxMessages) = 0;
```

There is no `CreateListenSocketP2PCustomSignaling`; inbound custom-signaling connections arrive through the signaling client's `OnConnectRequest` and the listen socket accepts them in the status callback.

Config values seen verbatim: `k_ESteamNetworkingConfig_P2P_STUN_ServerList` = 103 (comma-separated STUN servers; empty string disables NAT piercing), `k_ESteamNetworkingConfig_P2P_Transport_ICE_Enable` = 104, `k_ESteamNetworkingConfig_SymmetricConnect` = 37, `k_ESteamNetworkingConfig_LocalVirtualPort` = 38. From summaries only: `P2P_TURN_ServerList` 107, `P2P_TURN_UserList` 108, `P2P_TURN_PassList` 109, `P2P_Transport_ICE_Implementation` 110, and `ICE_Enable_*` values `Disable` 0, `Relay` 1, `Private` 2, `Public` 4, `All` 0x7fffffff.

Build for the 32-bit game, not run: `vcpkg install gamenetworkingsockets[ice]:x86-windows`. The feature name comes from README_P2P (**unverified** for the vcpkg port); BUILDING.md shows only `x64-windows` examples.

## Signaling channels

| Channel | How it works | Costs and limits |
|---|---|---|
| Join codes (two pastes) | The flow above; any chat app carries the codes | No servers. Fits libjuice, not GameNetworkingSockets. |
| ngrok TCP | A signaling listener (the mod, or `trivial_signaling_server.py`) on the host, exposed with `ngrok tcp 10000`; the client connects to the printed `tcp://N.tcp.ngrok.io:PORT` | Free TCP needs a card on the account. Free addresses are random per session, so the host still sends the address each time. No UDP, so game traffic can fall back to this TCP stream only, with TCP head-of-line blocking. Limits in [overlays-and-tunnels.md](overlays-and-tunnels.md#ngrok). |
| Public pub/sub networks | Both peers publish encrypted candidates to a topic derived from a room code on public Nostr relays, MQTT brokers or BitTorrent trackers | No own server. Trystero (JavaScript) does this, with Nostr as default; a C++ mod implements the protocol client itself. Third-party relays: payload must be encrypted and authenticated with a key from the room code (**snippet**). |
| Own small server | A WebSocket or HTTP endpoint pairing room codes, for example on Cloudflare Workers | Hosting limits not researched. The same server can hand out TURN credentials ([relays.md](relays.md)). |
| Steam lobbies | Candidates stored in lobby data | Steam copies only ([steam-and-eos.md](steam-and-eos.md)). |
