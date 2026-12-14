# Relays

An estimated 30% of peer pairs cannot hole-punch ([nat-traversal.md](nat-traversal.md#measured-success-rates)). A relay forwards their traffic. This file covers TURN as a fallback for ICE, and iroh and libp2p, which build the relay-then-direct sequence in. Steam and EOS relays are in [steam-and-eos.md](steam-and-eos.md).

## TURN: Cloudflare Realtime

### Pricing and limits

- First 1,000 GB per month free, shared with Cloudflare's SFU; then $0.05 per GB. Only data sent from Cloudflare to the TURN client is billed. TURN traffic to Cloudflare's SFU or Stream is not charged.
- STUN at `stun.cloudflare.com` is free and unlimited.
- A Hugging Face access token gives a separate 10 GB per month (**snippet**).
- Credential TTL up to 48 hours; longer sessions reissue credentials. No maximum allocation duration while the client refreshes with a valid credential.
- Per allocation, traffic beyond about 5 new peer IPs per second, 5-10 kpps or 50-100 Mbps is dropped.
- No TCP relaying (RFC 6062) and no IPv6 relay addresses.
- Credential issuance has no defined limit; Cloudflare's advice is to start at 500 credentials per second.

Estimate, not measured: at an assumed 50 KB/s per relayed client, one hour is about 180 MB, so the free 1,000 GB covers roughly 5,500 relayed client-hours per month.

| Service | Host | Ports |
|---|---|---|
| STUN | `stun.cloudflare.com` | 3478/udp (443/udp listed in responses) |
| TURN over UDP | `turn.cloudflare.com` | 3478/udp, alt 443/udp |
| TURN over TCP | `turn.cloudflare.com` | 3478/tcp, alt 80/tcp |
| TURN over TLS | `turn.cloudflare.com` | 5349/tcp, alt 443/tcp |

### Credentials

1. Create a TURN key once: dashboard (Realtime > TURN Server), CLI (`npx cf realtime turn keys create --name production`), or `POST https://api.cloudflare.com/client/v4/accounts/$ACCOUNT_ID/calls/turn_keys` with `{"name":"production"}` and an API token holding a Realtime permission. The response holds `uid` (the key ID) and `secret`, shown once.
2. A server generates short-lived credentials per session with that key.

Cloudflare states that clients never receive the TURN key. A mod therefore cannot hold the key: TURN through Cloudflare needs one small server, such as a Cloudflare Worker, that hands out credentials. That server is the one piece of own infrastructure in option C1.

Credential request, not run:

```sh
curl -X POST \
  "https://rtc.live.cloudflare.com/v1/turn/keys/$TURN_KEY_ID/credentials/generate-ice-servers" \
  -H "Authorization: Bearer $TURN_KEY_API_TOKEN" \
  -H "Content-Type: application/json" \
  -d '{"ttl": 86400}'
```

`$TURN_KEY_API_TOKEN` is the TURN key's secret, not the Cloudflare API token. Success is HTTP 201 with:

```json
{
  "iceServers": [
    { "urls": ["stun:stun.cloudflare.com:3478", "stun:stun.cloudflare.com:443"] },
    { "urls": ["turn:turn.cloudflare.com:3478?transport=udp", "..."],
      "username": "<hex>",
      "credential": "<hex>" }
  ]
}
```

The second entry lists six `turn:`/`turns:` URLs; the exact strings beyond the hosts and ports above are **unverified**. An optional `customIdentifier` (up to 32 ASCII characters) tags credentials for analytics. Revoke with `POST https://rtc.live.cloudflare.com/v1/turn/keys/$TURN_KEY_ID/credentials/$USERNAME/revoke` (204 on success). The older `credentials/generate` endpoint returns a single object instead of an array.

### Example: credential endpoint as a Cloudflare Worker

Not deployed. Cloudflare's own Worker example checks that the user is signed in first, because otherwise anyone can use the TURN key. The room-secret check below stands in for that. Workers free-tier limits were not researched.

```js
export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (url.searchParams.get("secret") !== env.ROOM_SECRET) {
      return new Response("forbidden", { status: 403 });
    }
    const r = await fetch(
      `https://rtc.live.cloudflare.com/v1/turn/keys/${env.TURN_KEY_ID}/credentials/generate-ice-servers`,
      {
        method: "POST",
        headers: {
          Authorization: `Bearer ${env.TURN_KEY_API_TOKEN}`,
          "Content-Type": "application/json",
        },
        body: JSON.stringify({ ttl: 4 * 3600 }),
      },
    );
    return new Response(await r.text(), {
      status: r.status,
      headers: { "Content-Type": "application/json" },
    });
  },
};
```

`TURN_KEY_ID`, `TURN_KEY_API_TOKEN` and `ROOM_SECRET` are Worker secrets. A shared room secret compiled into the mod is readable by anyone who has the mod, so it limits casual abuse only; per-player auth (Steam or EOS tickets) would be needed for more.

### Using the credentials in libjuice

```c
juice_turn_server_t turn = {
    .host = "turn.cloudflare.com",
    .username = username,          /* from iceServers[1].username */
    .password = credential,        /* from iceServers[1].credential */
    .port = 3478,
};
/* config.turn_servers = &turn; config.turn_servers_count = 1;  see ice-and-signaling.md */
```

Not compiled. `juice_add_turn_server(agent, &turn)` also adds a TURN server to an existing agent.

### Other TURN options

Self-hosted coturn on a VPS, metered.ca and openrelay were not researched. GameNetworkingSockets' README expects projects to run their own TURN server.

## iroh

iroh (n0, Rust, QUIC) dials peers by public key and does relay-then-direct by itself, which is the original "start through a relay, then switch to P2P" idea.

### How it connects

- Each endpoint has an endpoint ID (public key). The endpoint ID, direct UDP addresses and a relay URL together form an `EndpointAddr`; `connect` accepts either a full address or a bare ID.
- On start an endpoint connects to the nearest relay as its home relay. Peers first reach each other through that relay, then use QUIC NAT traversal to go direct; once direct, the relay is no longer involved. If hole punching fails, traffic stays on the relay.
- The `N0` preset adds DNS/Pkarr address lookup on servers run by n0, so a bare ID is enough to dial.

### Example (iroh 1.7.0)

Not compiled. Paraphrased from the 1.7.0 crate docs; the README example uses an older API. Import paths are **unverified**.

```rust
use iroh::{Endpoint, EndpointId, endpoint::presets};

