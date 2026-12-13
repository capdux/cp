[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# futures-rustls

> 版本：`0.26.0` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Asynchronous TLS/SSL streams for futures using Rustls (Client/Server TlsStream, Connector, Acceptor, LazyConfigAcceptor) (CP port of crates.io/futures-rustls)

## 安装与导入

```bash
cap add futures-rustls
```

```cp
import { pumpWire } from "futures-rustls";
```

## 核心导出 API

- `export enum TlsStreamKind`
- `export class TlsStream`
- `export fn pumpWire(allocator: std.mem.Allocator, src: &mut MemoryTransport, dst: &mut MemoryTransport): !usize;`
