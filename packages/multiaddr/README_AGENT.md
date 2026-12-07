# multiaddr@0.19.1 (Agent Quickref)

> libp2p/IPFS self-describing network Multiaddr binary & string codec (Protocol, Multiaddr, Onion3Addr, PeerId, ip4/ip6/tcp/udp/dns/p2p/http/ws/quic/tls/noise/unix/memory/fromUrl) — 1:1 port of crates.io/multiaddr | License: MIT
> Import: `import { ... } from "multiaddr";` | Full types: `src/index.d.cp`

## Functions
- `export fn fromUrl(alloc: std.mem.Allocator, url_str: &[]u8): Multiaddr ! FromUrlError;`
- `export fn fromUrlLossy(alloc: std.mem.Allocator, url_str: &[]u8): Multiaddr ! FromUrlError;`
