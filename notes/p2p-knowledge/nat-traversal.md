# NAT traversal

How NATs treat UDP, why hole punching works against some of them and not others, how often it succeeds, and the STUN messages it relies on.

## NAT behaviour (RFC 4787)

RFC 4787 describes a NAT by two independent behaviours. `X:x` is the internal host and port, `X':x'` the public mapping, `Y:y` the remote endpoint.

| Mapping | The NAT reuses the public `X':x'` for a new flow from `X:x` when |
|---|---|
| Endpoint-Independent Mapping (EIM) | always, whatever the destination |
| Address-Dependent Mapping | the destination IP is the same, any port |
| Address and Port-Dependent Mapping ("symmetric") | the destination IP and port are both the same |

| Filtering | Inbound packets from `Y:y` to `X':x'` pass when |
|---|---|
| Endpoint-Independent Filtering | always |
| Address-Dependent Filtering | `X:x` has sent to IP `Y` before, on any port |
| Address and Port-Dependent Filtering | `X:x` has sent to exactly `Y:y` before |

Requirements in the RFC that matter here:

- REQ-1: "A NAT MUST have an "Endpoint-Independent Mapping" behavior."
- REQ-5: "A NAT UDP mapping timer MUST NOT expire in less than two minutes", except for specific well-known ports (REQ-5a). REQ-5c recommends a default of five minutes or more.
- REQ-8 recommends Endpoint-Independent Filtering when application transparency matters and Address-Dependent Filtering when stricter filtering matters.

Real NATs do not all follow these requirements, which is why hole punching sometimes fails. Mapping timeouts shorter than two minutes exist in practice (**unverified**), so the mod sends a keepalive every few seconds while connected.

## Why hole punching works or fails

RFC 5128: "UDP hole punching relies on the properties of EIM-NATs", and "works only when the traversing NAT is EIM-NAT."

- With EIM, the public port a STUN server sees is the same port the peer will see, so each side can send to the address the other learned from STUN.
- With address and port-dependent mapping, the NAT picks a new public port for the peer, so the STUN-learned port is wrong and the peer's packets hit a closed port.
- Peers behind the same NAT: packets to the private (LAN) candidates arrive first and form a direct path without the NAT (RFC 5128). Two hosts behind different home routers that share one upstream NAT (CGNAT) need hairpinning on that upstream NAT (RFC 5128).

Port guessing against a symmetric NAT uses the birthday paradox: one side opens many ports, the other probes random ports. A third-party write-up gives about 99.9% success with 256 open ports and about 2,048 probes (**snippet**); whether Tailscale's "How NAT traversal works" post states the same figures was not checked.

## Measured success rates

| Measurement | Result |
|---|---|
| RFC 5128 section 4, NAT-CHECK test program | UDP hole punching "works widely on more than 80% of the NAT devices" tested; TCP "just over 60%"; hairpinning on under 25% |
| libp2p DCUtR, Trautwein et al., IMC '26 (arXiv 2510.27500) | 70% ± 7.1%, conditional on relay reservation and public address discovery succeeding first; TCP and QUIC statistically indistinguishable (**snippet**) |
| libp2p, IPFS Thing 2022 talk | about 72% over about 13,300 attempts to about 2,500 peers, from one home network (**snippet**) |
| ProbeLab honeypot on the IPFS DHT | 82.9% for port-restricted cone NAT; the authors doubt part of that data (**snippet**) |
| Tailscale, Oct 2025 post | direct connections "nearly all of the time", using extra techniques over plain hole punching (**snippet**) |

RFC 5128's figure counts NAT devices; the libp2p figures count hole-punch attempts between IPFS peers, conditional on earlier stages succeeding. For planning this note assumes roughly 30% of pairs need a relay: an estimate from the libp2p figures (**snippet**), not a measurement of game players.

## STUN messages (RFC 8489)

A STUN Binding request asks a server for the public address it sees.

Header, 20 bytes:

