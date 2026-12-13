[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# netlink-proto

> Version: `0.14.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Asynchronous Netlink protocol state machine, framed datagram codec, connection handle, and socket abstraction — pure CP port of crates.io/netlink-proto

## Install & Import

```bash
cap add netlink-proto
```

```cp
import { ConnectionBundle } from "netlink-proto";
```

## Core Exported API

- `export fn ConnectionBundle(comptime I: type, comptime S: type): type;`
- `export fn fromSocket(comptime I: type, comptime S: type, allocator: std.mem.Allocator, socket: S): !ConnectionBundle(I, S);`
- `export fn newConnection(comptime I: type, allocator: std.mem.Allocator, protocol: i32): !ConnectionBundle(I, MemorySocket);`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`netlink-proto@0.14.1`) (https://github.com/rust-netlink/netlink-proto), License: MIT
