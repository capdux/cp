[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# oneshot

> Version: `0.2.1` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Single-use SPSC oneshot channel with lock-free atomic state machine, Futex parking, and timeout/async support in pure CP (crates.io/oneshot 1:1 port)

## Install & Import

```bash
cap add oneshot
```

```cp
import { ChannelPair } from "oneshot";
```

## Core Exported API

- `export fn ChannelPair(comptime T: type): type;`
- `export fn AsyncChannelPair(comptime T: type): type;`
- `export fn channel(comptime T: type): !ChannelPair(T);`
- `export fn channelWith(comptime T: type, alloc: std.mem.Allocator): !ChannelPair(T);`
- `export fn asyncChannel(comptime T: type): !AsyncChannelPair(T);`
- `export fn asyncChannelWith(comptime T: type, alloc: std.mem.Allocator): !AsyncChannelPair(T);`
- `export fn readyReceiver(comptime T: type, val: T): !Receiver(T);`
- `export fn closedReceiver(comptime T: type): !Receiver(T);`
- `export fn SelectTwoResult(comptime A: type, comptime B: type): type;`
- `export fn selectTwo(comptime A: type, comptime B: type, rx_a: &mut Receiver(A), rx_b: &mut Receiver(B)): SelectTwoResult(A, B);`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`oneshot@0.2.1`) (https://github.com/faern/oneshot), License: MIT OR Apache-2.0
