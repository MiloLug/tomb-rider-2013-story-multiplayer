# Direct reachability

Options that make the host reachable without traversal logic: the mod listens on a UDP port and the client dials `host:port`. Options A1 to A3 fail when the host is behind CGNAT ([nat-traversal.md](nat-traversal.md#checking-your-own-network)). `7777` below is a placeholder port.

## A1. Manual port forwarding

The host adds a router rule forwarding UDP `7777` to the gaming PC, then sends the friend its current public IP each session. Only the game port is forwarded.

Windows Firewall must also accept inbound UDP on that port. Not run:

```powershell
netsh advfirewall firewall add rule name="TR2013 co-op" dir=in action=allow protocol=UDP localport=7777
```

Whether Windows shows its first-listen prompt for a socket opened by an injected DLL inside `TombRaider.exe` is **unverified**.

https://www.portchecktool.com checks a port from outside; whether it tests UDP is **unverified**, so a UDP port may need a real test with the friend.

## A2. Port forwarding plus DDNS

Same as A1, with a hostname that follows the IP.

| Provider | Free tier |
|---|---|
| DuckDNS | up to 5 subdomains; clients for Windows, macOS, Linux, Docker, Raspberry Pi (**snippet**) |
| No-IP | no card; a free hostname must be confirmed every 30 days (**snippet**) |
| FreeDNS (afraid.org) | listed with up to 5 subdomains (**snippet**) |

Many routers have DDNS built in under WAN or Advanced settings (**snippet**). The update client has to keep running; behind CGNAT the hostname updates and still cannot be reached.

DuckDNS update API (source: duckdns.org/spec.jsp). Not run:

```text
https://www.duckdns.org/update?domains={sub1,sub2}&token={token}[&ip={ip}][&ipv6={ipv6}][&verbose=true][&clear=true]
```

- `domains`: comma-separated subnames without `.duckdns.org`. `token`: the account token.
- `ip`: omitted means the IPv4 address is detected from the request. `ipv6`: sets the IPv6 record.
- Response: `OK` or `KO`. With `verbose=true`, `OK` is followed by lines with the current IP, the current IPv6, and `UPDATED` or `NOCHANGE`.

```powershell
curl.exe "https://www.duckdns.org/update?domains=mycoop&token=YOUR_TOKEN&verbose=true"
```

A DDNS token in a mod release would let anyone repoint the hostname, so DDNS stays a host-side tool, never part of the mod.

## A3. Port mapping from the mod

The mod asks the router to open the port itself. Transmission uses the same two libraries for this (**snippet**).

| Library | Protocol | Notes |
|---|---|---|
| miniupnpc | UPnP IGD | version 2.3.5, `MINIUPNPC_API_VERSION 21` in the fetched header |
| libnatpmp | NAT-PMP (RFC 6886) | header does not mention PCP; PCP support **unverified** |

Router side: many routers run miniupnpd, which supports UPnP IGD, NAT-PMP and PCP. pfSense uses UDP 1900 (SSDP), TCP 2189 (SOAP) and UDP 5351 (PCP) (**snippet**).

Failure cases: CGNAT, UPnP disabled on the router, double NAT (the mapping lands on the inner router only).

### miniupnpc example

Not compiled. Signatures are from miniupnpc API version 21; `UPNP_GetValidIGD` takes the `wanaddr` buffer pair only in recent versions. `freeUPNPDevlist` is declared in `upnpdev.h` (not fetched). The `urls.controlURL` and `data.first.servicetype` fields follow the library's own `upnpc` client (**unverified**).

```c
#include <stdio.h>
#include <miniupnpc/miniupnpc.h>
#include <miniupnpc/upnpcommands.h>

static struct UPNPUrls g_urls;
static struct IGDdatas g_data;
static char g_lan[64], g_wan[64];

enum { MAP_NO_DEVICE = -1001, MAP_NO_IGD = -1002, MAP_NOT_CONNECTED_IGD = -1003 };

/* 0 on success, MAP_* on discovery failure, otherwise the UPNP_AddPortMapping result
   (UPNPCOMMAND_* below 0, a UPnP error code above 0). The mapping lives `lease` seconds (0..604800).
   UnmapUdpPort is valid only after a 0 return. */
int MapUdpPort(unsigned short port, unsigned lease) {
    int err = 0;
    struct UPNPDev *devs = upnpDiscover(2000, NULL, NULL, UPNP_LOCAL_PORT_ANY, 0, 2, &err);
    if (!devs) return MAP_NO_DEVICE;

    int igd = UPNP_GetValidIGD(devs, &g_urls, &g_data, g_lan, sizeof g_lan, g_wan, sizeof g_wan);
    freeUPNPDevlist(devs);
    if (igd == UPNP_NO_IGD) return MAP_NO_IGD;
    if (igd != UPNP_CONNECTED_IGD) {      /* 2-4; 2 means the router's WAN address is private */
        FreeUPNPUrls(&g_urls);
        return MAP_NOT_CONNECTED_IGD;
    }

    char p[8], l[12];
    snprintf(p, sizeof p, "%u", port);
    snprintf(l, sizeof l, "%u", lease);
    int r = UPNP_AddPortMapping(g_urls.controlURL, g_data.first.servicetype,
                                p, p, g_lan, "TR2013 co-op", "UDP", NULL, l);
    if (r != UPNPCOMMAND_SUCCESS) {
        FreeUPNPUrls(&g_urls);
        return r;
    }
    return 0;
}

void UnmapUdpPort(unsigned short port) {
    char p[8];
    snprintf(p, sizeof p, "%u", port);
    UPNP_DeletePortMapping(g_urls.controlURL, g_data.first.servicetype, p, "UDP", NULL);
    FreeUPNPUrls(&g_urls);
}
```

`UPNP_GetValidIGD` return values: `0` no IGD, `1` connected IGD, `2` connected IGD with a reserved (private) WAN address, `3` IGD not connected, `4` UPnP device that is not an IGD. For any non-zero value the `urls` structure is filled and must be freed with `FreeUPNPUrls`. `UPNP_GetExternalIPAddress(controlURL, servicetype, extIpAdd)` returns the router's WAN address into a 16-byte buffer.

`upnpDiscover` returns NULL on failure and sets `error` to `UPNPDISCOVER_UNKNOWN_ERROR` (-1), `UPNPDISCOVER_SOCKET_ERROR` (-101) or `UPNPDISCOVER_MEMORY_ERROR` (-102). Command errors: `UPNPCOMMAND_UNKNOWN_ERROR` (-1), `UPNPCOMMAND_INVALID_ARGS` (-2), `UPNPCOMMAND_HTTP_ERROR` (-3), `UPNPCOMMAND_INVALID_RESPONSE` (-4), `UPNPCOMMAND_MEM_ALLOC_ERROR` (-5); positive values are UPnP error codes from the router.

### libnatpmp example

Not compiled. The `nat.s` socket field is **unverified**; the rest follows `natpmp.h`. A delete (lifetime 0) sends public port 0; RFC 6886 requires this as far as recalled (**unverified**).

```c
#include <stdio.h>
#include <natpmp.h>

/* lifetime 0 removes the mapping. Returns 0 or a libnatpmp error code. */
int NatPmpMapUdp(unsigned short port, unsigned lifetime) {
    natpmp_t nat;
    natpmpresp_t resp;
    int r;

    if ((r = initnatpmp(&nat, 0, 0)) < 0) return r;      /* 0, 0: detect the gateway */
    if ((r = sendnewportmappingrequest(&nat, NATPMP_PROTOCOL_UDP, port,
                                       lifetime ? port : 0, lifetime)) < 0) {
        closenatpmp(&nat);
        return r;
    }
    do {
        fd_set fds;
        struct timeval timeout;
        FD_ZERO(&fds);
        FD_SET(nat.s, &fds);
        getnatpmprequesttimeout(&nat, &timeout);
        select(FD_SETSIZE, &fds, NULL, NULL, &timeout);
        r = readnatpmpresponseorretry(&nat, &resp);
    } while (r == NATPMP_TRYAGAIN);

    if (r == 0)
        printf("public UDP port %u for %u s\n",
               resp.pnu.newportmapping.mappedpublicport, resp.pnu.newportmapping.lifetime);
    closenatpmp(&nat);
    return r;
}
```

NAT-PMP talks to the gateway on UDP port 5351 (`NATPMP_PORT`). `sendpublicaddressrequest` asks for the gateway's public address; the reply arrives in `resp.pnu.publicaddress.addr`.

### Security

UPnP has no authentication: any LAN program can open ports. The mod maps only its own port, sets a lease instead of a permanent mapping, and removes the mapping on exit. A crash leaves the mapping until the lease ends. Some IGDv1 routers accept only permanent mappings and reject a lease with UPnP error 725 (**unverified**); retrying with lease `0` works there, and that mapping then outlives a crash.

## A4. IPv6

IPv6 has no NAT: each machine has a globally routable address.

- Google measured 50% of its users reaching it over IPv6 for the first time in April 2026; APNIC measures 42% IPv6 capability worldwide (**snippet**). Both players need IPv6 for this path.
- Whether consumer routers drop unsolicited inbound IPv6 by default was not researched (**unverified**). If they do, the host needs a router firewall rule or a PCP pinhole.
- The mod offers its IPv6 address as one more candidate next to IPv4.

Dual-stack listener, not compiled. On Windows `IPV6_V6ONLY` defaults to on (**unverified**), so the mod clears it to accept IPv4 peers on the same socket; they appear as `::ffff:a.b.c.d`.

```cpp
SOCKET s = socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
DWORD off = 0;
setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<const char *>(&off), sizeof off);
sockaddr_in6 addr{};
addr.sin6_family = AF_INET6;
addr.sin6_port = htons(7777);
addr.sin6_addr = in6addr_any;
bind(s, reinterpret_cast<const sockaddr *>(&addr), sizeof addr);
```
