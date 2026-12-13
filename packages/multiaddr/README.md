[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# multiaddr

> Version: `0.19.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

libp2p/IPFS self-describing network Multiaddr binary & string codec (Protocol, Multiaddr, Onion3Addr, PeerId, ip4/ip6/tcp/udp/dns/p2p/http/ws/quic/tls/noise/unix/memory/fromUrl) — 1:1 port of crates.io/multiaddr

## Install & Import

```bash
cap add multiaddr
```

```cp
import { fromUrl } from "multiaddr";
```

## Core Exported API

- `export class ProtocolIter`
- `export class Multiaddr`
- `export fn fromUrl(alloc: std.mem.Allocator, url_str: &[]u8): Multiaddr ! FromUrlError;`
- `export fn fromUrlLossy(alloc: std.mem.Allocator, url_str: &[]u8): Multiaddr ! FromUrlError;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`multiaddr@0.19.1`) (https://github.com/multiformats/rust-multiaddr), License: MIT
