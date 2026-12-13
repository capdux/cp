[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# netlink-packet-route

> 版本：`0.34.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Linux RTNetlink binary packet codec: RouteNetlinkMessage, LinkMessage (with Bridge/Bond/Vlan/Vxlan/VF/AfSpec/Stats64), AddressMessage, AddrLabelMessage, RouteMessage, RuleMessage, NeighbourMessage, NeighbourTableMessage, PrefixMessage, NsidMessage, StatsMessage, and TcMessage — pure CP port of crates.io/netlink-packet-route

## 安装与导入

```bash
cap add netlink-packet-route
```

```cp
import { example } from "netlink-packet-route";
```

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`netlink-packet-route@0.34.0`)（https://github.com/rust-netlink/netlink-packet-route），许可证：MIT
