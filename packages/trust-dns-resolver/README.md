[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# trust-dns-resolver

> Version: `0.23.2` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Trust-DNS stub resolver in pure CP: /etc/hosts & /etc/resolv.conf parsing, positive/negative TTL-clamped DNS LRU cache, SRTT-ranked NameServerPool with UDP/TCP failover, CNAME chasing, ndots search-domain expansion, dual-stack IP strategies, typed lookups, and DNSSEC validation hooks

## Install & Import

```bash
cap add trust-dns-resolver
```

```cp
import { example } from "trust-dns-resolver";
```

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`trust-dns-resolver@0.23.2`) (https://github.com/bluejekyll/trust-dns), License: MIT OR Apache-2.0
