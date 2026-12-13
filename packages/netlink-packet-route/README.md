[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# netlink-packet-route

> Version: `0.34.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Linux RTNetlink binary packet codec: RouteNetlinkMessage, LinkMessage (with Bridge/Bond/Vlan/Vxlan/VF/AfSpec/Stats64), AddressMessage, AddrLabelMessage, RouteMessage, RuleMessage, NeighbourMessage, NeighbourTableMessage, PrefixMessage, NsidMessage, StatsMessage, and TcMessage — pure CP port of crates.io/netlink-packet-route

## Install & Import

```bash
cap add netlink-packet-route
```

```cp
import { example } from "netlink-packet-route";
```

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`netlink-packet-route@0.34.0`) (https://github.com/rust-netlink/netlink-packet-route), License: MIT