const ALPN: &[u8] = b"tr2013-coop/0";

async fn host() -> anyhow::Result<()> {
    let ep = Endpoint::builder(presets::N0)
        .alpns(vec![ALPN.to_vec()])
        .bind()
        .await?;
    println!("join id: {}", ep.id());                 // send this to the friend
    while let Some(incoming) = ep.accept().await {
        let conn = incoming.await?;
        let (mut send, mut recv) = conn.accept_bi().await?;
        let msg = recv.read_to_end(64 * 1024).await?;
        send.write_all(&msg).await?;
        send.finish()?;
    }
    Ok(())
}

async fn client(host_id: EndpointId) -> anyhow::Result<()> {
    let ep = Endpoint::bind(presets::N0).await?;
    let conn = ep.connect(host_id, ALPN).await?;
    let (mut send, mut recv) = conn.open_bi().await?;
    send.write_all(b"hello").await?;
    send.finish()?;
    let echo = recv.read_to_end(64 * 1024).await?;
    println!("{}", String::from_utf8_lossy(&echo));
    Ok(())
}
```

Only ALPNs listed in `Builder::alpns` are accepted. Unreliable QUIC datagrams for position updates (`send_datagram`) are **unverified** in iroh's API.

### Using iroh from the C++ mod

iroh-ffi publishes Python, Swift, Kotlin and JavaScript bindings, with community Go, Dart and Flutter bindings; no C or C++ binding is listed. The iroh site links a C language page that was not read. The mod would wrap iroh in its own Rust library with a C ABI. Not compiled:

```rust
#[unsafe(no_mangle)]
pub extern "C" fn coop_host_start(id_out: *mut u8, id_len: usize) -> i32 { /* start runtime, bind, copy id */ 0 }

#[unsafe(no_mangle)]
pub extern "C" fn coop_send(data: *const u8, len: usize) -> i32 { 0 }

#[unsafe(no_mangle)]
pub extern "C" fn coop_poll(buf: *mut u8, cap: usize) -> isize { -1 }
```

Rust edition 2024 syntax (`#[unsafe(no_mangle)]`; edition 2021 uses `#[no_mangle]`). Built as `crate-type = ["cdylib"]` for `i686-pc-windows-msvc`, since the game is 32-bit. Whether iroh and its dependencies build for 32-bit Windows is **unverified**.

### Relays and pricing

| Tier | Price | Relays |
|---|---|---|
| Community | $0 | Public relays in US, EU, Singapore; rate-limited; no uptime guarantee; no auth |
| Pro | $19/month plus usage | 10,000 concurrent connections, authenticated, 5 MB/s rate limit, 100 GB egress then $0.09/GB |
| Dedicated | +$199/month per region on Pro | 60,000 connections, no rate limits, 250 GB egress, version locking |
| Enterprise | custom | SLAs |

n0's docs call the public relays free to use and suitable for development and testing, and recommend paid relays for production.

### Self-hosted relay

The `iroh-relay` binary (GitHub releases, Docker image `n0computer/iroh-relay`, crate `iroh-relay`) runs with `iroh-relay -c config.toml`. Minimal config from the docs (community-maintained page):

```toml
http_bind_addr = "[::]:80"

[tls]
https_bind_addr = "[::]:443"
hostname = "relay.example.org"
cert_mode = "LetsEncrypt"
cert_dir = "/var/lib/iroh-relay/certs"
contact = "admin@example.org"
```

Health check: `curl --noproxy '*' --fail --show-error https://relay.example.org/healthz`. Full config options are only in `iroh-relay/src/main.rs`.

## libp2p

libp2p connects through a circuit relay, then upgrades to direct with DCUtR (Direct Connection Upgrade through Relay). The 70% figure in [nat-traversal.md](nat-traversal.md#measured-success-rates) measures this mechanism. It is a large framework for a game mod; its C++ implementation was not researched.
