# Overlay VPNs and tunnels

Option D: the mod only listens on a UDP port and the client dials an address; a third-party tool provides the reachability. Each player installs a tool (overlay VPN), or the host runs an agent (tunnel). This suits development and testing before the mod has its own traversal.

## Tailscale

### Free plan

Personal plan: up to 6 users, unlimited user devices, up to 3 ACL groups, up to 50 tagged resources (**snippet**, Tailscale pricing pages and an April 2026 Tailscale post).

Tailscale tries direct connections and keeps traffic on its DERP relays when hole punching fails; it reports direct connections "nearly all of the time" (**snippet**).

### Sharing the host's machine with a friend

The friend does not have to join the host's tailnet. From the sharing page:

1. On the admin console's Machines page, the host (Owner, Admin or IT admin) chooses Share on the gaming PC.
2. Invite by email or by link. Email invites and single-use links are single-use; a reusable link allows up to 1,000 uses. Unused links expire after 30 days. Link sharing is in beta.
3. The friend accepts with their own Tailscale account, where they are Owner, Admin or IT admin.
4. The friend reaches the machine as `<hostname>.<tailnet-name>.ts.net`, not by the short name.

Shared machines are quarantined by default: they receive connections but cannot start them. In a host-as-server setup the friend dials the host, so this fits.

### Commands

Not run.

```powershell
tailscale ip -4                       # this machine's Tailscale IPv4
tailscale status                      # peers; the status column shows "active; direct <ip:port>", "relay" or "idle"
tailscale ping --until-direct gaming-pc   # pings until the path is direct (--until-direct defaults to true)
```

`tailscale ping` sends 10 pings by default with a 5 s timeout. `tailscale status --json` gives the same data as JSON.

## ZeroTier

Free personal-use licence for hobbyists, smart home and gaming. One comparison site lists 10 devices and 1 network on the free tier (**snippet**).

## playit.gg

The host runs the playit agent and gets a public address that forwards to a local port. All traffic passes through playit's servers.

- On the landing page, TCP, SSH, HTTPS and TCP+UDP tunnels are marked "Requires Premium"; UDP is listed without that mark. Free tunnels are "Global Anycast".
- Premium raises the port allocation from 4 to 16 and adds regional tunnels, three `.playit.plus` domains and external domains. The Premium price did not render.
- Staff state no set bandwidth limit but may contact very heavy users; some free IPs are on blocklists (**snippet**).
- Windows agent install steps and a generic UDP tunnel walkthrough were not found; the download pages returned the landing page. The Satisfactory guide creates a tunnel with "Type", "Port Count" and "Local IP: 127.0.0.1", then matches the local port to the public port playit assigns.

## ngrok

ngrok forwards HTTP, TCP and TLS. It has no UDP, so it can carry the mod's signaling or a TCP fallback, not UDP game traffic.

### Commands

Not run.

```powershell
ngrok config add-authtoken <TOKEN>    # token from the dashboard; saved to the config file
ngrok tcp 10000                       # expose local TCP port 10000
```

The public address has the form `tcp://1.tcp.ngrok.io:12345` (regional hosts such as `1.tcp.eu.ngrok.io` exist). A fixed address is passed with `--url tcp://1.tcp.eu.ngrok.io:12345` on paid plans.

### Free plan limits

| Limit               | Free plan                                                |
| ------------------- | -------------------------------------------------------- |
| TCP addresses       | random, only after adding a payment method (not charged) |
| Fixed TCP addresses | not available                                            |
| Online endpoints    | 3                                                        |
| TCP/TLS connections | 5,000 per month                                          |
| TCP connection rate | 100 per minute                                           |
| Data transfer out   | 1 GB                                                     |
| Concurrent agents   | 3                                                        |
| TCP idle timeout    | 5 minutes, client and server side                        |

1 GB of outbound data is enough for signaling and too little to relay a whole co-op session. The 5-minute idle timeout means a signaling connection kept open during play needs periodic traffic.

## Other tunnels

localtonet and LocalXpose advertise UDP tunnels; the claims come from their own marketing (**snippet**). Cloudflare Tunnel, Radmin VPN and Hamachi were not researched.
