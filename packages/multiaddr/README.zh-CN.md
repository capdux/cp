[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# multiaddr

> 版本：`0.19.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

libp2p/IPFS self-describing network Multiaddr binary & string codec (Protocol, Multiaddr, Onion3Addr, PeerId, ip4/ip6/tcp/udp/dns/p2p/http/ws/quic/tls/noise/unix/memory/fromUrl) — 1:1 port of crates.io/multiaddr

## 安装与导入

```bash
cap add multiaddr
```

```cp
import { fromUrl } from "multiaddr";
```

## 核心导出 API

- `export fn fromUrl(alloc: std.mem.Allocator, url_str: &[]u8): Multiaddr ! FromUrlError;`
- `export fn fromUrlLossy(alloc: std.mem.Allocator, url_str: &[]u8): Multiaddr ! FromUrlError;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`multiaddr@0.19.1`)，许可证：MIT
