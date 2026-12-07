# simple-get@4.0.1 (Agent Quickref)

> Lightweight HTTP request option normalizer, redirect policy engine, and method helpers (migrated from npm/simple-get@4.0.1) | License: MIT
> Import: `import { ... } from "simple-get";` | Full types: `src/index.d.cp`

## Functions
- `export fn parseUrlParts(raw: &[]u8): struct { protocol: []const u8, host: []const u8, path: []const u8 };`
- `export fn normalizeRequest(allocator: std.mem.Allocator, opts: RequestOptions): !NormalizedRequest;`
- `export fn applyRedirect(allocator: std.mem.Allocator, req: &mut NormalizedRequest, status_code: u16, location: &[]u8): !void;`
