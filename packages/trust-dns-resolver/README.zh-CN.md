[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# trust-dns-resolver

> 版本：`0.23.2` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Trust-DNS stub resolver in pure CP: /etc/hosts & /etc/resolv.conf parsing, positive/negative TTL-clamped DNS LRU cache, SRTT-ranked NameServerPool with UDP/TCP failover, CNAME chasing, ndots search-domain expansion, dual-stack IP strategies, typed lookups, and DNSSEC validation hooks

## 安装与导入

```bash
cap add trust-dns-resolver
```

```cp
import { example } from "trust-dns-resolver";
```

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`trust-dns-resolver@0.23.2`)（https://github.com/bluejekyll/trust-dns），许可证：MIT OR Apache-2.0
