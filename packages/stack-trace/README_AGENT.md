# stack-trace@1.0.0 (Agent Quickref)

> Get v8 stack traces as an array of CallSite objects (npm stack-trace 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "stack-trace";` | Full types: `src/index.d.cp`

## Functions
- `export fn createParsedCallSite(properties: CallSiteProperties): CallSite;`
- `export fn isAsciiDigit(ch: u8): bool;`
- `export fn isAsciiSpace(ch: u8): bool;`
- `export fn hasColonWhitespace(s: &[]u8): bool;`
- `export fn isExcludedScheme(s: &[]u8): bool;`
- `export fn isDashedSeparator(line: &[]u8): bool;`
- `export fn parseSourceLocation(input: &[]u8): SourceLoc?;`
- `export fn parseAtLine(line: &[]u8): CallSite?;`
- `export fn parseStack(allocator: std.mem.Allocator, stack: &[]u8): ![]CallSite;`
- `export fn parse(allocator: std.mem.Allocator, err: ErrorLike): ![]CallSite;`
- `export fn getFromStack(allocator: std.mem.Allocator, stack: &[]u8, below_fn: (&[]u8)?): ![]CallSite;`
- `export fn get(allocator: std.mem.Allocator, below_fn: (&[]u8)?): ![]CallSite;`