| Bytes | Field | Value |
|---|---|---|
| 0-1 | Message Type | `0x0001` Binding request, `0x0101` Binding success response. The two top bits are always 0. |
| 2-3 | Message Length | bytes after the header |
| 4-7 | Magic Cookie | `0x2112A442`, network byte order |
| 8-19 | Transaction ID | 96 random bits, echoed in the response |

After the header come attributes: 2-byte type, 2-byte length (value length before padding), value padded with zeros to a 4-byte boundary.

The response carries `XOR-MAPPED-ADDRESS`, type `0x0020`:

| Byte | Field |
|---|---|
| 0 | reserved, 0 |
| 1 | family: `0x01` IPv4, `0x02` IPv6 |
| 2-3 | X-Port: port XOR the top 16 bits of the magic cookie (`0x2112`) |
| 4-7 (IPv4) | X-Address: address XOR the magic cookie |
| 4-19 (IPv6) | X-Address: address XOR (magic cookie followed by the transaction ID) |

All XORs work in network byte order.

Retransmission over UDP (section 6.2.1): start at RTO 500 ms, double after each retransmission, send at most Rc = 7 requests, wait Rm = 16 times RTO after the last one. With RTO 500 ms the requests go out at 0, 500, 1500, 3500, 7500, 15500 and 31500 ms, and the transaction fails at 39500 ms.

Free STUN servers: `stun.cloudflare.com:3478` (UDP; Cloudflare states free and unlimited) and `stun.l.google.com:19302` (used by libjuice's and GameNetworkingSockets' tests).

### Example: STUN client and hole punch (Winsock)

Not compiled. IPv4 only. The STUN query and the game traffic must use the same socket, because the NAT mapping belongs to that socket's local port.

```cpp
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mstcpip.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#pragma comment(lib, "ws2_32.lib")

static const uint8_t kCookie[4] = {0x21, 0x12, 0xA4, 0x42};

// Parses a Binding success response for `req`; fills `mapped` from XOR-MAPPED-ADDRESS (IPv4).
static bool ParseResponse(const uint8_t *buf, int n, const uint8_t *req, sockaddr_in &mapped) {
    if (n < 20 || buf[0] != 0x01 || buf[1] != 0x01) return false;     // not a Binding success
    if (memcmp(buf + 4, req + 4, 16) != 0) return false;               // cookie + transaction ID
    int len = (buf[2] << 8) | buf[3];
    for (int off = 20; off + 4 <= 20 + len && off + 4 <= n;) {
        int type = (buf[off] << 8) | buf[off + 1];
        int alen = (buf[off + 2] << 8) | buf[off + 3];
        if (off + 4 + alen > n) return false;
        const uint8_t *v = buf + off + 4;
        if (type == 0x0020 && alen >= 8 && v[1] == 0x01) {
            mapped = {};
            mapped.sin_family = AF_INET;
            mapped.sin_port = htons(static_cast<uint16_t>(((v[2] << 8) | v[3]) ^ 0x2112));
            uint8_t *a = reinterpret_cast<uint8_t *>(&mapped.sin_addr);
            for (int i = 0; i < 4; ++i) a[i] = v[4 + i] ^ kCookie[i];
            return true;
        }
        off += 4 + ((alen + 3) & ~3);                                  // value padded to 4 bytes
    }
    return false;
}

// Returns true and fills `mapped` with the public IPv4 address:port the STUN server saw.
// Retransmission schedule: RFC 8489 section 6.2.1.
bool StunQuery(SOCKET s, const sockaddr_in &server, sockaddr_in &mapped) {
    uint8_t req[20] = {0x00, 0x01, 0x00, 0x00, 0x21, 0x12, 0xA4, 0x42};
    std::random_device rd;
    for (int i = 8; i < 20; ++i) req[i] = static_cast<uint8_t>(rd());

    uint8_t buf[548];
    ULONGLONG rto = 500;
    for (int attempt = 0; attempt < 7; ++attempt, rto *= 2) {
        sendto(s, reinterpret_cast<const char *>(req), sizeof req, 0,
               reinterpret_cast<const sockaddr *>(&server), sizeof server);
        ULONGLONG deadline = GetTickCount64() + (attempt == 6 ? 16 * 500 : rto);
        for (ULONGLONG now; (now = GetTickCount64()) < deadline;) {
            DWORD wait = static_cast<DWORD>(deadline - now);
            setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char *>(&wait), sizeof wait);
            int n = recv(s, reinterpret_cast<char *>(buf), sizeof buf, 0);
            if (n > 0 && ParseResponse(buf, n, req, mapped)) return true;
            // Other datagrams on the shared socket: keep waiting until the deadline.
        }
    }
    return false;
}

// Both peers call this at about the same time with the other's STUN-mapped address.
// After the first packet from the peer, keep sending for 1 s: the peer may not have
// received anything yet, because our earliest packets hit its NAT before it opened a hole.
bool Punch(SOCKET s, const sockaddr_in &peer) {
    // Without this, an ICMP port-unreachable makes the next recvfrom fail at once (WSAECONNRESET).
    BOOL reportReset = FALSE;
    DWORD bytes = 0;
    WSAIoctl(s, SIO_UDP_CONNRESET, &reportReset, sizeof reportReset, nullptr, 0, &bytes, nullptr, nullptr);

    char buf[64];
    bool heard = false;
    ULONGLONG deadline = GetTickCount64() + 10000;
    ULONGLONG nextSend = 0;
    for (ULONGLONG now; (now = GetTickCount64()) < deadline;) {
        if (now >= nextSend) {
            sendto(s, "punch", 5, 0, reinterpret_cast<const sockaddr *>(&peer), sizeof peer);
            nextSend = now + 100;
        }
        DWORD wait = static_cast<DWORD>((nextSend < deadline ? nextSend : deadline) - now);
        if (wait == 0) wait = 1;                                       // 0 would mean "no timeout"
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char *>(&wait), sizeof wait);
        sockaddr_in from{};
        int fromLen = sizeof from;
        int n = recvfrom(s, buf, sizeof buf, 0, reinterpret_cast<sockaddr *>(&from), &fromLen);
        if (n > 0 && !heard &&
            from.sin_addr.s_addr == peer.sin_addr.s_addr && from.sin_port == peer.sin_port) {
            heard = true;
            deadline = GetTickCount64() + 1000;
        }
    }
    return heard;
}
```

