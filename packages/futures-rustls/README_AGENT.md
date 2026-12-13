# futures-rustls@0.26.0 (Agent Quickref)

> Asynchronous TLS/SSL streams for futures using Rustls (Client/Server TlsStream, Connector, Acceptor, LazyConfigAcceptor) (CP port of crates.io/futures-rustls) | License: MIT/Apache-2.0
> Import: `import { ... } from "futures-rustls";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum TlsStreamKind`
- `export class TlsStream`

## Functions
- `export fn pumpWire(allocator: std.mem.Allocator, src: &mut MemoryTransport, dst: &mut MemoryTransport): !usize;`
