[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# futures-rustls

> Version: `0.26.0` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Asynchronous TLS/SSL streams for futures using Rustls (Client/Server TlsStream, Connector, Acceptor, LazyConfigAcceptor) (CP port of crates.io/futures-rustls)

## Install & Import

```bash
cap add futures-rustls
```

```cp
import { pumpWire } from "futures-rustls";
```

## Core Exported API

- `export enum TlsStreamKind`
- `export class TlsStream`
- `export fn pumpWire(allocator: std.mem.Allocator, src: &mut MemoryTransport, dst: &mut MemoryTransport): !usize;`
