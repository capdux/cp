[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# birpc

> Version: `4.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Message-based bidirectional RPC protocol in pure CP (npm/birpc 1:1 port)

## Install & Import

```bash
cap add birpc
```

```cp
import { nanoid } from "birpc";
```

## Core Exported API

- `export class RpcRequest`
- `export class RpcResponse`
- `export class HandlerEntry`
- `export class PendingCall`
- `export class BirpcOptions`
- `export class Birpc`
- `export class BirpcGroup`
- `export fn nanoid(allocator: std.mem.Allocator, size: usize, seed: &mut u64): ![]u8;`
- `export fn serializeRequest(allocator: std.mem.Allocator, req: RpcRequest): ![]u8;`
- `export fn serializeResponse(allocator: std.mem.Allocator, resp: RpcResponse): ![]u8;`
- `export fn deserializeFrame(allocator: std.mem.Allocator, raw: &[]u8): !ParsedFrame;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`birpc@4.2.0`) (https://github.com/antfu-collective/birpc), License: MIT
