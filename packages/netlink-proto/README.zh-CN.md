[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# netlink-proto

> 版本：`0.14.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Asynchronous Netlink protocol state machine, framed datagram codec, connection handle, and socket abstraction — pure CP port of crates.io/netlink-proto

## 安装与导入

```bash
cap add netlink-proto
```

```cp
import { ConnectionBundle } from "netlink-proto";
```

## 核心导出 API

- `export fn ConnectionBundle(comptime I: type, comptime S: type): type;`
- `export fn fromSocket(comptime I: type, comptime S: type, allocator: std.mem.Allocator, socket: S): !ConnectionBundle(I, S);`
- `export fn newConnection(comptime I: type, allocator: std.mem.Allocator, protocol: i32): !ConnectionBundle(I, MemorySocket);`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`netlink-proto@0.14.1`)（https://github.com/rust-netlink/netlink-proto），许可证：MIT
