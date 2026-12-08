# fstream@1.0.12 (Agent Quickref)

> Advanced filesystem streaming readers, writers, directory walkers, link handlers, and proxy streams (npm/fstream@1.0.12) | License: ISC
> Import: `import { ... } from "fstream";` | Full types: `src/index.d.cp`

## Functions
- `export fn getType(path: &[]u8, follow: bool): !EntryType;`
- `export fn createReader(allocator: std.mem.Allocator, props: FstreamProps): ProxyReader;`
- `export fn createWriter(allocator: std.mem.Allocator, props: FstreamProps): ProxyWriter;`
- `export fn collect(allocator: std.mem.Allocator, path: &[]u8, entry_type: EntryType): StreamCollector;`
