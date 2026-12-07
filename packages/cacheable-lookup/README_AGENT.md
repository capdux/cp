# cacheable-lookup@7.0.0 (Agent Quickref)

> A cacheable dns.lookup(...) that respects TTL. | License: MIT
> Import: `import { ... } from "cacheable-lookup";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum LookupSource`

## Functions
- `export fn map4to6(alloc: std.mem.Allocator, entries: &mut std.ArrayListUnmanaged(DnsEntry)): !void;`
- `export fn freeEntries(alloc: std.mem.Allocator, list: &mut std.ArrayListUnmanaged(DnsEntry));`
