# serde-regex@1.2.0 (Agent Quickref)

> A serde wrapper that (de)serializes regexes as strings (1:1 port of crates.io/serde_regex) | License: MIT OR Apache-2.0
> Import: `import { ... } from "serde-regex";` | Full types: `src/index.d.cp`

## Functions
- `export fn Serde(comptime T: type): type;`
- `export fn writeJsonString(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;`
- `export fn readStringArray(alloc: std.mem.Allocator, cur: &mut JsonCursor): !&[]&[]u8;`
- `export fn deserializeRegex(alloc: std.mem.Allocator, json_str: &[]u8): !Regex;`
- `export fn deserializeOptionRegex(alloc: std.mem.Allocator, json_str: &[]u8): !Regex?;`
- `export fn deserializeRegexSet(alloc: std.mem.Allocator, json_str: &[]u8): !RegexSet;`
- `export fn deserializeOptionRegexSet(alloc: std.mem.Allocator, json_str: &[]u8): !RegexSet?;`
- `export fn deserializeRegexVec(alloc: std.mem.Allocator, json_str: &[]u8): !std.ArrayList(Regex);`
- `export fn deserializeOptionRegexVec(alloc: std.mem.Allocator, json_str: &[]u8): !std.ArrayList(Regex)?;`
- `export fn deserializeRegexMap(alloc: std.mem.Allocator, json_str: &[]u8): !std.StringHashMap(Regex);`
- `export fn deserializeOptionRegexMap(alloc: std.mem.Allocator, json_str: &[]u8): !std.StringHashMap(Regex)?;`
- `export fn deserializeBytesRegex(alloc: std.mem.Allocator, json_str: &[]u8): !BytesRegex;`
- `export fn deserializeOptionBytesRegex(alloc: std.mem.Allocator, json_str: &[]u8): !BytesRegex?;`
- `export fn deserializeBytesRegexSet(alloc: std.mem.Allocator, json_str: &[]u8): !BytesRegexSet;`
- `export fn deserializeOptionBytesRegexSet(alloc: std.mem.Allocator, json_str: &[]u8): !BytesRegexSet?;`
- `export fn deserializeBytesRegexVec(alloc: std.mem.Allocator, json_str: &[]u8): !std.ArrayList(BytesRegex);`
- `export fn deserializeOptionBytesRegexVec(alloc: std.mem.Allocator, json_str: &[]u8): !std.ArrayList(BytesRegex)?;`
- `export fn deserializeBytesRegexMap(alloc: std.mem.Allocator, json_str: &[]u8): !std.StringHashMap(BytesRegex);`
- `export fn deserializeOptionBytesRegexMap(alloc: std.mem.Allocator, json_str: &[]u8): !std.StringHashMap(BytesRegex)?;`
- `export fn serializeRegex(alloc: std.mem.Allocator, re: Regex): ![]u8;`
- `export fn serializeOptionRegex(alloc: std.mem.Allocator, opt: Regex?): ![]u8;`
- `export fn serializeRegexSet(alloc: std.mem.Allocator, set: &RegexSet): ![]u8;`
- `export fn serializeOptionRegexSet(alloc: std.mem.Allocator, opt: (&RegexSet)?): ![]u8;`
- `export fn serializeRegexVec(alloc: std.mem.Allocator, items: &[]Regex): ![]u8;`
- *(+11 more in `src/index.d.cp`)*