ICE libraries do the same with more candidates (LAN, IPv6, relay), pacing, and authenticated checks; [ice-and-signaling.md](ice-and-signaling.md) uses one instead of this hand-rolled loop.

## Checking your own network

Which options are open depends on the host's network and the friend's. Commands are not run.

1. **CGNAT:** compare the WAN IP on the router's admin page with the IP a "what is my IP" site shows. A mismatch means a NAT sits above the router: CGNAT or double NAT. A WAN IP in `100.64.0.0/10` points to CGNAT; one in `10.0.0.0/8`, `172.16.0.0/12` or `192.168.0.0/16` can be either an upstream home router or an ISP running CGNAT on private space.
2. **NAT layers:** count the private-address hops before the first public one:
   ```powershell
   tracert -d -h 5 1.1.1.1
   ```
3. **From code:** `UPNP_GetValidIGD` returning `UPNP_PRIVATEIP_IGD` (2) means the router's own WAN address is private ([direct-reachability.md](direct-reachability.md)). A STUN-mapped address that differs from the router's UPnP-reported WAN address means another NAT sits above the router.
4. **IPv6:** open https://test-ipv6.com on both machines.
5. **EOS NAT type:** the game's EOS SDK exports `EOS_P2P_QueryNATType` and `EOS_P2P_GetNATType` (**local**), which classify the NAT if the mod uses EOS ([steam-and-eos.md](steam-and-eos.md)).

CGNAT prevalence: a 2017 study found some form of CGN at 10% (6 of 64) of tested US ISPs; T-Mobile Home Internet gateways allow no port forwarding, UPnP or static IP settings (**snippet**). No current residential percentage was found.
