# `@cap/machine-link`

Pure-CP Strict-RAII cross-machine control plane, signed one-time file transfer tickets, and loopback SSRF-guarded preview tunnel router for Dux / Capdux Container edge nodes.

## Features

- **Cross-Machine Pairing & Heartbeat (`MachineLinkManager`)**: Machine registry (`Direct`, `Relay`, `Iroh`, `Dux` transports), constant-time HMAC-SHA256 pairing handshake with TTL/key rotation, heartbeat sweep, revocation, and cascade unmount on removal.
- **Remote Workspace Mounts**: Read-only and read-write remote root mounts with segment-boundary containment (`isPathWithinRoot`) and traversal guards (`hasPathTraversal`, `validateSafeAbsolutePath`, `parseMachinePath`).
- **One-Time File Access Tickets (`MachineFileTicketService`)**: Path- and scope-bound (`Read`/`List`) HMAC-SHA256 tickets with expiry, secret rotation, and one-time replay protection (`pruneExpiredConsumed`).
- **SSRF-Guarded Preview Proxy (`BrowserTunnelRouter`)**: Strict loopback-only host validator (`isLoopbackHost`), URL path allowlist enforcement, tunnel limits, and idle tunnel sweeping.

## Usage

```cp
import {
    MachineLinkManager,
    MachineFileTicketService,
    BrowserTunnelRouter,
    isLoopbackHost,
} from "@cap/machine-link";
```

## Testing

```bash
cap test cap/test/testCapcodeUpstreamPartB2.cp
```
