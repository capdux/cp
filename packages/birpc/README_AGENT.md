# birpc@4.2.0 (Agent Quickref)

> Message-based bidirectional RPC protocol in pure CP (npm/birpc 1:1 port) | License: MIT
> Import: `import { ... } from "birpc";` | Full types: `src/index.d.cp`

## Functions
- `export fn nanoid(allocator: std.mem.Allocator, size: usize, seed: &mut u64): ![]u8;`
- `export fn serializeRequest(allocator: std.mem.Allocator, req: RpcRequest): ![]u8;`
- `export fn serializeResponse(allocator: std.mem.Allocator, resp: RpcResponse): ![]u8;`
- `export fn deserializeFrame(allocator: std.mem.Allocator, raw: &[]u8): !ParsedFrame;`
