[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# trust-dns-proto

> 版本：`0.23.2` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Trust-DNS protocol library in pure CP: RFC 1035 wire & master-file codecs, full RR/DNSSEC/TSIG/NSEC/NSEC3 verification, Message/EDNS0/RFC 2136 Dynamic Update/NOTIFY/AXFR/IXFR, request multiplexer, caching & stub resolver, and UDP/TCP/DoT/DoH/DoQ/DoH3/mDNS transports

## 安装与导入

```bash
cap add trust-dns-proto
```

```cp
import { example } from "trust-dns-proto";
```

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`trust-dns-proto@0.23.2`)（https://github.com/bluejekyll/trust-dns），许可证：MIT OR Apache-2.0
