[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# trust-dns-proto

> Version: `0.23.2` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Trust-DNS protocol library in pure CP: RFC 1035 wire & master-file codecs, full RR/DNSSEC/TSIG/NSEC/NSEC3 verification, Message/EDNS0/RFC 2136 Dynamic Update/NOTIFY/AXFR/IXFR, request multiplexer, caching & stub resolver, and UDP/TCP/DoT/DoH/DoQ/DoH3/mDNS transports

## Install & Import

```bash
cap add trust-dns-proto
```

```cp
import { example } from "trust-dns-proto";
```

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`trust-dns-proto@0.23.2`) (https://github.com/bluejekyll/trust-dns), License: MIT OR Apache-2.0
