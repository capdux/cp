# vscode-uri@3.2.0 (Agent Quickref)

> The URI implementation used by VS Code and its extensions (npm vscode-uri 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "vscode-uri";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum UriError`

## Functions
- `export fn isSchemeChar(c: u8): bool;`
- `export fn isSchemeStartChar(c: u8): bool;`
- `export fn isValidScheme(scheme: &[]u8): bool;`
- `export fn validateUriComponents(scheme: &[]u8, authority: &[]u8, path: &[]u8, strict: bool): !void;`
- `export fn schemeFix(scheme: &[]u8, strict: bool): &[]u8;`
- `export fn referenceResolution(allocator: std.mem.Allocator, scheme: &[]u8, path_in: &[]u8): ![]u8;`
- `export fn encodeReservedTable(code: u8): (&[]u8)?;`
- `export fn isUnreservedChar(code: u8, isPath: bool, isAuthority: bool): bool;`
- `export fn encodeURIComponentFast(allocator: std.mem.Allocator, uriComponent: &[]u8, isPath: bool, isAuthority: bool): ![]u8;`
- `export fn encodeURIComponentMinimal(allocator: std.mem.Allocator, path_in: &[]u8): ![]u8;`
- `export fn hexVal(c: u8): u8?;`
- `export fn isValidUtf8Slice(bytes: &[]u8): bool;`
- `export fn tryDecodeHexRun(allocator: std.mem.Allocator, run: &[]u8): !([]u8)?;`
- `export fn decodeURIComponentGraceful(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn percentDecode(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn splitRfc3986(value: &[]u8): ParsedUriParts;`
- `export fn toLowerAsciiAlloc(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn encodeWithMode(allocator: std.mem.Allocator, input: &[]u8, isPath: bool, isAuthority: bool, skipEncoding: bool): ![]u8;`
- `export fn formatUri(allocator: std.mem.Allocator, uri: URI, skipEncoding: bool): ![]u8;`
- `export fn uriToFsPathPlatform(allocator: std.mem.Allocator, uri: URI, keepDriveLetterCasing: bool, win: bool): ![]u8;`
- `export fn uriToFsPath(allocator: std.mem.Allocator, uri: URI, keepDriveLetterCasing: bool): ![]u8;`
- `export fn posixNormalize(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn posixJoin(allocator: std.mem.Allocator, base: &[]u8, parts: &[]&[]u8): ![]u8;`
- `export fn posixResolve(allocator: std.mem.Allocator, base: &[]u8, parts: &[]&[]u8): ![]u8;`
- *(+3 more in `src/index.d.cp`)*
