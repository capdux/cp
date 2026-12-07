# loader-runner@4.3.2 (Agent Quickref)

> Runs (webpack) loaders with pitching, normal execution, identifier parsing, and dependency tracking (migrated from npm/loader-runner@4.3.2) | License: MIT
> Import: `import { ... } from "loader-runner";` | Full types: `src/index.d.cp`

## Functions
- `export fn utf8BufferToString(buf: &[]u8): &[]u8;`
- `export fn escapeHash(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn parseIdentifier(allocator: std.mem.Allocator, identifier: &[]u8): !ParsedIdentifier;`
- `export fn dirname(path: &[]u8): &[]u8;`
- `export fn getContext(allocator: std.mem.Allocator, resource: &[]u8): ![]u8;`
- `export fn createLoaderObject(allocator: std.mem.Allocator, spec: LoaderSpec): !LoaderObject;`
- `export fn formatLoaderRequest(allocator: std.mem.Allocator, obj: &LoaderObject): ![]u8;`
- `export fn convertArgs(val: &mut LoaderValue, raw: bool);`
- `export fn joinRequests(allocator: std.mem.Allocator, loaders: &[]LoaderObject, start: usize, end: usize, resource: &[]u8): ![]u8;`
- `export fn iterateNormalLoaders(ctx: &mut LoaderContext, initial: LoaderValue): LoaderExecResult;`
- `export fn defaultReadResource(path: &[]u8): (&[]u8)?;`
- `export fn runLoaders(allocator: std.mem.Allocator, options: RunLoadersOptions): !RunLoadersResult;`
