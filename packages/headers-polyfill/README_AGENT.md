# headers-polyfill@5.0.1 (Agent Quickref)

> WHATWG Fetch Headers polyfill with append/delete/get/has/set/getSetCookie/raw/entries/keys/values and header transformers | License: MIT
> Import: `import { ... } from "headers-polyfill";` | Full types: `src/index.d.cp`

## Functions
- `export fn isTokenChar(c: u8): bool;`
- `export fn isValidHeaderName(value: &[]u8): bool;`
- `export fn isValidHeaderValue(value: &[]u8): bool;`
- `export fn normalizeHeaderValue(value: &[]u8): &[]u8;`
- `export fn normalizeHeaderName(alloc: std.mem.Allocator, name: &[]u8): ![]u8;`
- `export fn normalizeNameBuf(name: &[]u8, buf: []u8): (&[]u8)?;`
- `export fn sortStringLessThan(_ctx: void, a: &[]u8, b: &[]u8): bool;`
- `export fn freeEntries(alloc: std.mem.Allocator, list: []HeaderEntry);`
- `export fn freeStringSlice(alloc: std.mem.Allocator, list: []&[]u8);`
- `export fn getRawHeaders(alloc: std.mem.Allocator, headers: &Headers): ![]HeaderEntry;`
- `export fn headersToList(alloc: std.mem.Allocator, headers: &Headers): ![]HeaderEntry;`
- `export fn listToHeaders(alloc: std.mem.Allocator, list: &[]HeaderEntry): !Headers;`
- `export fn headersToString(alloc: std.mem.Allocator, headers: &Headers): ![]u8;`
- `export fn stringToHeaders(alloc: std.mem.Allocator, str: &[]u8): !Headers;`
- `export fn headersToObject(alloc: std.mem.Allocator, headers: &Headers): !std.StringHashMap([]u8);`
- `export fn objectToHeaders(alloc: std.mem.Allocator, obj: &std.StringHashMap([]u8)): !Headers;`
- `export fn flattenHeadersList(alloc: std.mem.Allocator, list: &[]HeaderEntry): ![]HeaderEntry;`
- `export fn freeHeadersObject(alloc: std.mem.Allocator, map: &mut std.StringHashMap([]u8));`
